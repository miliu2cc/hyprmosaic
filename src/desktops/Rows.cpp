#include "Rows.hpp"
#include "DesktopOrder.hpp"
#include "HyprCompat.hpp"

#include <hyprland/src/state/WorkspaceState.hpp>

#include <algorithm>

namespace Hyprdrive::Rows {
    namespace {
        bool ordinary(const PHLWORKSPACE& ws) {
            return DesktopOrder::ordinary(ws);
        }
    }

    void init() {}
    void shutdown() {}

    Row of(const PHLMONITOR&) {
        return {};
    }

    Row ofWorkspace(const PHLWORKSPACE&) {
        return {};
    }

    Row containing(WORKSPACEID) {
        return {};
    }

    std::string label(const PHLWORKSPACE& ws) {
        return ws ? std::to_string(Hyprdrive::Compat::id(ws)) : std::string{};
    }

    std::vector<PHLWORKSPACE> members(const Row&) {
        std::vector<PHLWORKSPACE> out;
        for (const auto& REF : State::workspaceState()->workspaces())
            if (const auto WS = REF.lock(); ordinary(WS))
                out.push_back(WS);
        std::ranges::sort(out, [](const PHLWORKSPACE& a, const PHLWORKSPACE& b) { return Hyprdrive::Compat::id(a) < Hyprdrive::Compat::id(b); });
        return out;
    }

    void renumbering(const std::vector<std::pair<PHLWORKSPACE, WORKSPACEID>>&, const std::function<void()>& apply) {
        apply();
    }

    std::string debugReport() {
        return "hyprmosaic rows: implicit global row";
    }
}
