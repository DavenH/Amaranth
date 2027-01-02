#include "UI/Editors/MorphControlLayout.h"

#include "Nodes/Trimesh/Rendering/TrimeshSidePanelRenderer.h"

namespace CycleV2 {

using namespace juce;

namespace {

constexpr float compactThreshold = 930.f;
constexpr float columnGap = 10.f;
constexpr float compactInspector = 352.f;
constexpr float fullInspector = 364.f;
constexpr float compactMorph = 224.f;
constexpr float fullMorph = 234.f;
constexpr float rowInset = 6.f;

}

float MorphControlLayout::width(float contentWidth, int count) {
    const bool compact = contentWidth < compactThreshold;
    const float properties = compact ? compactInspector : fullInspector;
    return count == 0 ? properties : properties + columnGap + (compact ? compactMorph : fullMorph);
}

MorphControlLayout::MorphControlLayout(Rectangle<float> bounds, int count, MorphDimensions::Plane plane) :
        dimensions (count, plane) {
    const bool compact = bounds.getWidth() < width(compactThreshold, count);
    inspector = bounds.removeFromRight(compact ? compactInspector : fullInspector);
    if (count == 0) {
        morph = inspector.removeFromTop(inspectorHeader);
        return;
    }
    bounds.removeFromRight(columnGap);
    morph = bounds.removeFromRight(compact ? compactMorph : fullMorph);
    stride = jlimit(28.f, 39.f, (morph.getHeight() - 158.f) / 4.8f);
}

Rectangle<float> MorphControlLayout::keyboardFocus(int axis) const {
    return row(axis).reduced(1.f);
}

Rectangle<float> MorphControlLayout::dimensionsButton() const {
    if (dimensions.axisCount() == 0) {
        return morph.withTrimmedLeft(70.f).withHeight(26.f);
    }
    return morph.reduced(10.f, 0.f).withTrimmedTop(inspectorHeader).withHeight(26.f);
}

Rectangle<float> MorphControlLayout::shortcutAnchor() const {
    return morph.withHeight(dimensions.axisCount() == 0 ? dimensionsButton().getHeight() : inspectorHeader)
            .withTrimmedRight(30.f);
}

Rectangle<float> MorphControlLayout::diagram() const {
    if (dimensions.axisCount() == 0) {
        return {};
    }
    const int firstAxis = dimensions.active(Vertex::Time) ? 0 : 1;
    return morph.withTop(dimensionsButton().getBottom()).withBottom(row(firstAxis).getY() - 10.f);
}

Rectangle<float> MorphControlLayout::row(int axis) const {
    if (!isPositiveAndBelow(axis, 3) || !dimensions.active(MorphDimensions::axes[(size_t) axis])) {
        return {};
    }
    const auto rows = morph.reduced(rowInset);
    return rows.withTop(rows.getBottom() - stride * (3 - axis)).withHeight(stride);
}

Rectangle<float> MorphControlLayout::rail(int axis) const {
    const auto bounds = row(axis);
    if (bounds.isEmpty()) {
        return {};
    }
    return bounds.withSizeKeepingCentre(bounds.getWidth() - 72.f, 7.f);
}

Rectangle<float> MorphControlLayout::axisButton(int axis) const {
    if (row(axis).isEmpty()) {
        return {};
    }
    return row(axis).removeFromLeft(30.f).withSizeKeepingCentre(24.f, 22.f);
}

Rectangle<float> MorphControlLayout::link(int axis) const {
    if (row(axis).isEmpty()) {
        return {};
    }
    return row(axis).removeFromRight(32.f).withSizeKeepingCentre(32.f, jmin(stride, 32.f));
}

Rectangle<float> MorphControlLayout::vertexStep(int direction) const {
    return inspector.withHeight(inspectorHeader).withTrimmedLeft(direction < 0 ? 102.f : 130.f)
            .withWidth(28.f);
}

Rectangle<float> MorphControlLayout::vertexRow(int slot) const {
    auto rows = inspector.reduced(12.f, 0.f).withTrimmedTop(inspectorHeader + 3.f);
    const float step = (rows.getHeight() - 12.f) / propertyCount;
    return rows.withY(rows.getY() + slot * step + (slot >= 3 ? 8.f : 0.f))
            .withHeight(jmin(step, 30.f)).translated(0.f, jmax(0.f, (step - 30.f) * 0.5f));
}

Rectangle<float> MorphControlLayout::vertexRail(Rectangle<float> row) {
    const auto guide = TrimeshSidePanelRenderer::vertexParameterGuideBounds(row);
    const auto rail = row.withTrimmedLeft(52.f).withRight(guide.getX() - 60.f);
    return rail.withSizeKeepingCentre(rail.getWidth(), 8.f);
}

}
