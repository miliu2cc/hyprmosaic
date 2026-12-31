#pragma once

// Directional Super-hold focus assignment for Mosaic (MosaicGestures.cpp).
//
// The live directional neighbour search could not reach every window when
// focusing a miniature made adaptive Mosaic re-pack the desktop: each key
// looked for the next window against boxes that the previous focus had already
// moved. Here an assignment is solved once against a stable layout snapshot:
// h/j/k/l each get at most one distinct window, preferring the direction the
// key names (h left, j down, k up, l right) and falling back to the next best
// distinct window when that direction is empty. The same snapshot is reused
// while Super stays held, so adaptive reflow cannot steal a target.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace Hyprdrive::MosaicFocus {
    struct SItem {
        double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
    };

    // Indices into `items`: 0 = h (left), 1 = j (down), 2 = k (up), 3 = l (right).
    // -1 means that key has no distinct target (fewer than four other windows).
    inline std::array<int, 4> assign(const std::vector<SItem>& items, int anchor) {
        std::array<int, 4> out{-1, -1, -1, -1};
        if (anchor < 0 || anchor >= static_cast<int>(items.size()))
            return out;

        std::vector<int> others;
        others.reserve(items.size());
        for (int i = 0; i < static_cast<int>(items.size()); ++i)
            if (i != anchor)
                others.push_back(i);
        if (others.empty())
            return out;

        // A 4 x N assignment problem with four extra dummy columns so a key
        // with no distinct window left stays unassigned. Rectangular Hungarian:
        // rows <= columns always holds (N real + 4 dummy >= 4).
        constexpr int KEYS = 4;
        const int     ROWS = KEYS, COLS = static_cast<int>(others.size()) + KEYS;
        constexpr double WRONG_DIRECTION = 1'000'000.0;
        constexpr double NO_TARGET       = 1'000'000'000.0;
        constexpr double INF             = 1e100;

        const double ax = items[anchor].x + items[anchor].w / 2.0;
        const double ay = items[anchor].y + items[anchor].h / 2.0;
        static constexpr double DX[KEYS] = {-1.0, 0.0, 0.0, 1.0};
        static constexpr double DY[KEYS] = {0.0, 1.0, -1.0, 0.0};

        std::vector<std::vector<double>> cost(ROWS + 1, std::vector<double>(COLS + 1, NO_TARGET));
        for (int r = 0; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                if (c >= static_cast<int>(others.size())) {
                    cost[r + 1][c + 1] = NO_TARGET;
                    continue;
                }
                const auto& it = items[others[c]];
                const double X = it.x + it.w / 2.0 - ax;
                const double Y = it.y + it.h / 2.0 - ay;
                const double ALONG  = X * DX[r] + Y * DY[r];
                const double ACROSS = std::abs(X * DY[r] - Y * DX[r]);
                const double DIST   = std::hypot(X, Y);
                if (ALONG > 1.0)
                    cost[r + 1][c + 1] = ALONG + 2.0 * ACROSS;
                else
                    cost[r + 1][c + 1] = WRONG_DIRECTION + DIST + 2.0 * ACROSS;
            }
        }

        // Hungarian algorithm (min-cost matching, rows <= columns).
        std::vector<double> u(ROWS + 1, 0.0), v(COLS + 1, 0.0);
        std::vector<int>    p(COLS + 1, 0), way(COLS + 1, 0);
        for (int i = 1; i <= ROWS; ++i) {
            p[0] = i;
            int              j0 = 0;
            std::vector<double> minv(COLS + 1, INF);
            std::vector<char>   used(COLS + 1, 0);
            do {
                used[j0] = 1;
                const int i0 = p[j0];
                double    delta = INF;
                int       j1    = 0;
                for (int j = 1; j <= COLS; ++j) {
                    if (used[j])
                        continue;
                    const double CUR = cost[i0][j] - u[i0] - v[j];
                    if (CUR < minv[j]) {
                        minv[j] = CUR;
                        way[j]  = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1    = j;
                    }
                }
                for (int j = 0; j <= COLS; ++j) {
                    if (used[j]) {
                        u[p[j]] += delta;
                        v[j] -= delta;
                    } else
                        minv[j] -= delta;
                }
                j0 = j1;
            } while (p[j0] != 0);
            do {
                const int j1 = way[j0];
                p[j0]        = p[j1];
                j0           = j1;
            } while (j0 != 0);
        }

        for (int j = 1; j <= static_cast<int>(others.size()); ++j)
            if (p[j] >= 1 && p[j] <= ROWS)
                out[p[j] - 1] = others[j - 1];
        return out;
    }
}
