#pragma once

// Adaptive size allocation, independent of the compositor. The existing packer
// still decides *where* windows go (including drag hints and eased margins).
// Only trial sizes change here, never a window's remembered preference.
#include "MosaicPack.hpp"

namespace Hyprdrive::MosaicAdaptive {
    using MosaicPack::SRect;
    using MosaicPack::SSize;

    struct SItem {
        SSize    preferred;
        SSize    minimum;
        SSize    maximum; // zero on an axis means unconstrained
        SSize    frame;   // unscaled client, excluding decorations
        SSize    inset;
        uint64_t lastUsed = 0;
        bool     canProject = false;
        bool     projected = false;
        bool     fixed = false; // a stack, pseudotile, or an ongoing resize
    };

    struct SOptions {
        double miniatureSize = 256;
        double restoreMargin = 24;
    };

    struct SPlan {
        std::vector<SRect> boxes;
        std::vector<bool>  miniature;
    };

    struct SBounds {
        SSize  preferred, threshold, minimum, miniature, floor;
        size_t demoteAt = std::numeric_limits<size_t>::max();
        double rate = 1;
    };

    inline SSize interpolate(SSize from, SSize to, double amount) {
        return {std::round(std::lerp(from.w, to.w, amount)), std::round(std::lerp(from.h, to.h, amount))};
    }

    inline SBounds bounds(const SItem& item, const SRect& area, const SOptions& options) {
        if (item.fixed)
            return {item.preferred, item.preferred, item.preferred, {}, {}};

        SBounds result{};
        result.minimum = {std::max(std::ceil(item.minimum.w), item.inset.w + 1), std::max(std::ceil(item.minimum.h), item.inset.h + 1)};
        // Both axes follow the same path to the client minimum. The first
        // midpoint crossing is the threshold, with at least one visible step
        // of compression even when the preference is below that midpoint.
        double crossing = 1, step = 1;
        const auto axis = [&](double value, double low, double high, double available, double inset) {
            const double ceiling = std::max(low, std::floor(high > 0 ? std::min(high, available) : available));
            const double preferred = std::clamp(std::round(value), low, ceiling);
            if (preferred > low) {
                const double threshold = std::min(preferred, std::round(std::midpoint(low, ceiling)));
                crossing = std::min(crossing, (preferred - threshold) / (preferred - low));
                step = std::min(step, 0.1 * (preferred - inset) / (preferred - low));
            }
            return preferred;
        };
        result.preferred = {axis(item.preferred.w, result.minimum.w, item.maximum.w, area.w, item.inset.w),
                            axis(item.preferred.h, result.minimum.h, item.maximum.h, area.h, item.inset.h)};
        const double pressure = std::max(crossing, step);
        result.threshold = interpolate(result.preferred, result.minimum, pressure);

        // A slot rounds outwards. Its content is letterboxed at the exact
        // source aspect ratio at draw and hit-test time.
        const auto thumbnail = [&](const SSize& limit) {
            const double width = std::max(1., item.frame.w);
            const double height = std::max(1., item.frame.h);
            const double scale = std::min({0.9, options.miniatureSize / std::max(width, height),
                                           (limit.w - item.inset.w) / width, (limit.h - item.inset.h) / height});
            return SSize{std::ceil(width * scale) + item.inset.w, std::ceil(height * scale) + item.inset.h};
        };
        result.miniature = thumbnail(result.threshold);
        result.floor = thumbnail(result.minimum);
        if (item.projected && item.canProject) {
            // Hysteresis applies only to the return test, so the miniature
            // itself stays the same size when its first animation lands.
            const double distance = std::max(result.preferred.w - result.minimum.w, result.preferred.h - result.minimum.h);
            if (distance > 0)
                result.threshold = interpolate(result.preferred, result.minimum, std::max(0., pressure - options.restoreMargin / distance));
        }
        return result;
    }

    inline std::optional<SPlan> plan(const std::vector<SItem>& items, const SRect& area, const std::optional<SRect>& loose,
                                     double gap, const MosaicPack::PackHint* hint, SOptions options = {}) {
        if (items.empty())
            return SPlan{};
        if (!std::isfinite(area.w) || !std::isfinite(area.h) || area.w < 1 || area.h < 1)
            return std::nullopt;

        std::vector<size_t> byAge(items.size());
        std::iota(byAge.begin(), byAge.end(), 0);
        std::ranges::stable_sort(byAge, {}, [&](size_t i) { return items[i].lastUsed; });
        const auto newest = byAge.back();
        std::vector<SBounds> limits(items.size());
        std::vector<SRect> sizes(items.size());
        size_t eligible = 0;
        for (size_t rank = 0; rank < items.size(); ++rank) {
            const auto i = byAge[rank];
            auto& b = limits[i];
            b = bounds(items[i], area, options);
            b.rate = 1 + 2.0 * (items.size() - rank - 1) / std::max<size_t>(1, items.size() - 1);
            if (items[i].canProject && !items[i].fixed && i != newest)
                b.demoteAt = ++eligible;
            sizes[i] = {0, 0, b.preferred.w, b.preferred.h};
        }

        // Preserve the exact natural arrangement (and all existing drop
        // behaviour) whenever there is room. Candidate probes below use the
        // same fast fit test the packer's existing resize limiter uses.
        if (auto placed = MosaicPack::packEased(sizes, area, loose, gap, hint))
            return SPlan{std::move(*placed), std::vector<bool>(items.size(), false)};

        const auto fits = [&](size_t count, bool crowded, bool holdNewest, double pressure) {
            for (size_t i = 0; i < limits.size(); ++i) {
                const auto& b = limits[i];
                SSize size;
                if (b.demoteAt <= count)
                    size = crowded ? interpolate(b.miniature, b.floor, pressure) : b.miniature;
                else {
                    const double t = holdNewest && i == newest ? 0 : std::min(1., pressure * b.rate);
                    size = interpolate(b.preferred, crowded ? b.minimum : b.threshold, t);
                }
                sizes[i] = {0, 0, size.w, size.h};
            }
            return MosaicPack::fitLayout(sizes, area, gap, true) || (loose && MosaicPack::fitLayout(sizes, *loose, gap, true));
        };

        // Find the shortest prefix of the least recently used windows that
        // must become thumbnails. A focused or explicitly held item stays a
        // normal window even when its client surface has a texture.
        size_t count = 0;
        bool crowded = false;
        if (!fits(0, false, false, 1)) {
            count = eligible;
            crowded = !fits(count, false, false, 1);
            if (!crowded) {
                size_t rejected = 0;
                while (count > rejected + 1) {
                    const size_t middle = std::midpoint(count, rejected);
                    if (fits(middle, false, false, 1))
                        count = middle;
                    else
                        rejected = middle;
                }
            }
        }

        // Preserve the newest preference whenever it costs no extra thumbnail.
        // On crowded desktops use the client floors before falling back to tiles.
        if (!fits(count, crowded, true, 0)) {
            const bool holdNewest = fits(count, crowded, true, 1);
            if (!holdNewest && !fits(count, crowded, false, 1))
                return std::nullopt;
            double rejected = 0, accepted = 1;
            for (int step = 0; step < MosaicPack::LIMIT_STEPS; ++step) {
                const double mid = std::midpoint(rejected, accepted);
                if (fits(count, crowded, holdNewest, mid))
                    accepted = mid;
                else
                    rejected = mid;
            }
            fits(count, crowded, holdNewest, accepted);
        }
        auto placed = MosaicPack::packEased(sizes, area, loose, gap, hint);
        if (!placed)
            return std::nullopt;
        SPlan result{std::move(*placed), {}};
        for (const auto& b : limits)
            result.miniature.push_back(b.demoteAt <= count);
        return result;
    }
}
