#include "Minimize.hpp"
#include "ConfigureHold.hpp"
#include "FlightController.hpp"
#include "FullscreenDesktop.hpp"
#include "Mosaic.hpp"
#include <optional>
#include <unordered_map>

#include <algorithm>
#include <sstream>
#include <string>

#define private public
#include <hyprland/src/workspace/HLWorkspace.hpp>
#include "HyprCompat.hpp"
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/desktop/state/GlobalWindowController.hpp>
#include <hyprland/src/desktop/state/WindowState.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/layout/LayoutManager.hpp>
#include <hyprland/src/layout/space/Space.hpp>
#include <hyprland/src/layout/target/Target.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <hyprland/src/state/WorkspaceState.hpp>
#include <hyprland/src/state/MonitorState.hpp>
#undef private

namespace Hyprdrive::Minimize {

namespace {

struct SEntry {
    PHLWINDOWREF window;
    WORKSPACEID  workspace = WORKSPACE_INVALID;
    std::string  workspaceName;
    std::string  workspaceAddress;
    bool         moving = false;
    MONITORID    monitor = MONITOR_INVALID;
    Vector2D     monitorPosition;
    CBox         box;
    bool         floating = false;
    PHLWORKSPACEREF origin;
    CHyprSignalListener renumbered;
};

std::vector<SEntry> g_entries;
CHyprSignalListener g_taskbarRequest;
std::unordered_map<uint64_t, CHyprSignalListener> g_clientRequests;

// The workspace tracker holds only weak refs (see ensureNoWorkspaceGaps), so
// this strong ref is what keeps the stash alive while it is empty.
PHLWORKSPACE g_stash;

constexpr const char* STASH_NAME = "special:minimized";

// A special workspace that is never shown keeps its windows MAPPED, which is
// the whole reason the spec picks one: an unmapped window cannot be previewed
// live (X25).
PHLWORKSPACE stash(PHLMONITOR monitor) {
    if (g_stash)
        return g_stash;

    for (const auto& w : State::workspaceState()->workspaces()) {
        const auto WORKSPACE = w.lock();
        if (WORKSPACE && WORKSPACE->displayName() == STASH_NAME) {
            g_stash = WORKSPACE;
            return g_stash;
        }
    }

    if (!monitor)
        return nullptr;

    g_stash = State::workspaceState()->createSpecial(STASH_NAME, monitor);
    return g_stash;
}

PHLWORKSPACE workspaceByID(WORKSPACEID id) {
    for (const auto& w : State::workspaceState()->workspaces()) {
        const auto WORKSPACE = w.lock();
        if (WORKSPACE && Hyprdrive::Compat::id(WORKSPACE) == id)
            return WORKSPACE;
    }

    return nullptr;
}

std::vector<SEntry>::iterator entryFor(PHLWINDOW window) {
    return std::ranges::find_if(g_entries, [&window](const auto& e) { return e.window.lock() == window; });
}

void dropDeadEntries() {
    std::erase_if(g_entries, [](const auto& e) { return !e.window.lock(); });
}

void remember(const PHLWINDOW& window, const PHLWORKSPACE& workspace, const CBox& box, bool floating) {
    auto& entry = g_entries.emplace_back();
    entry.window    = window;
    entry.origin    = workspace;
    entry.box       = box;
    entry.floating  = floating;
    if (workspace->m_monitor)
        entry.monitorPosition = workspace->m_monitor->m_position;

    // DesktopOrder inserts and removes workspaces in place. Refresh the
    // fallback address as well, in case Hyprland reaps this desktop later.
    const auto sync = [weak = PHLWINDOWREF{window}] {
        const auto W = weak.lock();
        if (!W)
            return;
        const auto it = entryFor(W);
        if (it == g_entries.end())
            return;
        if (const auto WS = it->origin.lock()) {
            it->workspace        = Compat::id(WS);
            it->workspaceName    = WS->displayName();
            it->workspaceAddress = WS->addressableName();
            it->monitor          = WS->m_monitor ? WS->m_monitor->m_id : MONITOR_INVALID;
        }
    };
    sync();
    entry.renumbered = workspace->m_events.idChanged.listen(sync);
}

void request(const PHLWINDOW& window, bool minimized) {
    if (!window || !window->mapped() || !window->m_workspace)
        return;
    const auto it = entryFor(window);
    if ((it != g_entries.end()) == minimized || (it != g_entries.end() && it->moving))
        return;
    if (minimized) {
        if (!Compat::isSpecial(window->m_workspace) && !window->backend().traits().overrideRedirect)
            Flight::minimize(window->m_monitor.lock(), window);
    } else
        Flight::restore(window->m_monitor.lock(), window);
}

PHLWORKSPACE putBack(PHLWINDOW window, const SEntry& ENTRY);

}

bool isStash(const PHLWORKSPACE& workspace) {
    return workspace && workspace->displayName() == STASH_NAME;
}

void watchWindow(const PHLWINDOW& window) {
    if (!window)
        return;
    g_clientRequests[window->metadata().stableID()] = window->backend().m_events.stateRequest.listen([weak = PHLWINDOWREF{window}](const auto& state) {
        if (state.minimized.has_value())
            request(weak.lock(), *state.minimized);
    });
}

void forgetWindow(const PHLWINDOW& window) {
    if (!window)
        return;
    g_clientRequests.erase(window->metadata().stableID());
    std::erase_if(g_entries, [&](const auto& entry) { return !entry.window || entry.window.lock() == window; });
}

void startRequests() {
    g_taskbarRequest = Event::bus()->m_events.window.minimize.listen(request);
    for (const auto& W : Desktop::windowState()->windows())
        if (W && W->mapped())
            watchWindow(W);
}

void stopRequests() {
    g_taskbarRequest.reset();
    g_clientRequests.clear();
}

void adoptStashedWindows() {
    dropDeadEntries();

    for (const auto& WINDOW : Desktop::windowState()->windows()) {
        if (!WINDOW || !WINDOW->mapped() || !isStash(WINDOW->m_workspace) || entryFor(WINDOW) != g_entries.end())
            continue;

        // What it was minimized FROM died with the old ledger, so there is no
        // honest answer -- the desktop its monitor is showing is the sane home,
        // and TILED the sane state: the window comes back into the layout rather
        // than floating over it. Its current box is kept for the floating case,
        // where restore reads it.
        const auto MONITOR = WINDOW->m_monitor.lock();
        const auto HOME    = MONITOR ? MONITOR->m_activeWorkspace : nullptr;
        if (!HOME || Hyprdrive::Compat::isSpecial(HOME))
            continue;

        const auto TARGET = WINDOW->layoutTarget();
        remember(WINDOW, HOME, TARGET ? TARGET->position() : CBox{}, false);
    }
}

bool isMinimized(PHLWINDOW window) {
    return window && entryFor(window) != g_entries.end();
}

void onWindowMoved(PHLWINDOW window, PHLWORKSPACE workspace) {
    // putBack can move a second time to make room for a maximized window.
    // Its floating-mode callbacks must see the entry throughout both moves.
    if (!window || isStash(workspace))
        return;

    if (const auto IT = entryFor(window); IT != g_entries.end() && !IT->moving)
        g_entries.erase(IT);
}

WORKSPACEID originalWorkspace(PHLWINDOW window) {
    if (!window)
        return WORKSPACE_INVALID;

    const auto IT = entryFor(window);
    return IT == g_entries.end() ? WORKSPACE_INVALID : IT->workspace;
}

std::vector<PHLWINDOW> minimized() {
    dropDeadEntries();

    std::vector<PHLWINDOW> out;
    for (const auto& e : g_entries)
        out.emplace_back(e.window.lock());

    return out;
}

namespace {
    // CGestureBoxes: window -> its box before the gesture (global logical).
    std::vector<std::pair<PHLWINDOWREF, CBox>> g_gestureBoxes;
    int                                        g_gestureDepth = 0;

    std::optional<CBox> gestureBoxFor(const PHLWINDOW& window) {
        for (const auto& [w, box] : g_gestureBoxes)
            if (w.lock() == window)
                return box;
        return std::nullopt;
    }

    CBox normalBox(const PHLWINDOW& window, bool beforeGroupMove) {
        if (const auto source = Mosaic::miniatureSourceBox(window))
            return *source;
        if (window->isFloating())
            return window->layoutTarget()->position();
        using Geometry = Desktop::View::IGeometric;
        return window->geometricBox(beforeGroupMove ? Geometry::GEOMETRIC_GOAL : Geometry::GEOMETRIC_CURRENT);
    }
}

CRestoreSlots::CRestoreSlots(const std::vector<PHLWINDOW>& windows) {
    for (const auto& window : windows) {
        const auto IT = entryFor(window);
        if (IT != g_entries.end() && !IT->floating && !IT->box.empty())
            m_slots.emplace_back(window, IT->box);
    }
}

CRestoreSlots::~CRestoreSlots() {
    if (m_slots.size() < 2 || !g_layoutManager)
        return;

    const auto goalBox = [](const PHLWINDOW& w) {
        return CBox{w->position(Desktop::View::IGeometric::GEOMETRIC_GOAL), w->size(Desktop::View::IGeometric::GEOMETRIC_GOAL)};
    };

    // Greedy, and bounded: each pass puts at least one window where it was.
    for (size_t pass = 0; pass < m_slots.size(); ++pass) {
        bool swapped = false;
        for (const auto& [ref, slot] : m_slots) {
            const auto W = ref.lock();
            if (!W || isMinimized(W) || !W->layoutTarget() || W->isFloating())
                continue;
            const auto WANT = slot.middle();
            if (goalBox(W).middle().distance(WANT) < 24.0)
                continue;

            // Whichever of the restored windows now sits nearest this slot.
            PHLWINDOW holder;
            double    best = 1e18;
            for (const auto& [otherRef, otherSlot] : m_slots) {
                (void)otherSlot;
                const auto X = otherRef.lock();
                if (!X || X == W || isMinimized(X) || !X->layoutTarget() || X->isFloating() || X->m_workspace != W->m_workspace)
                    continue;
                const double D = goalBox(X).middle().distance(WANT);
                if (D < best) {
                    best   = D;
                    holder = X;
                }
            }
            if (!holder || best > goalBox(W).middle().distance(WANT))
                continue;
            g_layoutManager->switchTargets(W->layoutTarget(), holder->layoutTarget(), true);
            swapped = true;
        }
        if (!swapped)
            break;
    }
}

CGestureBoxes::CGestureBoxes(const std::vector<PHLWINDOW>& windows) {
    ++g_gestureDepth;
    for (const auto& window : windows) {
        if (!window || gestureBoxFor(window))
            continue;
        const auto TARGET = window->layoutTarget();
        // The layout's box for it right now, before anything in this gesture
        // moved: its tile (or its float). A window mid-flight is drawn somewhere
        // else, which is why this is not the drawn box.
        // For a TILE, the window's own goal box: the layout's box for it wraps
        // the border too, and pinning the float at that grew it by two columns
        // every cycle (measured). A float's target box is its box.
        if (TARGET && !isMinimized(window))
            g_gestureBoxes.emplace_back(window, normalBox(window, true));
    }
}

CGestureBoxes::~CGestureBoxes() {
    if (--g_gestureDepth <= 0) {
        g_gestureDepth = 0;
        g_gestureBoxes.clear();
    }
}

bool minimize(PHLWINDOW window, bool handoffFocus) {
    // Through the stash's tiling and back out to a float: one resize, not two.
    ConfigureHold::CHold oneResize;
    dropDeadEntries();
    Membership::bump("minimize");

    if (!window || isMinimized(window))
        return false;

    const auto WORKSPACE = window->m_workspace;
    const auto TARGET    = window->layoutTarget();
    if (!WORKSPACE || !TARGET || Hyprdrive::Compat::isSpecial(WORKSPACE))
        return false;

    const auto STASHWS = stash(window->m_monitor.lock());
    if (!STASHWS)
        return false;

    // THE BOX IT IS SEEN AT. A floating window's target box is that; a TILED
    // one's is the layout's latest word, and when a whole app is minimized in
    // one click its later windows have already been re-tiled into the gaps the
    // earlier ones left -- the last one out read the whole monitor, was pinned
    // there on the stash and told so (measured: 67x308 for a 32x150 terminal).
    // Nothing has animated inside one click, so the drawn box is still the one
    // the window had, and the one its client was last told.
    const auto SAVED    = gestureBoxFor(window);
    const CBox STASHBOX = SAVED ? *SAVED : normalBox(window, false);

    // X41/X42: a workspace move is exactly where geometry gets destroyed
    // silently, so capture the real box first and put it back on restore.
    const bool WASFLOATING = window->isFloating();
    remember(window, WORKSPACE, STASHBOX, WASFLOATING);
    g_entries.back().moving = true;
    FullscreenDesktop::beforeMinimize(window);

    // FLOAT IT BEFORE IT GOES, at the box it has. Moved in tiled, the stash
    // tiled it -- the first arrival is handed the whole monitor -- and the float
    // below never told the client otherwise, so every minimize resized the
    // window to full screen and every restore resized it back: two SIGWINCHes a
    // cycle, and a spam of dock clicks walked each shell prompt down the
    // terminal (user, 2026-09-30; measured 67x308 <-> 32x150 per click in the
    // nested rig). Floated first, it enters the stash's floating algorithm at
    // its own size and the client is never told anything (ConfigureHold drops
    // the unchanged size). The ledger above still says it was tiled.
    if (!TARGET->floating() && TARGET->space() && !STASHBOX.empty()) {
        TARGET->rememberFloatingSize(STASHBOX.size());
        g_layoutManager->changeFloatingMode(TARGET);
        TARGET->setPositionGlobal(STASHBOX);
    }

    Desktop::globalWindowController()->moveWindowToWorkspace(window, STASHWS);
    if (window->m_workspace != STASHWS) {
        if (TARGET->space() && TARGET->floating() != WASFLOATING)
            g_layoutManager->changeFloatingMode(TARGET);
        FullscreenDesktop::afterRestore(window, true);
        if (const auto it = entryFor(window); it != g_entries.end())
            g_entries.erase(it);
        return false;
    }

    // THE STASH IS A TILED WORKSPACE, and that is visible to the user: every new
    // minimize retiles everything already stashed, so each window there shrinks
    // as more are added -- and the dock preview, which renders the REAL window,
    // shrinks with it. A preview that changes size because of something that
    // happened to an unrelated window is indefensible.
    //
    // So a stashed window floats and is pinned to the box it had the instant
    // before it was minimized. Floating takes it out of the stash's layout
    // entirely, which is what stops the geometry depending on how many
    // neighbours it has; the pinned box is what makes a TILED window keep the
    // size it was tiled at rather than collapsing to some floating default.
    //
    // The ledger entry above still records what it REALLY was, so restore puts
    // the tiled ones back as tiled -- this float is confined to the stash.
    if (const auto STASHTARGET = window->layoutTarget()) {
        STASHTARGET->setFloating(true);
        if (!STASHBOX.empty()) {
            // rememberFloatingSize BEFORE the position write, and not instead of
            // it: the target carries a remembered floating size from whenever it
            // last floated, and a later layout pass will happily reassert that
            // over a box we merely set once. Measured: a stashed window pinned
            // at 1420x854 was found at 710x427 a few actions later -- exactly
            // half, i.e. the remembered size winning. Setting both means the
            // pin and the memory agree and there is nothing left to drift to.
            STASHTARGET->rememberFloatingSize(STASHBOX.size());
            STASHTARGET->setPositionGlobal(STASHBOX);
        }
    }

    // A stashed window must not keep the keyboard. Measured 2026-08-03 by X33's
    // rig: minimize left focus on the window it had just taken off screen, so
    // typing went to something invisible and the dock read the app as still
    // focused -- which is the test `cycle-windows` branches on. Hand the focus
    // to whatever is left on the workspace it came from.
    //
    // A dock FLIGHT defers this (handoffFocus=false): it keeps the window
    // focused so the flying proxy renders bright, and calls handoffMinimizedFocus
    // when the flight lands. The origin workspace is captured in the ledger
    // entry above, so the landing can find it even though the window is stashed.
    if (const auto it = entryFor(window); it != g_entries.end())
        it->moving = false;
    if (handoffFocus)
        handoffMinimizedFocus(window);

    return true;
}

void handoffMinimizedFocus(PHLWINDOW window) {
    if (!window || !Desktop::focusState()->isWindowActive(window))
        return;

    // The window is stashed now; its origin workspace is the ledger's, the same
    // one minimize() would have handed off to. Reap-safe: if that workspace is
    // gone (last window minimized), nothing there to focus -> reset.
    const auto IT = entryFor(window);
    if (IT == g_entries.end())
        return;
    const auto ORIGIN = IT->origin.lock();
    PHLWINDOW  next;
    if (ORIGIN && ORIGIN->visible()) {
        for (const auto& CANDIDATE : Desktop::windowState()->windows()) {
            if (CANDIDATE != window && CANDIDATE->mapped() && !CANDIDATE->isHidden() && CANDIDATE->m_workspace == ORIGIN && !Mosaic::miniatureBox(CANDIDATE))
                next = CANDIDATE;
        }
    }

    if (next)
        Desktop::focusState()->fullWindowFocus(next, Desktop::FOCUS_REASON_OTHER);
    else
        Desktop::focusState()->resetWindowFocus();
}

CBox originalBox(PHLWINDOW window) {
    const auto IT = entryFor(window);
    return IT == g_entries.end() ? CBox{} : IT->box;
}

static PHLMONITOR homeMonitor(const SEntry& entry) {
    if (const auto origin = entry.origin.lock(); origin && origin->m_monitor && origin->m_monitor->m_enabled)
        return origin->m_monitor.lock();
    auto MON = State::monitorState()->query().id(entry.monitor).run();
    if (!MON || !MON->m_enabled)
        MON = Desktop::focusState()->monitor();
    return MON;
}

PHLMONITOR originalMonitor(PHLWINDOW window) {
    const auto it = entryFor(window);
    return it == g_entries.end() ? nullptr : homeMonitor(*it);
}

static PHLWORKSPACE restoreWorkspace(const SEntry& entry) {
    if (const auto origin = entry.origin.lock(); origin && origin->m_monitor && origin->m_monitor->m_enabled)
        return origin;
    const auto MON = homeMonitor(entry);
    if (!MON)
        return nullptr;
    if (entry.workspace > 0) {
        // A different desktop may have taken this number during compaction.
        // Recreate a free number, otherwise use the monitor's current desktop.
        if (workspaceByID(entry.workspace))
            return MON->m_activeWorkspace;
        return State::workspaceState()->createNumbered(Workspace::SWorkspaceNumberedID{sc<uint32_t>(entry.workspace)}, MON, entry.workspaceName);
    }
    for (const auto& weak : State::workspaceState()->workspaces()) {
        const auto ws = weak.lock();
        if (ws && !Compat::isSpecial(ws) && ws->addressableName() == entry.workspaceAddress)
            return ws;
    }
    return State::workspaceState()->createNamed(entry.workspaceAddress, MON, entry.workspaceName);
}

bool restore(PHLWINDOW window) {
    // Floated in, then tiled: the client only needs the tile.
    ConfigureHold::CHold oneResize;
    dropDeadEntries();
    Membership::bump("restore");

    if (!window || !window->mapped())
        return false;

    const auto IT = entryFor(window);
    if (IT == g_entries.end() || IT->moving)
        return false;

    // Moves and floating changes emit synchronous callbacks. Leave the entry
    // discoverable, but never keep a reference into the vector across one.
    IT->moving = true;
    const auto ENTRY = *IT;
    const auto WORKSPACE = putBack(window, ENTRY);
    if (const auto current = entryFor(window); current != g_entries.end()) {
        if (!WORKSPACE && window->mapped() && isStash(window->m_workspace))
            current->moving = false;
        else
            g_entries.erase(current);
    }
    if (!WORKSPACE || !window->mapped())
        return false;

    if (const auto MONITOR = WORKSPACE->m_monitor.lock(); MONITOR && MONITOR->m_activeWorkspace != WORKSPACE)
        MONITOR->changeWorkspace(WORKSPACE, false, true, !Hyprdrive::Compat::isSpecial(WORKSPACE)); // 0.56 always focused a special workspace

    // X43: focus and stacking are two different things. A restored window that
    // is merely focused can come back underneath whatever was on top of it.
    Desktop::windowState()->raise(window);
    Desktop::focusState()->fullWindowFocus(window, Desktop::FOCUS_REASON_KEYBIND);

    return true;
}

void restoreAllForUnload() {
    ConfigureHold::CHold oneResize;
    dropDeadEntries();
    // Anything on the stash the ledger does not know (it cannot, normally:
    // adoptStashedWindows ran at load) is put back too, never left behind.
    adoptStashedWindows();

    // The ledger empties first: each move below fires window.moveToWorkspace,
    // and nothing may find a half-restored entry there.
    const auto ENTRIES = std::exchange(g_entries, {});
    for (const auto& ENTRY : ENTRIES) {
        const auto WINDOW = ENTRY.window.lock();
        if (WINDOW && WINDOW->mapped() && isStash(WINDOW->m_workspace))
            putBack(WINDOW, ENTRY);
    }

    // The stash is empty now; this strong ref is all that kept it alive (see
    // stash()). Dropped HERE, while the plugin is still whole, rather than by
    // the static's destructor inside dlclose.
    g_stash.reset();
}

namespace {

// The part of a restore that is the window's own: its desktop (recreated if
// Hyprland reaped it), its tiled/floating state and its box. No workspace
// switch, no focus -- restore() adds those for the user's one window; an
// unload putting every window back must not hop desktops or steal focus.
PHLWORKSPACE putBack(PHLWINDOW window, const SEntry& ENTRY) {
    // Minimizing the last window of a workspace lets Hyprland reap it the
    // moment the user looks away, and without this the window is stranded on
    // the stash with no way back. Measured: leave the workspace and it is gone.
    const auto WORKSPACE = restoreWorkspace(ENTRY);

    if (!WORKSPACE)
        return nullptr;

    Desktop::globalWindowController()->moveWindowToWorkspace(window, WORKSPACE);
    if (!window->m_workspace || isStash(window->m_workspace))
        return nullptr;

    // ponytail: only floating windows own their box. A tiled window's geometry
    // belongs to the layout, and writing it back would fight the retile.
    if (const auto TARGET = window->layoutTarget(); TARGET) {
        // Undo the stash's float -- through the LAYOUT MANAGER, not the target.
        //
        // ITarget::setFloating is a bare flag write (CWindowTarget::setFloating
        // in v0.56.2 sets m_isFloating, clears layout flags, unpins, and nothing
        // else); it never tells the workspace's layout space. The window arrived
        // here still floating -- the stash floats everything -- so the move above
        // filed it in this workspace's FLOATING algorithm, and flipping the flag
        // afterwards left dwindle never knowing it existed: zen came back at full
        // size on top of or behind foot instead of the tiling opening a slot
        // (user, 2026-09-12). Target.cpp's own swap has to follow setFloating
        // with onUpdateSpace() for exactly this reason.
        //
        // changeFloatingMode -> CSpace::toggleTargetFloating does the real work:
        // the algorithm re-files the target, then recalculate() retiles. It is a
        // TOGGLE, hence the comparison -- a floating restore is already floating
        // and must not be flipped. An earlier attempt here called
        // workspace->updateWindows(), which is only the side step inside that
        // toggle and retiles nothing.
        if (TARGET->floating() != ENTRY.floating && TARGET->space())
            g_layoutManager->changeFloatingMode(TARGET);

        if (ENTRY.floating && !ENTRY.box.empty()) {
            CBox box = ENTRY.box;
            // A monitor can move or disappear while the window is parked.
            // Preserve the screen-local offset and recover an off-screen box.
            if (const auto mon = window->m_monitor.lock(); mon && TARGET->space()) {
                box.translate(mon->m_position - ENTRY.monitorPosition);
                const auto& area = TARGET->space()->workArea(true);
                if (!area.empty() && box.intersection(area).empty()) {
                    box.x = std::clamp(box.x, area.x, area.x + std::max(0., area.w - box.w));
                    box.y = std::clamp(box.y, area.y, area.y + std::max(0., area.h - box.h));
                }
            }
            TARGET->setPositionGlobal(box);
        }

        // Z4: warp for TILED restores too. The re-entered window otherwise
        // draws its first frames easing from a transient pre-retile box
        // (measured: 30k of 427k px) -- but the flight already animated the
        // return, so the real window must APPEAR at its place, not animate
        // to it. GNOME's restore does not replay an open animation either.
        TARGET->warpPositionSize();
    }

    FullscreenDesktop::afterRestore(window);
    return window->m_workspace;
}

}

}
