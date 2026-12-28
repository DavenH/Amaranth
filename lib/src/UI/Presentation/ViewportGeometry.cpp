#include <algorithm>
#include <cmath>

#include "ViewportGeometry.h"
#include "../../Util/NumberUtils.h"

namespace ViewportGeometry {

namespace {

constexpr int minorLineOrder = 64;
constexpr int majorLineOrder = 8;

void fillVerticalLines(
        Buffer<float>& lines,
        float start,
        float end,
        float scale,
        float padding,
        float increment,
        int capacity,
        int extraEndpoint) {
    const int startIndex = juce::jmax(0, (int) ceilf(start / increment));
    const int endIndex = (int) ceilf(end / increment);
    const float offset = padding + startIndex * increment;
    const int maxSize = juce::jmin(capacity, (int) ceilf(scale / increment));
    const int count = juce::jmax(0, juce::jmin(maxSize, endIndex - startIndex) + extraEndpoint);

    lines.resize(count);
    if (count > 0) {
        lines.ramp(offset, increment);
    }
}

void fillHorizontalLines(
        Buffer<float>& lines,
        int order,
        int capacity,
        int reduction,
        float scale,
        float padding,
        int omittedEndpoint) {
    int count = int(order / reduction);
    count = juce::jlimit(2, capacity, NumberUtils::nextPower2(count));
    const float increment = scale / count;

    lines.resize(count - omittedEndpoint);
    if (count > omittedEndpoint) {
        lines.ramp(padding + increment, increment);
    }
}

void updateHorizontalGrid(const Bounds& bounds, const ZoomRect& zoom, const GridSpec& spec, GridBuffers buffers) {
    const float yScale = zoom.yMaximum - spec.paddingTop - spec.paddingBottom;
    const float ratio = float(bounds.width * 0.8) / float(juce::jmax(1, bounds.height));
    const int reduction = juce::jmax(1, juce::roundToInt(ratio));

    fillHorizontalLines(buffers.horizontalMinor, minorLineOrder, maxMinorLines, reduction,
                        yScale, spec.paddingBottom, 0);
    fillHorizontalLines(buffers.horizontalMajor, majorLineOrder, maxMajorLines, reduction,
                        yScale, spec.paddingBottom, 1);
}

void zoomInVertical(ZoomRect& zoom, const Bounds& bounds, int mouseY, float ratio, const ZoomAnchors& anchors) {
    const float oldZoom = zoom.h;
    float y = 1 - invertY(mouseY, bounds, zoom);
    const float noZoomY = 1 - invertYNoZoom(mouseY, bounds);
    bool usualZoom = true;

    zoom.h /= ratio;

    if (noZoomY < 0.125f && anchors.top) {
        y = 1 - invertY(0, bounds, zoom);
    } else if (noZoomY > 0.875f && anchors.bottom) {
        zoom.y = (1 - 1 / ratio) * oldZoom + zoom.y;
        usualZoom = false;
    } else if (noZoomY > 0.4f && noZoomY < 0.6f && anchors.centre) {
        y = 0.5f;
    }

    if (usualZoom) {
        zoom.y = y + (zoom.y - y) / ratio;
    }
}

void zoomInHorizontal(ZoomRect& zoom, const Bounds& bounds, int mouseX, float ratio, const ZoomAnchors& anchors) {
    const float oldZoom = zoom.w;
    float x = invertX(mouseX, bounds, zoom);
    const float noZoomX = invertXNoZoom(mouseX, bounds);

    zoom.w /= ratio;

    if (noZoomX < 0.125f && anchors.left) {
        x = invertX(0, bounds, zoom);
        zoom.x = x + (zoom.x - x) / ratio;
    } else if (noZoomX > 0.875f && anchors.right) {
        zoom.x = (1 - 1 / ratio) * oldZoom + zoom.x;
    } else {
        zoom.x = x + (zoom.x - x) / ratio;
    }
}

}

float scaleX(float x, const Bounds& bounds, const ZoomRect& zoom) {
    return (x - zoom.x) / zoom.w *
            (bounds.width - (bounds.paddingLeft + bounds.paddingRight)) + bounds.paddingLeft;
}

float scaleY(float y, const Bounds& bounds, const ZoomRect& zoom) {
    return (1 - zoom.y - y) / zoom.h *
            (bounds.height - 2 * bounds.verticalPadding) + bounds.verticalPadding;
}

float scaleXNoZoom(float x, const Bounds& bounds) {
    return x * (bounds.width - (bounds.paddingLeft + bounds.paddingRight)) + bounds.paddingLeft;
}

float scaleYNoZoom(float y, const Bounds& bounds) {
    return (1 - y) * (bounds.height - 2 * bounds.verticalPadding) + bounds.verticalPadding;
}

float invertX(int x, const Bounds& bounds, const ZoomRect& zoom) {
    return (x - bounds.paddingLeft) / (float(bounds.width - (bounds.paddingLeft + bounds.paddingRight))) *
            zoom.w + zoom.x;
}

float invertY(int y, const Bounds& bounds, const ZoomRect& zoom) {
    return 1 - zoom.y + zoom.h * (y - bounds.verticalPadding) /
            (2 * bounds.verticalPadding - bounds.height);
}

float invertXNoZoom(int x, const Bounds& bounds) {
    return x / float(bounds.width);
}

float invertYNoZoom(int y, const Bounds& bounds) {
    return (bounds.height - y) / float(bounds.height);
}

float invertDeltaX(int x, const Bounds& bounds, const ZoomRect& zoom) {
    return x / float(bounds.width) * zoom.w;
}

float invertDeltaY(int y, const Bounds& bounds, const ZoomRect& zoom) {
    return (-y) / float(bounds.height) * zoom.h;
}

void scaleX(Buffer<float> values, const Bounds& bounds, const ZoomRect& zoom) {
    const float sumX = -zoom.x;
    const float multX = (bounds.width - bounds.paddingLeft - bounds.paddingRight) / zoom.w;

    values.add(sumX).mul(multX).add(bounds.paddingLeft);
}

void scaleY(Buffer<float> values, const Bounds& bounds, const ZoomRect& zoom) {
    const float multY = (bounds.height - 2 * bounds.verticalPadding) / zoom.h;
    const float sumY = 1 - zoom.y;

    values.mul(-1).add(sumY).mul(multY).add(bounds.verticalPadding);
}

void scaleXNoZoom(Buffer<float> values, const Bounds& bounds) {
    const float multX = bounds.width - (bounds.paddingLeft + bounds.paddingRight);

    values.mul(multX).add(bounds.paddingLeft);
}

void scaleYNoZoom(Buffer<float> values, const Bounds& bounds) {
    const float multY = bounds.height - 2.f * (float) bounds.verticalPadding;
    const float sumY = 1.f;

    values.mul(-1.f).add(sumY).mul(multY).add(bounds.verticalPadding);
}

void updateGrid(
        const Bounds& bounds,
        const ZoomRect& zoom,
        const GridSpec& spec,
        GridBuffers buffers,
        bool onlyVertical) {
    const float zoomLeft = zoom.x - spec.paddingLeft;
    const float zoomRight = zoom.x + zoom.w - spec.paddingRight;
    const float xScale = zoom.xMaximum - spec.paddingLeft - spec.paddingRight;
    const float fineIncrement = spec.timeRelevant
            ? 1.f / NumberUtils::nextPower2(juce::roundToInt(16 / zoom.w))
            : xScale / float(minorLineOrder);
    const float coarseIncrement = spec.timeRelevant
            ? 4 * fineIncrement
            : xScale / float(majorLineOrder);

    fillVerticalLines(buffers.verticalMinor, zoomLeft, zoomRight, xScale, spec.paddingLeft,
                      fineIncrement, maxMinorLines, 1);
    fillVerticalLines(buffers.verticalMajor, zoomLeft, zoomRight, xScale, spec.paddingLeft,
                      coarseIncrement, maxMajorLines, 0);

    if (onlyVertical) {
        buffers.horizontalMinor.resize(0);
        buffers.horizontalMajor.resize(0);
        return;
    }

    updateHorizontalGrid(bounds, zoom, spec, buffers);
}

bool HorizontalGrid::operator==(const HorizontalGrid& other) const {
    return major == other.major && minor == other.minor;
}

void setHorizontalGrid(GridBuffers buffers, const HorizontalGrid& grid) {
    jassert(grid.major.size() <= maxMajorLines && grid.minor.size() <= maxMinorLines);
    buffers.horizontalMajor.resize(int(juce::jmin(grid.major.size(), size_t(maxMajorLines))));
    buffers.horizontalMinor.resize(int(juce::jmin(grid.minor.size(), size_t(maxMinorLines))));
    std::copy_n(grid.major.begin(), buffers.horizontalMajor.size(), buffers.horizontalMajor.begin());
    std::copy_n(grid.minor.begin(), buffers.horizontalMinor.size(), buffers.horizontalMinor.begin());
}

bool isValidZoom(const ZoomRect& zoom) {
    constexpr float tolerance = 1.0e-5f;
    return zoom.xMinimum <= zoom.xMaximum + tolerance &&
            zoom.yMinimum <= zoom.yMaximum + tolerance &&
            zoom.w >= -tolerance &&
            zoom.h >= -tolerance &&
            zoom.x >= zoom.xMinimum - tolerance &&
            zoom.y >= zoom.yMinimum - tolerance &&
            zoom.x + zoom.w <= zoom.xMaximum + tolerance &&
            zoom.y + zoom.h <= zoom.yMaximum + tolerance;
}

void constrainZoom(ZoomRect& zoom) {
    NumberUtils::constrain<float>(zoom.w, 0.001f, zoom.xMaximum - zoom.xMinimum);
    NumberUtils::constrain<float>(zoom.h, 0.005f, zoom.yMaximum - zoom.yMinimum);
    NumberUtils::constrain<float>(zoom.x, zoom.xMinimum, zoom.xMaximum - zoom.w);
    NumberUtils::constrain<float>(zoom.y, zoom.yMinimum, zoom.yMaximum - zoom.h);
}

void zoomIn(
        ZoomRect& zoom,
        const Bounds& bounds,
        Axis axis,
        int mouseX,
        int mouseY,
        float ratio,
        const ZoomAnchors& anchors) {
    if (axis == Axis::Vertical) {
        zoomInVertical(zoom, bounds, mouseY, ratio, anchors);
    } else {
        zoomInHorizontal(zoom, bounds, mouseX, ratio, anchors);
    }
}

void zoomOut(ZoomRect& zoom, const Bounds& bounds, Axis axis, int mouseX, int mouseY, float ratio) {
    if (axis == Axis::Vertical) {
        const float oldZoom = zoom.h;
        const float y = 1 - invertY(mouseY, bounds, zoom);

        zoom.h *= ratio;
        zoom.y = y + (zoom.y - y) * zoom.h / oldZoom;
    } else {
        const float oldZoom = zoom.w;
        const float x = invertX(mouseX, bounds, zoom);

        zoom.w *= ratio;
        zoom.x = x + (zoom.x - x) * zoom.w / oldZoom;
    }
}

float horizontalPanStart(const ZoomRect& zoom, float wheelDelta) {
    return zoom.x - zoom.w * wheelDelta;
}

bool contractToRange(ZoomRect& zoom, Buffer<float> y) {
    float minY = 1;
    float maxY = 0;

    if (y.empty()) {
        zoom.h = 1.f;
        zoom.y = 0.f;
        return false;
    }

    y.minmax(minY, maxY);

    float diff = juce::jmax(0.02f, maxY - minY);
    if (diff > 0.25f) {
        diff = 1.f;
    }

    const float padRatio = 1.4f;
    zoom.h = diff * padRatio;
    NumberUtils::constrain(zoom.h, 0.02f, 1.f);

    const float zy = 1.f - 0.5f * (minY + maxY + zoom.h);
    zoom.y = juce::jmax(0.f, zy);
    if (zoom.y + zoom.h > 1.f) {
        zoom.y = 1.f - zoom.h;
    }
    return true;
}

void zoomToAttack(ZoomRect& zoom) {
    zoom.x = 0;
    zoom.w *= 0.2f;
}

void zoomToFull(ZoomRect& zoom, bool horizontal, bool vertical) {
    if (horizontal) {
        zoom.x = zoom.xMinimum;
        zoom.w = zoom.xMaximum - zoom.xMinimum;
    }
    if (vertical) {
        zoom.y = zoom.yMinimum;
        zoom.h = zoom.yMaximum - zoom.yMinimum;
    }
}

}
