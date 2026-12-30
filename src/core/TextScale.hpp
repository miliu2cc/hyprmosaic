#pragma once

#include <algorithm>
#include <cmath>
#include <string>

namespace Hyprdrive::TextScale {
    constexpr float MIN_SCALE = 0.5F;
    // GROWS TO 14, NO FURTHER (measured in the rig, 2026-11-14): the search
    // results card's rows and its preview pane are a fixed height, and past
    // 14/12 a group's heading meets its first row and the preview loses lines.
    constexpr float MAX_SCALE = 14.F / 12.F;

    // Only an explicit custom size overrides the default, including in old
    // configs that still request the retired "system" mode.
    inline float generalScale(const std::string& mode, float custom) {
        if (mode != "custom" || !std::isfinite(custom))
            return 1.F;
        return std::clamp(custom, MIN_SCALE, MAX_SCALE);
    }

    // THE SEARCH RESULTS' OWN SIZE (#19, owner 2026-11-24): the results card
    // under the pill -- its headings, rows, their descriptions, the preview
    // pane and its key hints -- at a size of its own, MULTIPLIED with the text
    // size above. Unlike that one it is not capped at 14/12: the card's rows,
    // headings, gaps, pane and row budget are laid out at this factor too
    // (SearchView.cpp, SearchBand.hpp), so the text never outgrows its rows.
    // search:results_text_size is small, default, large, larger or custom
    // (search:results_text_scale); anything else is default.
    constexpr float RESULTS_MIN = 0.8F;
    constexpr float RESULTS_MAX = 1.5F;
    inline float resultsScale(const std::string& mode, float custom) {
        if (mode == "small")
            return 0.9F;
        if (mode == "large")
            return 1.15F;
        if (mode == "larger")
            return 1.3F;
        if (mode == "custom")
            return std::isfinite(custom) ? std::clamp(custom, RESULTS_MIN, RESULTS_MAX) : 1.F;
        return 1.F;
    }

    // A font size in px under `scale`; never below 1.
    inline int scaled(int fontSize, float scale) {
        return std::max(1, static_cast<int>(std::lround(static_cast<float>(fontSize) * scale)));
    }
}
