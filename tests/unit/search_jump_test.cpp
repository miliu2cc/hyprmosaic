#include "SearchJump.hpp"

#include <cassert>
#include <cstdio>
#include <numeric>

int main() {
    Hyprdrive::SearchJump::CBindings keys;
    const uint64_t first[] = {8, 12, 8, 0};
    keys.update(first, false);
    assert(keys.letter(8) == 'A' && keys.letter(12) == 'B' && keys.letter(0) == 'C');
    assert(keys.target('C') == 0 && !keys.target('D') && !keys.target('a') && !keys.target('@'));

    // Reordering must not remap a displayed chord. While Super is down, a
    // departed result must not donate its key to a newly arrived window.
    const uint64_t next[] = {0, 100, 8};
    keys.update(next, true);
    assert(keys.target('B') == 12 && !keys.letter(100));
    keys.update(next, false);
    assert(keys.target('B') == 100 && keys.target('A') == 8 && keys.target('C') == 0);

    keys.update({}, false);
    assert(keys.empty());
    std::array<uint64_t, 28> many;
    std::iota(many.begin(), many.end(), 42);
    keys.update(many, true);
    assert(keys.target('A') == 42 && keys.target('Z') == 67 && !keys.letter(68));
    keys.update(std::span{many}.subspan(1), false);
    assert(keys.target('A') == 68 && keys.target('Z') == 67 && !keys.letter(69));
    std::puts("search_jump_test: stable keys, held chord, reset and capacity OK");
}
