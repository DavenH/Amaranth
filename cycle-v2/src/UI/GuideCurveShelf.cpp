#include <algorithm>
#include <array>
#include <cstdlib>

#include "UI/GuideCurveShelf.h"

#include <UI/HeadingFont.h>
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/SignalProbeCanvas.h"

namespace CycleV2 {

namespace {

Rectangle<float> previewBoundsFor(Rectangle<float> tile) {
    return tile.reduced(2.f);
}

}

Colour GuideCurveShelf::colourForGuide(const GuideCurveResource& guide) {
    static constexpr std::array<uint32, 6> colours {
            0xff79b8ff,
            0xffd2a8ff,
            0xff7ee787,
            0xffffc680,
            0xffff7b72,
            0xffa5d6ff
    };
    return Colour(colours[(size_t) std::abs(guide.colourIndex) % colours.size()]);
}

String GuideCurveShelf::guideAt(Point<float> position, const NodeGraph& graph,
        Rectangle<float> workspace, const GuideCurveShelfState& state) {
    const auto& guides = graph.getGuideCurves();
    const auto strip = WorkspaceDock::guideStrip(workspace, (int) guides.size());
    if (strip.visible.contains(position)) {
        for (int i = 0; i < (int) guides.size(); ++i) {
            if (strip.tile(i, state.offset).contains(position)) {
                return guides[(size_t) i].id;
            }
        }
    }
    return {};
}

GuideCurveShelf::Preview& GuideCurveShelf::previewFor(
        const GuideCurveResource& guide,
        const NodeGraph& graph) const {
    Preview& preview = previews[guide.id];
    if (preview.widget == nullptr) {
        preview.widget = std::make_unique<CurveEditorWidget>(true);
    }

    if (preview.model != guide.model
            || preview.enabled != guide.enabled
            || preview.noise != guide.noise
            || preview.dcOffset != guide.dcOffset
            || preview.phase != guide.phase
            || preview.heatmapAssetId != guide.heatmapAssetId) {
        preview.widget->syncFromGuideResource(
                guide,
                graph.guideHeatmapAsset(guide.heatmapAssetId));
        preview.model = guide.model;
        preview.enabled = guide.enabled;
        preview.noise = guide.noise;
        preview.dcOffset = guide.dcOffset;
        preview.phase = guide.phase;
        preview.heatmapAssetId = guide.heatmapAssetId;
        preview.needsOpenGLRender = true;
    }
    return preview;
}

void GuideCurveShelf::paint(
        Graphics& graphics,
        const NodeGraph& graph,
        Rectangle<float> workspace,
        const GuideCurveShelfState& state,
        const WorkspaceDockFocus& focus) const {
    const auto shelf = WorkspaceDock::layout(workspace).guides;
    const auto& guides = graph.getGuideCurves();
    const auto strip = WorkspaceDock::guideStrip(workspace, (int) guides.size());
    graphics.setColour(CanvasChromePalette::dockSurface);
    graphics.fillRect(shelf);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawVerticalLine(roundToInt(shelf.getX()), shelf.getY() + 8.f, shelf.getBottom() - 8.f);
    graphics.drawHorizontalLine(roundToInt(shelf.getBottom()) - 1, shelf.getX(), shelf.getRight());
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(13.f));
    graphics.drawText("Curves", shelf.withWidth(55.f).translated(4.f, 0.f), Justification::centred);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText(String((int) guides.size()), shelf.withWidth(24.f).translated(54.f, 0.f), Justification::centred);
    WorkspaceDock::paintIconButton(graphics, strip.add, WorkspaceDockIcon::Add,
            focus.target == WorkspaceDockFocusTarget::GuideAdd);

    Graphics::ScopedSaveState clip(graphics);
    graphics.reduceClipRegion(strip.visible.toNearestInt());
    const auto& linked = graph.guideIdsForTargetNode(state.hoveredNodeId);
    for (auto& entry : previews) {
        entry.second.visible = false;
    }
    for (int i = 0; i < (int) guides.size(); ++i) {
        const auto tile = strip.tile(i, state.offset);
        if (!tile.intersects(strip.visible)) {
            continue;
        }
        const auto& guide = guides[(size_t) i];
        const bool selected = guide.id == state.selectedGuideId;
        const bool hovered = guide.id == state.hoveredGuideId
                || std::find(linked.begin(), linked.end(), guide.id) != linked.end();
        const bool focused = focus.target == WorkspaceDockFocusTarget::GuideTile && focus.itemId == guide.id;
        const auto bounds = tile.reduced(0.5f);
        WorkspaceDock::paintTileChrome(graphics, bounds, selected, hovered, focused);
        Preview& preview = previewFor(guide, graph);
        preview.visible = true;
        const auto thumbnail = previewBoundsFor(tile);
        if (roundToInt(thumbnail.getWidth()) != preview.capturedWidth) {
            preview.needsOpenGLRender = true;
        }
        preview.widget->paintPreviewSnapshot(graphics, thumbnail);
        if (hovered || selected) {
            graphics.setColour(CanvasChromePalette::focus.withAlpha(0.18f));
            graphics.fillRoundedRectangle(bounds, 3.f);
        }
    }
}

bool GuideCurveShelf::needsOpenGLPreviewRender() const {
    for (const auto& entry : previews) {
        if (entry.second.visible && entry.second.needsOpenGLRender) {
            return true;
        }
    }
    return false;
}

int GuideCurveShelf::visiblePreviewCount(const NodeGraph& graph) const {
    int count = 0;
    for (const auto& guide : graph.getGuideCurves()) {
        const auto found = previews.find(guide.id);
        if (found != previews.end()
                && found->second.visible && found->second.widget != nullptr
                && found->second.widget->hasVisiblePreviewSnapshot()) {
            ++count;
        }
    }
    return count;
}

bool GuideCurveShelf::renderOpenGL(
        const NodeGraph& graph,
        Rectangle<float> workspace,
        Rectangle<float> captureWorkspace,
        const GuideCurveShelfState& state,
        float scaleFactor) {
    bool attempted {};
    const auto& guides = graph.getGuideCurves();
    const auto strip = WorkspaceDock::guideStrip(workspace, (int) guides.size());
    for (int index = 0; index < (int) guides.size(); ++index) {
        const auto tile = strip.tile(index, state.offset);
        if (!tile.intersects(strip.visible)) {
            continue;
        }
        Preview& preview = previewFor(guides[(size_t) index], graph);
        if (!preview.needsOpenGLRender) {
            continue;
        }
        const auto thumbnail = previewBoundsFor(tile);
        const Rectangle<float> captureBounds(
                captureWorkspace.getX() + 4.f,
                captureWorkspace.getY() + 4.f,
                thumbnail.getWidth(),
                thumbnail.getHeight());
        const bool captured = preview.widget->renderGuidePreviewSnapshotOpenGL(
                captureBounds,
                scaleFactor);
        if (captured) {
            preview.capturedWidth = roundToInt(thumbnail.getWidth());
            preview.needsOpenGLRender = false;
        }
        attempted = true;
    }
    return attempted;
}

void GuideCurveShelf::resetDocumentPreviews() {
    for (auto& entry : previews) {
        Preview& preview = entry.second;
        preview.widget->resetDocumentPresentation();
        preview.model.reset();
        preview.needsOpenGLRender = true;
    }
}

}
