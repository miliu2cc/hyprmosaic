#pragma once

#include "OverviewGeometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Hyprdrive::Spatial {
    using Geometry::CBox;
    using Geometry::Vector2D;

    // The fixed controls, the normal workspace and the drag row all use
    // output-local logical pixels. Only the final projection multiplies by
    // the monitor scale. The search results never participate in this solve.
    struct SInput {
        Vector2D size;
        double top = 0, bottom = 0;
        double strip = 0, field = 0;
        double preferredScale = 1, open = 1, zoom = 0;
        double gap = 0;
        size_t count = 0, active = 0;
        double scroll = 0;
    };

    struct SScene {
        double stripTop = 0, stripBand = 0, fieldTop = 0;
        double contentTop = 0, contentBottom = 0;
        double zoom = 0, scale = 1, pitch = 0;
        double scroll = 0, minScroll = 0, maxScroll = 0;
        Vector2D shift;

        // A workspace switch animates in logical offsets, while the pitch
        // passed by the caller is already in render px. Convert both using
        // the same ratio so that a slide begins on the old workspace.
        CBox project(CBox local, float monitorScale, const Vector2D& size, const Vector2D& pan, double offset, double baseScale, double gap) const {
            const double factor = pitch / std::max(1., size.x * baseScale + gap);
            const auto centre = size * .5;
            const auto origin = centre + shift + Vector2D{(offset / monitorScale - pan.x * baseScale) * factor, -pan.y * scale};
            return {(origin + (local.pos() - centre) * scale) * monitorScale, local.size() * (monitorScale * scale)};
        }
    };

    inline SScene arrange(const SInput& in) {
        SScene scene;
        const double width = in.size.x, height = in.size.y;
        if (width < 1 || height < 1)
            return scene;

        const double margin = std::clamp(height * .014, 6., 24.);
        const double progress = std::clamp(in.open, 0., 1.);
        const double zoom = std::clamp(in.zoom, 0., 1.) * progress;
        scene.zoom = zoom;
        scene.stripTop = std::max(0., in.top);
        scene.stripBand = std::clamp(in.strip, 0., std::min(100., height * .085));
        scene.fieldTop = scene.stripTop + scene.stripBand;
        scene.contentTop = scene.fieldTop + in.field + margin;
        scene.contentBottom = std::max(scene.contentTop + 1., height - in.bottom - margin);
        const double spread = std::clamp((scene.contentBottom - scene.contentTop) / height, .01, in.preferredScale);
        const double browseScale = std::lerp(1., spread, progress);

        const double count = std::max(1., static_cast<double>(in.count));
        const double active = std::min(count - 1., static_cast<double>(in.active));
        const double gap = std::clamp(in.gap, 16., 32.);
        const double available = std::max(1., width - margin * 2.);
        const double ideal = (available - (count - 1.) * gap) / (count * width);
        const double fitScale = std::min(spread, std::clamp(ideal, .19, .53));
        const double fitPitch = width * fitScale + gap;
        const double extent = count * fitPitch - gap;
        const double overflow = std::max(0., extent - available);
        const double initial = std::clamp(active * fitPitch + (width * fitScale - available) * .5, 0., overflow);
        scene.minScroll = -initial;
        scene.maxScroll = overflow - initial;
        scene.scroll = std::clamp(in.scroll, scene.minScroll, scene.maxScroll);
        scene.scale = std::lerp(browseScale, fitScale, zoom);
        // At rest only the current card is visible. Its neighbours enter
        // continuously from the edges as the drag opens up the row.
        scene.pitch = std::lerp(width * (1. + browseScale) * .5 + in.gap, width * fitScale + gap, zoom);
        const double rowX = margin + std::max(0., (available - extent) * .5) + active * fitPitch + width * fitScale * .5 - initial - scene.scroll;
        scene.shift.x = (rowX - width * .5) * zoom;
        scene.shift.y = (scene.contentTop + scene.contentBottom - height) * .5 * progress;
        return scene;
    }

    inline CBox between(const CBox& left, const CBox& right) {
        const double x = left.x + left.w, y = std::max(left.y, right.y);
        const double h = std::min(left.y + left.h, right.y + right.h) - y;
        if (left.empty() || right.empty() || right.x <= x || h <= 0)
            return {};
        return {x, y, right.x - x, h};
    }

    struct SPanel {
        CBox bounds;
        CBox windows;
    };

    // Application/provider rows and matching windows share one sheet. Both
    // its origin and its available height are independent of the result count.
    inline SPanel searchPanel(const SScene& scene, double outputWidth, double width, double rows, double previews, double pad) {
        const double top = scene.contentTop;
        width = std::clamp(width, 0., outputWidth);
        const double available = std::max(0., scene.contentBottom - top);
        rows = std::clamp(rows, 0., available);
        previews = std::clamp(previews, 0., available - rows);
        SPanel panel;
        if (width <= 1. || rows + previews <= 1.)
            return panel;
        panel.bounds = {(outputWidth - width) * .5, top, width, rows + previews};
        // TileChrome centres an app icon (up to 72 logical px) on the
        // lower edge of the preview. Include its lower half in the sheet.
        const double footer = std::max(pad, 48.);
        if (previews > pad + footer + 1 && width > pad * 2 + 1)
            panel.windows = {panel.bounds.x + pad, top + rows + pad, width - pad * 2, previews - pad - footer};
        return panel;
    }
}
