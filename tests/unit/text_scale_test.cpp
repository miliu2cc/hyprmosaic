// General text size and the search results' independent scale.
#include "../../src/core/TextScale.hpp"
#include <cstdio>

static int g_checks = 0, g_fail = 0;
static void check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) {
        ++g_fail;
        std::printf("FAIL: %s\n", what);
    }
}
static bool near(float a, float b) {
    return std::fabs(a - b) < 0.001F;
}

int main() {
    using namespace Hyprdrive::TextScale;
    check(generalScale("default", 0.8F) == 1.F && generalScale("system", 0.8F) == 1.F && generalScale("unknown", 0.8F) == 1.F, "default and legacy sizes use the original scale");
    check(near(generalScale("custom", 0.85F), 0.85F) && near(generalScale("custom", 1.15F), 1.15F), "custom scale follows the setting");
    check(generalScale("custom", 0.1F) == MIN_SCALE && generalScale("custom", 2.F) == MAX_SCALE, "custom scale respects the rendering limits");
    check(generalScale("custom", NAN) == 1.F, "invalid custom scale falls back to default");
    check(scaled(15, 10.F / 12.F) == 13 && scaled(12, 1.F) == 12 && scaled(1, 0.5F) == 1 && scaled(16, 1.5F) == 24, "sizes round, never below 1");
    check(resultsScale("default", 1.4F) == 1.F && resultsScale("", 1.4F) == 1.F && resultsScale("huge", 1.4F) == 1.F, "results: default (and anything unknown) is exactly 1");
    check(near(resultsScale("small", 1.F), 0.9F) && near(resultsScale("large", 1.F), 1.15F) && near(resultsScale("larger", 1.F), 1.3F), "results: the presets");
    check(near(resultsScale("custom", 1.25F), 1.25F) && near(resultsScale("custom", 3.F), RESULTS_MAX) && near(resultsScale("custom", 0.1F), RESULTS_MIN),
          "results: custom, clamped to 0.8-1.5");
    check(resultsScale("custom", NAN) == 1.F, "results: a custom that is not a number is 1");
    std::printf("text_scale_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
