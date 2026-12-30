#pragma once

// A row of desktop numbers. Rows are implicit and unbounded: every desktop is
// numbered on the one global number line. The bounded-row helpers remain so
// callers that understand rows stay source compatible.
#include <cstdint>

namespace Hyprdrive {
    struct Row {
        using Id = long long;

        // Overflow ids: far above any block Omarchy hands out (lowest free
        // block first, one per monitor ever seen), one span per block.
        static constexpr Id OVERFLOW_ORIGIN = 1'000'000;
        static constexpr Id OVERFLOW_SPAN   = 1'000;

        Id   base        = 0;
        Id   capacity    = 0; // the block's own slots; 0 = the implicit, unbounded row
        Id   overflow    = 0; // the id before the first overflow id (bounded rows)
        bool provisional = false;

        static constexpr Row block(Id index, Id slots, bool provisional = false) {
            return {.base = index * slots, .capacity = slots, .overflow = OVERFLOW_ORIGIN + index * OVERFLOW_SPAN, .provisional = provisional};
        }

        constexpr bool bounded() const {
            return capacity > 0;
        }
        constexpr Id first() const {
            return base + 1;
        }
        // The highest slot a row can have (the implicit row: none).
        constexpr Id lastSlot() const {
            return bounded() ? capacity + OVERFLOW_SPAN : INT64_MAX;
        }
        // The desktop's place in the row, 1-based; 0 when the id is not in it.
        constexpr Id slot(Id id) const {
            if (!bounded())
                return id >= 1 ? id - base : 0;
            if (id > base && id <= base + capacity)
                return id - base;
            if (id > overflow && id <= overflow + OVERFLOW_SPAN)
                return capacity + (id - overflow);
            return 0;
        }
        constexpr bool contains(Id id) const {
            return slot(id) > 0;
        }
        // In the block itself (not its overflow).
        constexpr bool inBlock(Id id) const {
            const Id S = slot(id);
            return S > 0 && (!bounded() || S <= capacity);
        }
        constexpr bool inOverflow(Id id) const {
            return bounded() && slot(id) > capacity;
        }
        // The id of a slot. A slot below 1 gives base + slot (below the row:
        // DesktopPlan::check refuses it), one past the overflow gives 0.
        constexpr Id idOf(Id s) const {
            if (!bounded() || s <= capacity)
                return base + s;
            if (s <= capacity + OVERFLOW_SPAN)
                return overflow + (s - capacity);
            return 0;
        }
        // Where an id falls on this row's slot line for a range ("every desktop
        // from `from` on"): its slot. The implicit row also takes ids below 1
        // as they are (shift(0, -1) must stay refusable as BelowOne); a bounded
        // row has no place for an id outside it: nullopt-like 0.
        constexpr Id rank(Id id) const {
            if (!bounded())
                return id;
            return slot(id);
        }
    };

    constexpr bool sameRow(const Row& a, const Row& b) {
        return a.base == b.base && a.capacity == b.capacity && a.overflow == b.overflow;
    }
}
