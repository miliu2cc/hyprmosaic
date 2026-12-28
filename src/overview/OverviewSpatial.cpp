#include "OverviewParts.hpp"
#include "Rows.hpp"

using namespace OverviewDetail;

void COverview::updateSpatialScene(const PHLMONITOR& monitor) {
    const bool SPATIAL = Hyprdrive::Config::getSpatialOverview();
    layout = SPATIAL ? Hyprdrive::Config::ELayout::HORIZONTAL : Hyprdrive::Config::getLayout();
    if (!SPATIAL || !monitor)
        return;

    const auto& ORIGIN = monitor->m_position;
    const auto& SIZE = monitor->m_size;
    double top = overviewTopChromeBottomL(monitor) - ORIGIN.y;
    double bottom = 0;
    if (const auto WS = monitor->m_activeWorkspace; WS && WS->space()) {
        if (const auto AREA = WS->space()->workArea(); AREA.w > 1 && AREA.h > 1) {
            top = std::max(top, AREA.y - ORIGIN.y);
            bottom = std::max(0., ORIGIN.y + SIZE.y - AREA.y - AREA.h);
        }
    }
    if (Hyprdrive::Dock::onMonitor(monitor)) {
        const auto PILL = Hyprdrive::Dock::layout(monitor).pill;
        if (!PILL.empty())
            bottom = std::max(bottom, SIZE.y - PILL.y / monitor->m_scale);
    }

    const auto NOW = Time::steadyNow();
    const double DT = std::clamp(Hyprdrive::Motion::secondsBetween<double>(NOW, spatialScrolledAt), 0., .05);
    spatialScrolledAt = NOW;
    double scroll = spatialScroll;
    if (spatialZoom->goal() > 0.F && isOverviewPointerOnMonitor(monitor)) {
        const double X = getOverviewMousePosLocal(monitor).x / monitor->m_scale;
        const double EDGE = std::min(64., SIZE.x * .06);
        const double SPEED = std::clamp((X - SIZE.x + EDGE) / EDGE, 0., 1.) - std::clamp((EDGE - X) / EDGE, 0., 1.);
        scroll += SPEED * SIZE.x * DT;
    } else if (spatialZoom->value() <= 0.001F && spatialZoom->goal() <= 0.F)
        scroll = 0;

    auto& scene = searchLayoutHere().scene;
    scene = Hyprdrive::Spatial::arrange({.size = SIZE,
                                         .top = top,
                                         .bottom = bottom,
                                         .strip = overviewStripBandCeilingL(monitor),
                                         .field = overviewSearchRowRestL(monitor),
                                         .preferredScale = overviewOpenScale(),
                                         .open = overviewGridProgress(scale->value()),
                                         .zoom = spatialZoom->value(),
                                         .gap = sc<double>(Hyprdrive::Config::getWorkspaceGap()),
                                         .count = images.size(),
                                         .active = activeWorkspaceIndex(),
                                         .scroll = scroll});
    if (scene.scroll != spatialScroll)
        gridSetReflowActive(monitor);
    spatialScroll = scene.scroll;
}

void COverview::setSpatialDragging(bool active) {
    if (active && !Hyprdrive::Config::getSpatialOverview())
        return;
    for (const auto& ov : scrollOverviews()) {
        auto* view = dynamic_cast<COverview*>(ov.get());
        if (!view || !view->spatialZoom || view->spatialZoom->goal() == (active ? 1.F : 0.F))
            continue;
        *view->spatialZoom = active ? 1.F : 0.F;
        view->spatialScrolledAt = Time::steadyNow();
        view->damage();
    }
}

bool COverview::cancelSpatialDrag() {
    if (!drag.activeWindow || !Hyprdrive::Config::getSpatialOverview())
        return false;
    clearDragPending();
    submapMouseClickPending = false;
    submapMouseClickButton = 0;
    swallowDragRelease = true;
    TileChrome::setPressed(PHLWINDOW{}, false);
    damage();
    return true;
}

CBox COverview::spatialCard(size_t index) const {
    const auto MONITOR = pMonitor.lock();
    if (!MONITOR || index >= images.size())
        return {};
    const float OFFSET = workspaceOverviewOffset(index, activeWorkspaceIndex(), getWorkspaceRenderedPitch(MONITOR, scale->value(), layout));
    const auto BOX = getOverviewWorkspaceBox(MONITOR, scale->value(), viewOffset->value(), OFFSET, layout);
    return depthScaled(BOX, BOX.middle(), cardDepth(index));
}

CBox COverview::spatialGap(size_t before) const {
    const auto MONITOR = pMonitor.lock();
    if (!MONITOR || !before || before >= images.size() || !images[before] || !images[before - 1] || spatialZoom->goal() <= 0.F || spatialScene(MONITOR).zoom < .8)
        return {};
    const auto RIGHT = images[before]->pWorkspace;
    if (!Hyprdrive::DesktopOrder::ordinary(images[before - 1]->pWorkspace) || !Hyprdrive::DesktopOrder::ordinary(RIGHT) ||
        !Hyprdrive::Rows::of(MONITOR).contains(Hyprdrive::Compat::id(RIGHT)))
        return {};
    return Hyprdrive::Spatial::between(spatialCard(before - 1), spatialCard(before));
}

size_t COverview::spatialInsertAt(const Vector2D& point) const {
    for (size_t i = 1; i < images.size(); ++i) {
        const auto GAP = spatialGap(i);
        if (!GAP.empty() && GAP.containsPoint(point))
            return i;
    }
    return SIZE_MAX;
}

void COverview::drawSpatialNumber(const PHLMONITOR& monitor, const PHLWORKSPACE& workspace, const CBox& card, float alpha) const {
    if (!workspace || alpha < .01F || card.h < 16 * monitor->m_scale || card.w < 16 * monitor->m_scale || !overviewBoxIntersectsMonitor(card, monitor))
        return;

    const double SCALE = monitor->m_scale;
    const int FONT = sc<int>(std::round(std::clamp(card.h * .23, 10. * SCALE, 15. * SCALE)));
    const auto ID = Hyprdrive::Compat::id(workspace);
    const auto LABEL = ID > 0 ? std::to_string(ID) : workspace->displayName();
    const auto TEX = OverviewRender::text(LABEL, CHyprColor{1.F, 1.F, 1.F, 1.F}, FONT, false, "", sc<int>(card.w - 12 * SCALE), 600);
    if (!TEX || !TEX->ok())
        return;
    const Vector2D PAD{4. * SCALE, 1.5 * SCALE};
    const auto SIZE = TEX->m_size + PAD * 2.;
    if (SIZE.x + 4 * SCALE > card.w || SIZE.y + 4 * SCALE > card.h)
        return;
    const auto POS = card.pos() + Vector2D{5. * SCALE, 5. * SCALE};
    auto& pass = g_pHyprRenderer->context().m_pass;
    CRectPassElement::SRectData bg;
    bg.box = CBox{POS, SIZE}.round();
    bg.color = CHyprColor{.03F, .03F, .04F, .80F * alpha};
    bg.round = sc<int>(std::round(4. * SCALE));
    pass.add(makeUnique<CRectPassElement>(bg));
    CTexPassElement::SRenderData number;
    number.tex = TEX;
    number.box = CBox{POS + PAD, TEX->m_size}.round();
    number.a = alpha;
    pass.add(makeUnique<CTexPassElement>(number));
}

void COverview::drawSpatialTargets(const PHLMONITOR& monitor) {
    if (!Hyprdrive::Config::getSpatialOverview() || spatialZoom->goal() <= 0.F || spatialZoom->value() <= 0.01F)
        return;
    const float FADE = sc<float>(spatialScene(monitor).zoom);
    const auto ACCENT = Hyprdrive::Config::highlightColor();
    const auto POINTER = getOverviewMousePosLocal(monitor);
    const bool HERE = isOverviewPointerOnMonitor(monitor);
    const auto ROUND = getOverviewCardRounding(monitor, scale->value());
    auto& pass = g_pHyprRenderer->context().m_pass;
    const auto plus = [&](const CBox& box, double radius, bool hovered) {
        const auto CENTRE = box.middle();
        const double STROKE = std::max(2., radius * .18);
        CRectPassElement::SRectData bar;
        bar.color = hovered ? ACCENT.modifyA(FADE) : CHyprColor{1.F, 1.F, 1.F, .7F * FADE};
        bar.box = CBox{CENTRE.x - radius, CENTRE.y - STROKE / 2, 2 * radius, STROKE}.round();
        pass.add(makeUnique<CRectPassElement>(bar));
        bar.box = CBox{CENTRE.x - STROKE / 2, CENTRE.y - radius, STROKE, 2 * radius}.round();
        pass.add(makeUnique<CRectPassElement>(bar));
    };
    for (size_t i = 0; i < images.size(); ++i) {
        if (!images[i] || !images[i]->pWorkspace)
            continue;
        const auto CARD = spatialCard(i);
        const bool HOT = HERE && CARD.containsPoint(POINTER);
        drawSpatialNumber(monitor, images[i]->pWorkspace, CARD, FADE);
        if (HOT) {
            CBorderPassElement::SBorderData border;
            border.box = CARD;
            border.grad1.reset(ACCENT.modifyA(1.F));
            border.a = FADE;
            border.borderSize = std::max(2, sc<int>(std::round(3 * monitor->m_scale)));
            border.round = ROUND.rounding;
            border.roundingPower = ROUND.power;
            pass.add(makeUnique<CBorderPassElement>(border));
        }
        if (i + 1 == images.size() && images[i]->pWorkspace->getWindowCount() == 0 && overviewBoxIntersectsMonitor(CARD, monitor))
            plus(CARD, std::min(18. * monitor->m_scale, CARD.h / 6.), HOT);
        const auto GAP = spatialGap(i);
        if (GAP.empty() || !overviewBoxIntersectsMonitor(GAP, monitor))
            continue;
        const bool INSERT = HERE && GAP.containsPoint(POINTER);
        if (INSERT) {
            CRectPassElement::SRectData tint;
            tint.box = GAP;
            tint.color = ACCENT.modifyA(.24F * FADE);
            pass.add(makeUnique<CRectPassElement>(tint));
        }
        plus(GAP, std::min(9. * monitor->m_scale, GAP.w * .36), INSERT);
    }
}

void COverview::drawSpatialBackdropWindows(const PHLMONITOR& monitor, const Time::steady_tp& now) {
    // Search draws its own live previews, but the original desktop stays in
    // place behind the sheet. Keep its windows out of the query hit list.
    const float SCALE = scale->value();
    const float PITCH = getWorkspaceRenderedPitch(monitor, SCALE, layout);
    const auto ACTIVE = activeWorkspaceIndex();
    for (size_t i = 0; i < images.size(); ++i) {
        const auto& image = images[i];
        if (!image || !image->pWorkspace)
            continue;
        const auto CARD = spatialCard(i);
        if (!overviewBoxIntersectsMonitor(CARD, monitor))
            continue;
        const auto OFFSET = workspaceOverviewOffset(i, ACTIVE, PITCH);
        const auto COVER = getOverviewWindowToShow(Fullscreen::controller()->getFullscreenWindow(image->pWorkspace));
        for (bool floating : {false, true}) {
            for (const auto& ref : image->windows) {
                const auto WINDOW = getOverviewWindowToShow(ref.lock());
                if (!overviewStripMiniShown(m_search, WINDOW, image->pWorkspace) || WINDOW->isFloating() != floating || (!floating && COVER && COVER != WINDOW))
                    continue;
                const auto BOX = getOverviewGlobalBox(overviewWindowGeometry(WINDOW), monitor, SCALE, viewOffset->value(), OFFSET, layout);
                if (overviewBoxIntersectsMonitor(BOX, monitor))
                    renderWindowLive(monitor, WINDOW, BOX, SCALE, now, &CARD);
            }
        }
    }
    renderPinnedFloatingWindows(monitor, SCALE, now);
    CRectPassElement::SRectData scrim;
    scrim.box = CBox{{}, monitor->m_transformedSize};
    scrim.color = CHyprColor{0.F, 0.F, 0.F, .40F * overviewGridProgress(SCALE)};
    g_pHyprRenderer->context().m_pass.add(makeUnique<CRectPassElement>(scrim));
    OverviewRender::flushPass(monitor);
}

bool COverview::dismissSpatialSearch(const Vector2D& point) {
    if (!Hyprdrive::Config::getSpatialOverview() || !overviewSearchPaneUp(m_search))
        return false;
    const auto& LAYOUT = searchLayoutHere();
    if (LAYOUT.pill.containsPoint(point) || (!LAYOUT.containerBox.empty() && LAYOUT.containerBox.containsPoint(point)))
        return false;
    resetSearchSession();
    overviewQueryEdited(m_search);
    return true;
}
