#include <cmath>

#include <UI/Presentation/PointOverlayPresentation.h>
#include <Util/CommonEnums.h>

#include "EnvelopeCurvePresentation.h"

namespace EnvelopeCurvePresentation {
namespace {

CurveViewportPresentation::Layers layers(const ViewportGeometry::Bounds& bounds,
                                        const ZoomRect& zoom, const ViewportGeometry::GridSpec&) {
    CurveViewportPresentation::Layers result;
    result.foreground = ViewportPresentation::projectOutline(bounds, zoom);
    if (const auto tint = background(bounds, zoom)) {
        result.underlayFills.push_back(*tint);
    }
    return result;
}

}

PathStyle pathStyle() {
    return { false, false };
}

CurveViewportPresentation viewport() {
    CurveViewportPresentation result;
    result.colourA = Color(0.5f, 0.71f, 1.f);
    result.colourB = result.colourA;
    result.title = "Envelopes";
    result.nameCorner = { -8.f, 5.f };
    result.paddingLeft = 3;
    result.paddingRight = 3;
    result.verticalPadding = 2;
    result.grid.timeRelevant = true;
    result.initialZoom.xMaximum = juce::MathConstants<float>::sqrt2;
    result.zoomAnchors.right = false;
    result.layers = layers;
    return result;
}

CurvePresentation::Section sourceSection(int sampleCount, int zeroIndex) {
    const int count = juce::jmax(0, sampleCount);
    const int start = juce::jlimit(0, count, juce::jmax(0, zeroIndex - 4));
    return { start, count - start };
}


CurvePresentation::ColouredSegments colours(LoopPoints points, float terminalX, bool active, float sectionAlpha) {
    const Color attack(0.5f, 0.71f, 1.f, active ? 0.75f : 0.45f);
    const Color loop(0.6f, 0.45f, 0.25f, active ? sectionAlpha : 0.45f);
    const Color release(0.5f, 0.2f, 0.25f, active ? sectionAlpha : 0.45f);
    // Sustain interpolates from the preceding sample, rather than inserting a second sharp seam.
    return { attack, { { points.loopStart, points.loopStart < 0 ? attack : loop, true },
                       { points.sustain, release, false } }, terminalX };
}

std::optional<ViewportGeometry::HorizontalGrid> horizontalGrid(bool logarithmic) {
    if (!logarithmic) {
        return std::nullopt;
    }
    ViewportGeometry::HorizontalGrid result;
    result.minor.resize(16);
    Buffer<float> levels(result.minor.data(), int(result.minor.size()));
    levels.ramp(1.f, 1.f).powCRev(0.5f).mul(30.f).add(1.f).ln().div(logf(31.f));
    return result;
}

std::optional<ViewportPresentation::Fill> background(const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    const float one = ViewportGeometry::scaleX(1.f, bounds, zoom) - 1;
    const float end = ViewportGeometry::scaleXNoZoom(1.f, bounds);
    if (end <= one) {
        return std::nullopt;
    }
    return ViewportPresentation::Fill { one, ViewportGeometry::scaleY(0.f, bounds, zoom),
                                       end, ViewportGeometry::scaleY(1.f, bounds, zoom),
                                       Color(0.17f, 0.1f, 0.14f, 0.3f) };
}

float durationSeconds(float voiceLengthSecs, bool tempoSync, float scale, float effectiveScale, int beats) {
    if (tempoSync) {
        return float(beats) / effectiveScale;
    }
    return scale != 1 ? voiceLengthSecs * effectiveScale : voiceLengthSecs;
}

juce::String durationText(float seconds) {
    if (seconds == 0) {
        return "0";
    }
    const int decimals = juce::jlimit(1, 4, int(-logf(seconds)));
    if (seconds < 1.f) {
        return juce::String(seconds, decimals + 1);
    }
    if (seconds < 2.5f) {
        return juce::String(seconds, decimals);
    }
    return juce::String(juce::roundToInt(seconds));
}

DurationStyle durationStyle(int pointSizeScale) {
    const float height = PointOverlayPresentation::fontStyle(pointSizeScale).height;
    return { height, 3 - float(pointSizeScale) * 1.5f,
             pointSizeScale == ScaleSizes::ScaleSmall ? 0.45f : 0.78f };
}

juce::Point<float> durationPosition(float worldX, const ViewportGeometry::Bounds& bounds,
                                  const ZoomRect& zoom, int pointSizeScale) {
    return { ViewportGeometry::scaleX(worldX, bounds, zoom) + 1, durationStyle(pointSizeScale).topOffset };
}

}
