#pragma once

#include "globals.hpp"
#include "Row.hpp"

#include <functional>
#include <string>
#include <utility>
#include <vector>

// Each monitor's row of desktops. HyprMosaic numbers desktops on one global row;
// this interface stays as the small indirection callers already use.
namespace Hyprdrive::Rows {
    void init();
    void shutdown();

    Row of(const PHLMONITOR& monitor);
    Row ofWorkspace(const PHLWORKSPACE& ws);
    Row containing(WORKSPACEID id);

    // What a strip cell says for this desktop: its number.
    std::string label(const PHLWORKSPACE& ws);
    // The ordinary desktops, sorted by id.
    std::vector<PHLWORKSPACE> members(const Row& row);

    // DesktopOrder::renumber applies its checked plan through this.
    void renumbering(const std::vector<std::pair<PHLWORKSPACE, WORKSPACEID>>& moves, const std::function<void()>& apply);

    // `hyprmosaic:debug rows`.
    std::string debugReport();
}
