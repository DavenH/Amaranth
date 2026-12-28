#include <utility>

#include "ViewportPresentation.h"
#include "Array/ScopedAlloc.h"
#include "Util/Arithmetic.h"

namespace ViewportPresentation {

namespace {

void appendFills(Background& result, const Spec& spec) {
    if (!spec.fillBackground) {
        return;
    }

    const auto width = float(spec.paintBounds.getWidth());
    const auto height = float(spec.paintBounds.getHeight());
    const Color extended(0.12f);
    result.fills.push_back({ 0, 0, width, height, Color(0.07f) });

    if (spec.xLimits.getLength() > 1.f) {
        const float left = ViewportGeometry::scaleX(spec.xLimits.getStart(), spec.bounds, spec.zoom);
        const float zero = ViewportGeometry::scaleX(0, spec.bounds, spec.zoom);
        const float one = ViewportGeometry::scaleX(1, spec.bounds, spec.zoom);
        // Retain the original Y-limit endpoint of the right X-domain fill.
        const float right = ViewportGeometry::scaleX(spec.yLimits.getEnd(), spec.bounds, spec.zoom);
        result.fills.push_back({ left, 0, zero, height, extended });
        result.fills.push_back({ one, 0, right, height, extended });
    }

    if (spec.yLimits.getLength() > 1.f) {
        const float start = ViewportGeometry::scaleY(spec.yLimits.getStart(), spec.bounds, spec.zoom);
        const float zero = ViewportGeometry::scaleY(0, spec.bounds, spec.zoom);
        const float one = ViewportGeometry::scaleY(1, spec.bounds, spec.zoom);
        const float end = ViewportGeometry::scaleY(spec.yLimits.getEnd(), spec.bounds, spec.zoom);
        result.fills.push_back({ 0, start, width, zero, extended });
        result.fills.push_back({ 0, one, width, end, extended });
    }
}

Buffer<float> visibleMinorLines(const Spec& spec, Buffer<float> lines) {
    if (lines.empty()) {
        return {};
    }

    const float left = juce::jmax(lines.front(), ViewportGeometry::invertX(0, spec.bounds, spec.zoom));
    const float right = juce::jmin(lines.back(), ViewportGeometry::invertX(spec.bounds.width, spec.bounds, spec.zoom));
    const int leftIndex = juce::jmax(0, Arithmetic::binarySearch(left, lines));
    const int rightIndex = juce::jmin(lines.size() - 1, Arithmetic::binarySearch(right, lines));

    // Both searches are lower bounds; the original draw count excludes the right index.
    return lines.offset(leftIndex).withSize(rightIndex - leftIndex);
}

void appendVerticalLines(
        Background& result,
        const Spec& spec,
        const Buffer<float>& source,
        const Color& colour,
        ScopedAlloc<float>& scratch) {
    if (source.empty()) {
        return;
    }

    scratch.ensureSize(source.size());
    Buffer<float> scaled = scratch.withSize(source.size());
    source.copyTo(scaled);
    ViewportGeometry::scaleX(scaled, spec.bounds, spec.zoom);
    const float top = ViewportGeometry::scaleY(spec.grid.paddingTop, spec.bounds, spec.zoom);
    const float bottom = ViewportGeometry::scaleY(1 - spec.grid.paddingBottom, spec.bounds, spec.zoom);

    for (float x : scaled) {
        result.lines.push_back({ x, top, x, bottom, colour });
    }
}

void appendHorizontalLines(Background& result, const Spec& spec, Buffer<float> source, const Color& colour) {
    if (source.empty()) {
        return;
    }

    const float left = ViewportGeometry::scaleX(spec.grid.paddingLeft, spec.bounds, spec.zoom);
    const float right = ViewportGeometry::scaleX(1 - spec.grid.paddingRight, spec.bounds, spec.zoom);

    // The original scalar transform divides before multiplying; the Buffer overload does not.
    for (float value : source) {
        const float y = ViewportGeometry::scaleY(value, spec.bounds, spec.zoom);
        result.lines.push_back({ left, y, right, y, colour });
    }
}

}

Background background(const Spec& spec, ViewportGeometry::GridBuffers buffers) {
    Background result;
    if (spec.paintBounds.getWidth() == 0 || spec.paintBounds.getHeight() == 0) {
        return result;
    }

    appendFills(result, spec);
    const Buffer<float> minor = visibleMinorLines(spec, buffers.verticalMinor);
    result.lines.reserve(juce::jmax(0, minor.size()) + buffers.horizontalMinor.size()
                         + buffers.verticalMajor.size() + buffers.horizontalMajor.size());
    ScopedAlloc<float> scratch;
    const Color minorColour(spec.minorBrightness);
    const Color majorColour(spec.majorBrightness);
    appendVerticalLines(result, spec, minor, minorColour, scratch);
    appendHorizontalLines(result, spec, buffers.horizontalMinor, minorColour);
    appendVerticalLines(result, spec, buffers.verticalMajor, majorColour, scratch);
    appendHorizontalLines(result, spec, buffers.horizontalMajor, majorColour);
    return result;
}

Outline outline(const ViewportGeometry::Bounds& bounds) {
    const float right = float(bounds.width);
    const float low = float(bounds.height);
    const float y1 = ViewportGeometry::scaleYNoZoom(0.f, bounds);
    const float y2 = ViewportGeometry::scaleYNoZoom(1.f, bounds);
    const float x1 = ViewportGeometry::scaleXNoZoom(0.f, bounds);
    const float x2 = ViewportGeometry::scaleXNoZoom(1.f, bounds);
    Outline result;
    if (bounds.verticalPadding != 0) {
        result.masks.push_back({ 0, 0, right, y2, result.maskColour });
        result.masks.push_back({ 0, y1, right, low, result.maskColour });
    }
    if (bounds.paddingLeft != 0) {
        result.masks.push_back({ 0, y1, x1, y2, result.maskColour });
    }
    if (bounds.paddingRight != 0) {
        result.masks.push_back({ x2, y1, right, y2, result.maskColour });
    }
    if (bounds.paddingLeft + bounds.paddingRight + bounds.verticalPadding > 0) {
        result.border = Fill { x1, y1, x2, y2, Color(0.2f) };
    }
    return result;
}

Background projectOutline(const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    auto recipe = outline(bounds);
    Background result;
    result.fills = std::move(recipe.masks);
    if (recipe.border) {
        const auto& border = *recipe.border;
        const float left = ViewportGeometry::scaleX(border.x1, bounds, zoom);
        const float right = ViewportGeometry::scaleX(border.x2, bounds, zoom);
        const float top = ViewportGeometry::scaleY(border.y1, bounds, zoom);
        const float bottom = ViewportGeometry::scaleY(border.y2, bounds, zoom);
        result.lines = {
            { left, top, right, top, border.colour },
            { right, top, right, bottom, border.colour },
            { right, bottom, left, bottom, border.colour },
            { left, bottom, left, top, border.colour }
        };
    }
    return result;
}

Layout layout(int width, int height, bool haveHorizontal, bool haveVertical, int scrollbarWidth) {
    const int plotWidth = width - (haveVertical ? scrollbarWidth : 0);
    const int plotHeight = height - (haveHorizontal ? scrollbarWidth : 0);
    Layout result;
    result.plot = { 0, 0, plotWidth, plotHeight };

    if (haveHorizontal) {
        result.horizontal = { 0, height - scrollbarWidth, plotWidth, scrollbarWidth };
    }

    if (haveVertical) {
        result.vertical = { width - scrollbarWidth, 0, scrollbarWidth, height };
    }

    return result;
}

}
