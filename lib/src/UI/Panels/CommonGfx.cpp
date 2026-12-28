#include "CommonGfx.h"
#include "Panel.h"
#include "Texture.h"
#include "../Presentation/ViewportPresentation.h"
#include "../Presentation/SelectionOverlayPresentation.h"
#include "../Presentation/PencilPathPresentation.h"
#include "../../Inter/Interactor.h"
#include "../../Inter/PanelState.h"
#include "../../Definitions.h"

void CommonGfx::scaleIfNecessary(bool scale, BufferXY& xy) {
    if (scale) {
        panel->applyScaleX(xy.x);
        panel->applyScaleY(xy.y);
    }
}

void CommonGfx::scaleIfNecessary(bool scale, float& x1, float& y1) {
    if (scale) {
        x1 = panel->sx(x1);
        y1 = panel->sy(y1);
    }
}

void CommonGfx::scaleIfNecessary(bool scale, float& x1, float& y1, float& x2, float& y2) {
    if (scale) {
        x1 = panel->sx(x1);
        x2 = panel->sx(x2);
        y1 = panel->sy(y1);
        y2 = panel->sy(y2);
    }
}

void CommonGfx::drawBackground(const Rectangle<int>& bounds, bool fillBackground) {
    if (bounds.getWidth() == 0 || bounds.getHeight() == 0) {
        return;
    }

    ViewportPresentation::Spec spec;
    spec.bounds = panel->getViewportBounds();
    spec.zoom = panel->getZoomPanel()->rect;
    spec.grid = { panel->bgPaddingLeft, panel->bgPaddingRight, panel->bgPaddingTop,
                  panel->bgPaddingBttm, panel->backgroundTimeRelevant };
    spec.paintBounds = bounds;
    spec.minorBrightness = panel->minorBrightness;
    spec.majorBrightness = panel->majorBrightness;
    spec.fillBackground = fillBackground;

    if (Interactor* itr = panel->interactor; fillBackground && itr != nullptr) {
        spec.xLimits = itr->vertexLimits[itr->dims.x];
        spec.yLimits = itr->vertexLimits[itr->dims.y];
    }

    const auto background = ViewportPresentation::background(
            spec, { panel->vertMajorLines, panel->vertMinorLines, panel->horzMajorLines, panel->horzMinorLines });
    for (const auto& fill : background.fills) {
        setCurrentColour(fill.colour);
        fillRect(fill.x1, fill.y1, fill.x2, fill.y2, false);
    }

    disableSmoothing();
    setCurrentLineWidth(1.f);
    for (const auto& line : background.lines) {
        setCurrentColour(line.colour);
        drawLine(line.x1, line.y1, line.x2, line.y2, false);
    }

    // Preserve the original render state even when the major grid is empty.
    setCurrentColour(spec.majorBrightness, spec.majorBrightness, spec.majorBrightness);
    for (const auto& overlay : background.overlays) {
        setCurrentColour(overlay.colour);
        fillRect(overlay.x1, overlay.y1, overlay.x2, overlay.y2, false);
    }
}

void CommonGfx::drawFinalSelection() {
    if (panel->interactor == nullptr || panel->interactor->getSelected().empty()) {
        return;
    }
    const auto& corners = panel->interactor->selectionCorners;
    if (corners.empty()) {
        return;
    }
    const auto recipe = SelectionOverlayPresentation::finalSelection(corners.data(), corners.size(),
            panel->interactor->state.values[PanelState::HighlitCorner], panel->grabTex->rect);
    if (!recipe) {
        return;
    }
    const auto& box = recipe->box;
    setCurrentColour(box.fill.colour);
    fillRect(box.fill.x1, box.fill.y1, box.fill.x2, box.fill.y2, false);
    disableSmoothing();
    setCurrentColour(box.outline);
    setCurrentLineWidth(box.lineWidth);
    drawRect(box.fill.x1, box.fill.y1, box.fill.x2, box.fill.y2, false);
    if (recipe->highlightedEdge) {
        const auto& edge = *recipe->highlightedEdge;
        setCurrentLineWidth(recipe->highlightWidth);
        setCurrentColour(edge.colour);
        drawLine(edge.x1, edge.y1, edge.x2, edge.y2, false);
    }
    setCurrentLineWidth(PencilPathPresentation::inheritedLineWidth(recipe));
    enableSmoothing();
    setCurrentColour(recipe->grip.colour);
    drawTexture(panel->grabTex);
}
