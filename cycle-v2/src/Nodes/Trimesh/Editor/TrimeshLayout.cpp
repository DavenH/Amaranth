#include "Nodes/Trimesh/Editor/TrimeshLayout.h"

#include "Nodes/Trimesh/Rendering/TrimeshSidePanelRenderer.h"
#include "UI/Editors/MorphSpaceLayout.h"

namespace CycleV2 {

using namespace juce;
using Kind = TrimeshExpandedHitRegionKind;

Rectangle<float> TrimeshLayout::contentBounds(Rectangle<float> panel) {
    return panel.withTrimmedTop(headerHeight).reduced(10.f);
}

Rectangle<float> TrimeshLayout::outputBounds(Rectangle<float> content) {
    const float width = content.getWidth() < 930.f ? 94.f : 126.f;
    return { content.getRight() - 76.f - width, content.getY() - 52.f, width, 38.f };
}

TrimeshLayout::TrimeshLayout(Rectangle<float> content, int dimensions) :
        output (outputBounds(content))
    ,   count  (dimensions) {
    const bool compact = content.getWidth() < 930.f;
    auto top = content;
    if (count > 0) {
        const float height = jmin(content.getHeight() - 106.f,
                jmax(jmin(340.f, content.getHeight() * 0.62f), content.getHeight() * 0.517f));
        top = content.removeFromTop(std::round(height));
        curve = content.withTrimmedTop(12.f);
    }
    inspector = top.removeFromRight(compact ? 352.f : 364.f);
    top.removeFromRight(10.f);
    if (count == 0) {
        morph = inspector.removeFromTop(inspectorHeader);
        curve = top;
        return;
    }
    morph = top.removeFromRight(compact ? 212.f : 234.f);
    top.removeFromRight(8.f);
    ruler = top.removeFromTop(20.f);
    surface = top;
    stride = jlimit(28.f, 39.f, (morph.getHeight() - 158.f) / 4.8f);
}

Rectangle<float> TrimeshLayout::dimensionsButton() const {
    if (count == 0) {
        return morph.withTrimmedLeft(70.f).withHeight(26.f);
    }
    return morph.reduced(6.f, 0.f).withTrimmedTop(29.f).withHeight(26.f);
}

Rectangle<float> TrimeshLayout::shortcutAnchor() const {
    return morph.withHeight(26.f).withTrimmedRight(30.f);
}

Rectangle<float> TrimeshLayout::diagram() const {
    if (count == 0) {
        return {};
    }
    return morph.withTrimmedTop(38.f).withTrimmedBottom(stride * 3.f + 10.f);
}

Rectangle<float> TrimeshLayout::row(int axis) const {
    if (!isPositiveAndBelow(axis, count)) {
        return {};
    }
    return morph.withTop(morph.getBottom() - stride * (3 - axis)).withHeight(stride);
}

Rectangle<float> TrimeshLayout::rail(int axis) const {
    if (!isPositiveAndBelow(axis, count)) {
        return {};
    }
    return row(axis).reduced(36.f, 0.f).withSizeKeepingCentre(morph.getWidth() - 72.f, 7.f);
}

Rectangle<float> TrimeshLayout::axisButton(int axis) const {
    return row(axis).removeFromLeft(30.f).withSizeKeepingCentre(24.f, 22.f);
}

Rectangle<float> TrimeshLayout::link(int axis) const {
    return row(axis).removeFromRight(32.f).withSizeKeepingCentre(32.f, jmin(stride, 32.f));
}

Rectangle<float> TrimeshLayout::vertexStep(int direction) const {
    return inspector.withHeight(inspectorHeader).withTrimmedLeft(direction < 0 ? 102.f : 130.f)
            .withWidth(28.f);
}

Rectangle<float> TrimeshLayout::vertexRow(int slot) const {
    auto rows = inspector.reduced(12.f, 0.f).withTrimmedTop(inspectorHeader + 3.f);
    const float step = (rows.getHeight() - 12.f) / propertyCount;
    return rows.withY(rows.getY() + slot * step + (slot >= 3 ? 8.f : 0.f))
            .withHeight(jmin(step, 30.f)).translated(0.f, jmax(0.f, (step - 30.f) * 0.5f));
}

Rectangle<float> TrimeshLayout::vertexRail(Rectangle<float> row) {
    const auto guide = TrimeshSidePanelRenderer::vertexParameterGuideBounds(row);
    const auto rail = row.withTrimmedLeft(52.f).withRight(guide.getX() - 60.f);
    return rail.withSizeKeepingCentre(rail.getWidth(), 8.f);
}

String TrimeshLayout::vertexParameterId(int slot) {
    static const String ids[] { "vertex.time", "vertex.red", "vertex.blue",
            "vertex.phase", "vertex.amp", "vertex.curve", "guide.time" };
    return ids[slot];
}

std::vector<TrimeshExpandedHitRegion> TrimeshLayout::targets(const String& outputParameter) const {
    std::vector<TrimeshExpandedHitRegion> regions;
    if (outputParameter.isNotEmpty()) {
        regions.push_back({ Kind::OutputScale, output, outputParameter, {} });
    }
    if (count > 0) {
        const MorphSpaceLayout space(diagram(), MorphDimensions::trimesh(count));
        regions.push_back({ Kind::MorphSpace, count == 3 ? diagram().withTrimmedTop(20.f) : space.inputBounds(), {}, {} });
        regions.push_back({ Kind::Playhead, ruler, "primary", {} });
    }
    const String axes[] { "yellow", "red", "blue" };
    for (int i = 0; i < count; ++i) {
        regions.push_back({ Kind::MorphControl, rail(i).expanded(4.f, 10.f), axes[i], {} });
        if (count > 1) {
            regions.push_back({ Kind::PrimaryAxis, axisButton(i).expanded(3.f), {}, axes[i] });
        }
        regions.push_back({ Kind::LinkToggle, link(i), {}, axes[i] });
    }
    regions.push_back({ Kind::VertexStep, vertexStep(-1), "previous", {} });
    regions.push_back({ Kind::VertexStep, vertexStep(1), "next", {} });
    for (int i = 0; i < propertyCount; ++i) {
        const String id = vertexParameterId(i);
        const auto bounds = vertexRow(i);
        if (id != "guide.time") {
            regions.push_back({ Kind::VertexParameter, vertexRail(bounds).expanded(5.f, 8.f), id, {} });
        }
        if (TrimeshSidePanelRenderer::showsGuideControlsForParameter(id)) {
            regions.push_back({ Kind::VertexGuideGain,
                    TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(bounds).expanded(3.f, 2.f),
                    "guideGain." + id.fromLastOccurrenceOf(".", false, false), {} });
            regions.push_back({ Kind::VertexGuideAttachment,
                    TrimeshSidePanelRenderer::vertexParameterGuideBounds(bounds).expanded(3.f, 0.f), id, {} });
        }
    }
    return regions;
}

}
