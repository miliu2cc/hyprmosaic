#include "MosaicParts.hpp"
#include "AppSearch.hpp"
#include "IdentityLive.hpp"
#include "MotionMath.hpp"
#include "SearchSession.hpp"
#include "ShowDesktop.hpp"
#include "Window.hpp"

#include <hyprland/src/protocols/core/Compositor.hpp>
#include <hyprland/src/protocols/core/Subcompositor.hpp>
#include <hyprland/src/render/gl/GLTexture.hpp>
#include <hyprland/src/render/pass/TexPassElement.hpp>
#include <hyprutils/animation/BezierCurve.hpp>

#include <map>
#include <ranges>

namespace Hyprdrive::Mosaic {
    namespace {
        using Clock = std::chrono::steady_clock;
        using Geometry = Desktop::View::IGeometric;

        // The client's real size and the visible rectangle have independent
        // lifetimes. Repacking, restoring or reversing a move always starts at
        // the last visible rectangle, never the client's parking position.
        struct SMiniature {
            CMosaicAlgorithm* owner = nullptr;
            PHLWINDOWREF      window;
            PHLWORKSPACEREF   workspace;
            uint64_t          lastUsed = 0;
            CBox              source, slot, from, current, target;
            bool              returning = false, painted = false, watchDirty = true;
            Clock::time_point started;
            float             duration = 0, caption = 0, captionFrom = 0;
            SP<Hyprutils::Animation::CBezierCurve> curve;
            CHyprSignalListener surfaceChanged, nextFrame;
            WP<Aquamarine::IOutput> frameOutput;
            std::vector<CHyprSignalListener> surfaces;
        };

        std::map<uint64_t, SMiniature> g_miniatures;
        PHLWINDOWREF                   g_hovered;

        SMiniature* lookup(const PHLWINDOW& window) {
            if (!window || g_miniatures.empty())
                return nullptr;
            const auto it = g_miniatures.find(window->metadata().stableID());
            return it == g_miniatures.end() ? nullptr : &it->second;
        }

        bool visible(const PHLWORKSPACE& ws) {
            return ws && ws->m_monitor && ws->m_renderOffset && ws->m_alpha &&
                (ws->visible() || ws->m_renderOffset->isBeingAnimated() || ws->m_alpha->isBeingAnimated());
        }

        // The live preview pass fits the client's current aspect into its
        // cell. A client can change aspect during a return or a reversal.
        CBox contentBox(const CBox& slot, const Vector2D& frame, const SBoxExtents& reserved = {}) {
            const Vector2D space = slot.size() - reserved.topLeft - reserved.bottomRight;
            if (frame.x <= 0 || frame.y <= 0 || space.x <= 0 || space.y <= 0)
                return {};
            const double scale = std::min(space.x / frame.x, space.y / frame.y);
            return {slot.pos() + reserved.topLeft + (space - frame * scale) / 2, frame * scale};
        }

        CBox drawnBox(const SMiniature& mini, const PHLWINDOW& w) {
            auto box = contentBox(mini.current, w->size(Geometry::GEOMETRIC_CURRENT));
            if (ShowDesktop::active())
                box.translate(w->position(Geometry::GEOMETRIC_CURRENT) - w->position(Geometry::GEOMETRIC_GOAL));
            return box;
        }

        void damage(const SMiniature& mini) {
            const auto ws = mini.workspace.lock();
            if (g_pHyprRenderer && visible(ws))
                g_pHyprRenderer->damageBox(mini.current.copy().translate(ws->m_renderOffset->value()).expand(8));
        }

        // A frame-only commit or a clipped child may not get a frame event
        // from the preview pass. Follow the workspace's output across moves.
        void requestFrame(SMiniature& mini, const PHLMONITOR& monitor) {
            if (!monitor || !monitor->m_output || (mini.nextFrame && mini.frameOutput == monitor->m_output))
                return;
            mini.frameOutput = monitor->m_output;
            mini.nextFrame = monitor->m_output->events.frame.listen([ref = mini.window] {
                const auto window = ref.lock();
                auto* pending = lookup(window);
                if (!pending)
                    return;
                pending->nextFrame.reset();
                if (const auto tree = window->resource()) {
                    const auto now = Time::steadyNow();
                    tree->breadthfirst([&](const auto& child, const Vector2D&, void*) { child->frame(now); }, nullptr);
                }
            });
            monitor->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_NEEDS_FRAME);
        }

        void onCommit(const PHLWINDOWREF& ref, const WP<CWLSurfaceResource>& node) {
            const auto w = ref.lock();
            const auto surface = node.lock();
            auto* mini = lookup(w);
            if (!mini || !surface)
                return;

            auto changed = surface->m_current.updated;
            changed.bits.frame = changed.bits.presentation = changed.bits.input = false;
            if (changed.all) {
                OverviewWindow::notifySurfaceCommit(surface);
                damage(*mini);
            }
            const auto ws = mini->workspace.lock();
            if (!surface->m_current.callbacks.empty() && visible(ws))
                requestFrame(*mini, ws->m_monitor.lock());
        }

        void watchSurfaces(SMiniature& mini, const PHLWINDOW& w) {
            const auto tree = w->resource();
            mini.surfaces.clear();
            mini.watchDirty = false;
            if (!tree)
                return;
            const PHLWINDOWREF ref = w;
            // Rebind on the next frame, after the surface tree has settled.
            const auto changed = [ref] {
                if (auto* item = lookup(ref.lock())) {
                    item->watchDirty = true;
                    damage(*item);
                }
            };
            tree->breadthfirst([&](const SP<CWLSurfaceResource>& surface, const Vector2D&, void*) {
                const WP<CWLSurfaceResource> node = surface;
                OverviewWindow::notifySurfaceCommit(surface);
                mini.surfaces.emplace_back(surface->m_events.commit.listen([ref, node] { onCommit(ref, node); }));
                mini.surfaces.emplace_back(surface->m_events.newSubsurface.listen(changed));
                for (const auto& sub : surface->m_subsurfaces)
                    if (const auto child = sub.lock())
                        mini.surfaces.emplace_back(child->m_events.destroy.listen(changed));
            }, nullptr);
        }

        void park(const SMiniature& mini, const PHLWINDOW& w) {
            const auto target = w->layoutTarget();
            if (!target)
                return;
            double right = 0;
            for (const auto& output : State::monitorState()->monitors())
                right = std::max(right, output->m_position.x + output->m_size.x);
            const CBox parking{right + 64, mini.slot.y, mini.source.w, mini.source.h};
            // Keep layout navigation and drop calculations in the on-screen
            // slot. CWindowTarget::updatePos can clamp visualBox into the
            // work area, so apply the client's actual coordinates separately.
            target->Layout::ITarget::setPositionGlobal({.logicalBox = mini.slot, .visualBox = parking.copy().addExtents(w->getFullWindowReservedArea())});
            if (w->geometricBox(Geometry::GEOMETRIC_GOAL) != parking) {
                w->setBox(parking);
                w->finishAnimation();
                w->sendWindowSize();
            }
        }

        void moveTo(SMiniature& mini, const PHLWINDOW& w, const CBox& destination, bool returning) {
            const bool sameTarget = mini.returning == returning && mini.target == destination;
            if (sameTarget && mini.duration <= 0)
                return;
            const auto& tree = ::Config::animationTree();
            const bool enabled = Motion::Clock::enabled() && !w->m_ruleApplicator->noAnim().valueOrDefault() && visible(mini.workspace.lock());
            const auto leaf = tree && enabled ? tree->getAnimationPropertyConfig("windowsMove") : nullptr;
            const auto config = leaf && leaf->pValues ? leaf->pValues.lock() : leaf;
            const bool animate = config && config->internalEnabled && config->internalSpeed > 0 && mini.current != destination;
            if (sameTarget && animate)
                return;
            damage(mini);
            mini.from = mini.current;
            mini.captionFrom = mini.caption;
            mini.target = destination;
            mini.returning = returning;
            mini.started = Clock::now();
            mini.duration = 0;
            mini.curve.reset();
            if (animate) {
                mini.duration = config->internalSpeed * 100.F;
                if (Animation::mgr() && !config->internalBezier.empty())
                    mini.curve = Animation::mgr()->getBezier(config->internalBezier);
                armCanvasTick();
            } else {
                mini.current = destination;
                mini.caption = returning ? 0.F : 1.F;
                damage(mini);
            }
        }

        void project(CMosaicAlgorithm* owner, const PHLWINDOW& w, const CBox& slot, uint64_t lastUsed) {
            auto* existing = lookup(w);
            if (!existing)
                g_pHyprRenderer->damageWindow(w);
            auto& mini = g_miniatures[w->metadata().stableID()];
            if (!existing || mini.returning) {
                mini.owner = owner;
                mini.window = w;
                mini.workspace = w->m_workspace;
                mini.source = w->geometricBox(Geometry::GEOMETRIC_GOAL);
                if (!existing) {
                    mini.current = w->geometricBox(Geometry::GEOMETRIC_CURRENT);
                    if (mini.current.empty())
                        mini.current = mini.source;
                    w->setInputBlocked(Desktop::View::FOCUS_BLOCK_MONOCLE_INACTIVE, true);
                    mini.surfaceChanged = w->backend().m_events.surfaceChanged.listen([ref = mini.window](const auto&) {
                        if (auto* item = lookup(ref.lock())) {
                            item->watchDirty = true;
                            damage(*item);
                        }
                    });
                    watchSurfaces(mini, w);
                }
            }
            mini.slot = slot;
            mini.lastUsed = lastUsed;
            park(mini, w);
            moveTo(mini, w, contentBox(slot, mini.source.size(), w->getFullWindowReservedArea()), false);
        }

        void drawCaption(const PHLWINDOW& w, const CBox& box, float scale, float alpha) {
            if (alpha <= 0 || box.w < 32 * scale || box.h < 32 * scale)
                return;
            const auto drawTexture = [&](const SP<Render::ITexture>& texture, const CBox& rect) {
                CTexPassElement::SRenderData data;
                data.tex = texture;
                data.box = rect.copy().round();
                data.a = alpha;
                g_pHyprRenderer->addPassElement(g_pHyprRenderer->context(), makeUnique<CTexPassElement>(data));
            };
            const bool showTitle = g_hovered == w || Desktop::focusState()->window() == w;
            const auto icon = OverviewRender::appIcon(AppSearch::iconForClass(AppIdentity::groupKey(w)));
            const double side = std::min({box.w * .3, box.h * .33, 44. * scale});
            if (icon && icon->ok())
                drawTexture(icon, {box.middle().x - side / 2, box.y + box.h - side - 6 * scale, side, side});
            if ((!showTitle && icon && icon->ok()) || box.w < 80 * scale || box.h < 60 * scale)
                return;
            const auto& title = w->metadata().title();
            const auto text = OverviewRender::text(title.empty() ? w->metadata().appID() : title, CHyprColor{1.F, 1.F, 1.F, 1.F},
                                                   sc<int>(std::round(13 * scale)), false, "", sc<int>(box.w - 28 * scale), 500);
            if (!text || !text->ok())
                return;
            const Vector2D pad{7 * scale, 4 * scale};
            const CBox label{box.middle().x - text->m_size.x / 2., box.y + 10 * scale, text->m_size.x, text->m_size.y};
            OverviewRender::ringedPlate({label.pos() - pad, label.size() + pad * 2}, sc<int>(8 * scale), 2.F, {}, 0,
                                        CHyprColor{0.05F, 0.05F, 0.06F, 0.86F}, alpha);
            drawTexture(text, label);
        }
    }

    bool CMosaicAlgorithm::adaptiveEnabled() const {
        const auto ws = workspace();
        return Config::getMosaicAdaptive() && !canvasOn() && ws && !Compat::isSpecial(ws);
    }

    std::optional<MosaicAdaptive::SPlan> CMosaicAlgorithm::adaptivePlan(const MosaicStack::SItems& items, const MosaicPack::SRect& area,
                                                                       const MosaicPack::PackHint* hint, const PHLWINDOW& newcomer) const {
        std::vector<const SMosaicEntry*> entries;
        entries.reserve(m_entries.size());
        for (const auto& entry : m_entries)
            if (!entry.target.expired())
                entries.push_back(&entry);
        std::vector<MosaicAdaptive::SItem> windows(items.sizes.size());
        for (size_t i = 0; i < windows.size(); ++i) {
            auto& item = windows[i];
            const auto& members = items.who[i];
            item.preferred = {items.sizes[i].w, items.sizes[i].h};
            for (const auto index : members)
                item.lastUsed = std::max(item.lastUsed, index < entries.size() ? entries[index]->lastUsed : m_recency + 1);
            const auto index = members.front();
            const auto target = index < entries.size() ? entries[index]->target.lock() : newcomer ? newcomer->layoutTarget() : nullptr;
            const auto w = target ? target->window() : newcomer;
            if (!w || !target || members.size() > 1 || target->type() != Layout::TARGET_TYPE_WINDOW || target->isPseudo()) {
                item.fixed = true;
                continue;
            }
            const auto reserved = w->getFullWindowReservedArea();
            const auto inset = reserved.topLeft + reserved.bottomRight;
            const auto min = target->minSize().value_or(Vector2D{});
            const auto max = target->maxSize().value_or(Vector2D{});
            item.inset = {inset.x, inset.y};
            item.minimum = {std::max(MIN_WINDOW_SIZE, min.x) + inset.x, std::max(MIN_WINDOW_SIZE, min.y) + inset.y};
            item.maximum = {max.x > 0 ? max.x + inset.x : 0, max.y > 0 ? max.y + inset.y : 0};
            const auto* mini = lookup(w);
            item.projected = mini && !mini->returning;
            const auto frame = item.projected ? mini->source.size() : w->size(Geometry::GEOMETRIC_GOAL);
            item.frame = {frame.x, frame.y};
            item.canProject = w != newcomer && w != Desktop::focusState()->window() && w->mapped() && !w->isHidden() && !Compat::pinned(w) &&
                !w->shouldntFocus() && !w->m_ruleApplicator->noFocus().valueOrDefault() && !w->m_ruleApplicator->noScreenShare().valueOrDefault() &&
                frame.x > 0 && frame.y > 0 && w->resource() && w->resource()->m_current.texture && !Flight::restoringForFlight(w) && !Flight::hasFlight(w);
        }
        return MosaicAdaptive::plan(windows, area, looseArea(), innerGap(), hint,
                                    {sc<double>(Config::getMosaicMiniatureSize()), sc<double>(Config::getMosaicRestoreMargin())});
    }

    void CMosaicAlgorithm::placeAdaptive(const MosaicAdaptive::SPlan& plan, const MosaicStack::SItems& items, const std::vector<MosaicPack::SRect>& sizes) {
        const auto boxes = MosaicStack::expand(items, plan.boxes, sizes, innerGap());
        for (size_t i = 0; i < m_entries.size(); ++i) {
            const auto target = m_entries[i].target.lock();
            if (!target)
                continue;
            const auto w = target->window();
            const auto& box = boxes[i];
            const CBox slot{box.x, box.y, box.w, box.h};
            // Capture the visible bounds before either path warps the client.
            if (auto* mini = lookup(w); mini && mini->duration > 0)
                mini->current = contentBox(mini->current, w->size(Geometry::GEOMETRIC_CURRENT));
            if (w && plan.miniature[items.itemOf[i]]) {
                project(this, w, slot, m_entries[i].lastUsed);
                continue;
            }
            target->setPositionGlobal(Layout::STargetBox{.logicalBox = slot, .visualBox = slot});
            if (auto* mini = lookup(w)) {
                target->warpPositionSize();
                moveTo(*mini, w, w->geometricBox(Geometry::GEOMETRIC_GOAL), true);
                if (mini->duration <= 0 || w->m_ruleApplicator->noScreenShare().valueOrDefault())
                    releaseMiniature(w);
            }
        }
    }

    std::optional<CBox> miniatureBox(const PHLWINDOW& window) {
        if (const auto* mini = lookup(window))
            return drawnBox(*mini, window);
        return std::nullopt;
    }

    bool miniaturesAnimating(const PHLMONITOR& monitor) {
        if (!monitor)
            return false;
        for (const auto& [_, mini] : g_miniatures) {
            if (mini.duration <= 0)
                continue;
            const auto WS = mini.workspace.lock();
            if (WS && WS->m_monitor == monitor)
                return true;
        }
        return false;
    }

    void onRestoreLanded(const PHLWINDOW& window) {
        for (auto* algorithm : g_instances)
            if (algorithm->holds(window))
                algorithm->restoreLanded();
    }

    std::optional<CBox> miniatureSourceBox(const PHLWINDOW& window) {
        if (const auto* mini = lookup(window))
            return mini->source;
        return std::nullopt;
    }

    PHLWINDOW miniatureAt(const Vector2D& point) {
        if (g_miniatures.empty())
            return nullptr;
        const auto monitor = State::monitorState()->query().vec(point).run();
        if (!monitor || !monitor->m_activeWorkspace || monitor->m_activeSpecialWorkspace || scrollOverviewForMonitor(monitor) ||
            Fullscreen::controller()->hasFullscreen(monitor->m_activeWorkspace, true))
            return nullptr;
        // Moving previews can overlap. Hit the last one painted first.
        for (const auto& [_, mini] : g_miniatures | std::views::reverse) {
            if (mini.returning || mini.workspace != monitor->m_activeWorkspace)
                continue;
            const auto w = mini.window.lock();
            if (!w || !w->mapped() || w->isHidden() || !drawnBox(mini, w).containsPoint(point - mini.workspace->m_renderOffset->value()))
                continue;
            // The projection lives below native windows, including floats.
            if (Desktop::viewState()->hitTest().windowAt(point, Desktop::View::RESERVED_EXTENTS | Desktop::View::INPUT_EXTENTS | Desktop::View::ALLOW_FLOATING))
                return nullptr;
            return w;
        }
        return nullptr;
    }

    namespace MosaicDetail {
        void releaseMiniature(const PHLWINDOW& w) {
            const auto* mini = lookup(w);
            if (!mini)
                return;
            damage(*mini);
            const auto source = mini->source;
            const bool parked = !mini->returning;
            if (w == g_hovered)
                g_hovered.reset();
            g_miniatures.erase(w->metadata().stableID());
            w->setInputBlocked(Desktop::View::FOCUS_BLOCK_MONOCLE_INACTIVE, false);
            if (!w->mapped() || !g_pCompositor || g_pCompositor->m_isShuttingDown)
                return;
            if (parked) {
                w->setBox(source);
                w->finishAnimation();
                w->sendWindowSize();
            }
            g_pHyprRenderer->damageWindow(w);
        }

        void clearMiniatures(CMosaicAlgorithm* owner) {
            std::vector<PHLWINDOW> release;
            std::erase_if(g_miniatures, [](const auto& entry) { return entry.second.window.expired(); });
            for (const auto& [_, mini] : g_miniatures)
                if (mini.owner == owner)
                    release.emplace_back(mini.window.lock());
            for (const auto& w : release)
                releaseMiniature(w);
        }

        void hoverMiniature(bool blocked) {
            if (g_miniatures.empty())
                return;
            const auto over = blocked ? PHLWINDOW{} : miniatureAt(g_pInputManager->getMouseCoordsInternal());
            if (over == g_hovered)
                return;
            if (const auto* before = lookup(g_hovered.lock()))
                damage(*before);
            if (const auto* after = lookup(over))
                damage(*after);
            g_hovered = over;
        }

        void restoreRecentMiniature() {
            const auto monitor = Desktop::focusState()->monitor();
            if (!monitor || !monitor->m_activeWorkspace || monitor->m_activeSpecialWorkspace)
                return;
            const SMiniature* recent = nullptr;
            for (const auto& [_, mini] : g_miniatures)
                if (mini.window && mini.workspace == monitor->m_activeWorkspace && !mini.returning && (!recent || recent->lastUsed < mini.lastUsed))
                    recent = &mini;
            if (recent)
                Desktop::focusState()->fullWindowFocus(recent->window.lock(), Desktop::FOCUS_REASON_KEYBIND);
        }

        bool tickMiniatures(Clock::time_point now) {
            bool busy = false;
            std::vector<PHLWINDOW> landed;
            for (auto& [_, mini] : g_miniatures) {
                if (mini.duration <= 0)
                    continue;
                damage(mini);
                const auto w = mini.window.lock();
                const bool snap = !w || w->m_ruleApplicator->noAnim().valueOrDefault();
                const float t = snap ? 1.F : std::clamp(Motion::Clock::animMsBetween(now, mini.started) / mini.duration, 0.F, 1.F);
                const float eased = mini.curve && t < 1 ? std::clamp(mini.curve->getYForPoint(t), 0.F, 1.F) : t;
                mini.current = Motion::lerp(mini.from, mini.target, eased);
                mini.caption = std::lerp(mini.captionFrom, mini.returning ? 0.F : 1.F, eased);
                damage(mini);
                if (t < 1) {
                    busy = true;
                    continue;
                }
                mini.duration = 0;
                if (mini.returning && w)
                    landed.emplace_back(w);
            }
            for (const auto& w : landed)
                releaseMiniature(w);
            return busy;
        }

        void prepareMiniatures(const PHLMONITOR& monitor) {
            for (auto& [_, mini] : g_miniatures) {
                const auto ws = mini.workspace.lock();
                const auto w = mini.window.lock();
                if (!w || !visible(ws) || ws->m_monitor != monitor) {
                    // A preview painted last frame is not drawn when its
                    // workspace stops being visible (or is being prepared for
                    // another output). Without a full-screen wallpaper layer
                    // redrawing the screen every frame, its pixels would stay
                    // behind as a ghost after a workspace switch; damage the
                    // monitor that still holds the stale frame.
                    if (mini.painted) {
                        if (g_pHyprRenderer)
                            if (const auto OLD = ws ? ws->m_monitor.lock() : PHLMONITOR{}; OLD)
                                g_pHyprRenderer->damageMonitor(OLD);
                        mini.painted = false;
                    }
                    continue;
                }
                mini.painted = false;
                if (mini.watchDirty)
                    watchSurfaces(mini, w);
                if (mini.nextFrame && mini.frameOutput != monitor->m_output)
                    requestFrame(mini, monitor);
                if (!Fullscreen::controller()->hasFullscreen(ws, true))
                    monitor->m_solitaryClient.reset();
            }
        }
    }

    void renderMiniatures(PHLMONITOR monitor) {
        if (!monitor || g_miniatures.empty() || g_pHyprRenderer->context().readOnlyEffects() || g_pHyprRenderer->context().m_renderingSnapshot)
            return;
        for (auto& [_, mini] : g_miniatures) {
            const auto ws = mini.workspace.lock();
            const auto w = mini.window.lock();
            if (mini.painted || !w || !w->mapped() || w->isHidden() || !w->resource() || !visible(ws) || ws->m_monitor != monitor ||
                ws->m_alpha->value() <= 0 || Fullscreen::controller()->hasFullscreen(ws, true) || w->m_ruleApplicator->noScreenShare().valueOrDefault() || Flight::hasFlight(w))
                continue;
            const auto offset = ws->m_renderOffset->value();
            const auto box = drawnBox(mini, w).translate(offset - monitor->m_position).scale(monitor->m_scale);
            if (box.empty() || !box.overlaps(CBox{Vector2D{}, monitor->m_size * monitor->m_scale}))
                continue;
            mini.painted = true;
            OverviewWindow::renderOverviewWindow(g_overviewRegistry.search, {
                .monitor = monitor, .window = w, .windowBox = box, .now = Time::steadyNow(),
                .scaleBlurToRenderScale = false, .dockLivePreview = true, .alpha = ws->m_alpha->value(), .ownsRenderPass = false,
            });
            drawCaption(w, box, monitor->m_scale, mini.caption * ws->m_alpha->value());
        }
    }
}
