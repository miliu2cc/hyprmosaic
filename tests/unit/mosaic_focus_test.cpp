// MosaicFocus: the Super-hold h/j/k/l assignment is injective, respects the
// four directions when they are available, and still reaches every window in
// the one-normal-plus-two-vertical-miniatures case that motivated it.
#include "MosaicFocus.hpp"

#include <cstdio>

using namespace Hyprdrive::MosaicFocus;

static int  checks = 0, failed = 0;
static void expect(bool ok, const char* what) {
    ++checks;
    if (!ok) {
        ++failed;
        std::printf("FAIL %s\n", what);
    }
}

static void cardinal() {
    const std::vector<SItem> items = {
        {400, 300, 400, 300}, // 0 anchor centre (600, 450)
        {0, 350, 200, 200},   // 1 left
        {1000, 350, 200, 200},// 2 right
        {500, 0, 200, 200},   // 3 up
        {500, 800, 200, 200}, // 4 down
    };
    const auto A = assign(items, 0);
    expect(A[0] == 1, "h targets the left window");
    expect(A[1] == 4, "j targets the down window");
    expect(A[2] == 3, "k targets the up window");
    expect(A[3] == 2, "l targets the right window");
}

static void twoVerticalMiniatures() {
    const std::vector<SItem> items = {
        {700, 300, 400, 400}, // 0 anchor normal window, centre (900, 500)
        {100, 100, 250, 250}, // 1 upper miniature, centre (225, 225)
        {100, 600, 250, 250}, // 2 lower miniature, centre (225, 725)
    };
    const auto A = assign(items, 0);
    bool       seen[3] = {false, false, false};
    int        count   = 0;
    for (const int I : A) {
        if (I < 0)
            continue;
        expect(I != 0, "the anchor is never its own focus target");
        if (I >= 0 && I < 3 && !seen[I]) {
            seen[I] = true;
            ++count;
        }
    }
    expect(count == 2, "both other windows get one distinct key each");
    expect(seen[1] && seen[2], "upper and lower miniatures are both reachable");

    // Walking the snapshot from the upper miniature must still reach the
    // normal window and the lower miniature by different keys.
    const auto FROM_UPPER = assign(items, 1);
    bool       walked[3]  = {false, false, false};
    for (const int I : FROM_UPPER)
        if (I >= 0 && I < 3)
            walked[I] = true;
    expect(walked[0] && walked[2], "from the upper miniature both others are reachable");
}

static void fewerThanFourAndMany() {
    const std::vector<SItem> two = {
        {0, 0, 100, 100},
        {300, 0, 100, 100},
    };
    const auto A2 = assign(two, 0);
    int        real2 = 0;
    for (const int I : A2)
        if (I >= 0)
            ++real2;
    expect(real2 == 1, "one other window uses exactly one key");

    std::vector<SItem> many;
    many.push_back({500, 300, 200, 200});
    for (int i = 0; i < 8; ++i)
        many.push_back({100.0 + (i % 4) * 300, 50.0 + (i / 4) * 450, 100, 100});
    const auto A8 = assign(many, 0);
    bool       used[9] = {};
    bool       ok      = true;
    for (const int I : A8) {
        if (I < 0 || I >= 9 || I == 0 || used[I])
            ok = false;
        else
            used[I] = true;
    }
    expect(ok, "four keys choose four distinct non-anchor windows");
}

static void badAnchor() {
    const std::vector<SItem> items = {{0, 0, 100, 100}};
    const auto A = assign(items, 0);
    expect(A == std::array<int, 4>{-1, -1, -1, -1}, "no other window leaves every key empty");
    expect(assign(items, -1) == A, "invalid anchor leaves every key empty");
}

int main() {
    cardinal();
    twoVerticalMiniatures();
    fewerThanFourAndMany();
    badAnchor();
    std::printf("mosaic_focus_test: %d checks, %d failed\n", checks, failed);
    return failed == 0 ? 0 : 1;
}
