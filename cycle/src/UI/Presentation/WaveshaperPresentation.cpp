#include <UI/Panels/CurvePanelDrawing.h>

#include "WaveshaperPresentation.h"

#include "../../Audio/Effects/WaveShaper.h"

namespace WaveshaperPresentation {
namespace {
    CurveViewportPresentation::Layers curveLayers(const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, const ViewportGeometry::GridSpec& grid) {
        const auto product = CurvePanelDrawing::waveshaperBounds(bounds.width, bounds.height, grid.paddingLeft,
                [&bounds, &zoom](float x) { return int(ViewportGeometry::scaleX(x, bounds, zoom)); },
                [&bounds, &zoom](float y) { return int(ViewportGeometry::scaleY(y, bounds, zoom)); });
        CurveViewportPresentation::Layers result;
        result.foreground.fills.assign(product.masks.begin(), product.masks.end());
        const auto& border = product.border;
        result.foreground.lines = {
            { border.x1, border.y1, border.x2, border.y1, border.colour },
            { border.x2, border.y1, border.x2, border.y2, border.colour },
            { border.x2, border.y2, border.x1, border.y2, border.colour },
            { border.x1, border.y2, border.x1, border.y1, border.colour }
        };
        return result;
    }
}

EffectKnobPresentation::Spec knob(int index, int width) {
    juce::ignoreUnused(width);
    if (!juce::isPositiveAndBelow(index, Waveshaper::numWaveshaperParams)) {
        return {};
    }

    const bool preamp = index == Waveshaper::Preamp;
    EffectKnobPresentation::Spec result { preamp ? "Pre" : "Post", preamp ? "Preamp" : "Postamp" };
    // The original Post display is +/-30 dB even though calcPostamp uses +/-45 dB.
    result.display = StringFunction(0).mul(2.f).sub(1.f).mul(preamp ? 45.f : 30.f);
    result.console = result.display.withPostString(" dB");
    return result;
}

int oversampleFactorForSelectedId(int selectedId) {
    return juce::isPositiveAndBelow(selectedId, 5) ? oversampFactors[selectedId] : oversampFactors[0];
}

int oversampleSelectedIdForFactor(int factor) {
    for (int selectedId = 1; selectedId < 5; ++selectedId) {
        if (oversampFactors[selectedId] == factor) {
            return selectedId;
        }
    }
    return 1;
}

StripSlots stripSlots(const KnobCollapse& previouslyCollapsed) {
    // Knob::setDefaults, IconButton and MeshSelector supply these original size facts.
    return {{
        { 8, 8 },
        { 24, 24 },
        { 10, 2 },
        { 28, 24, previouslyCollapsed[Waveshaper::Preamp] ? 24 : 28 },
        { 4, 2 },
        { 28, 24, previouslyCollapsed[Waveshaper::Postamp] ? 24 : 28 },
        { 80, 80 },
        { 22, 22 }
    }};
}

Frame frame(int width, int height, const KnobWidths& labelWidths, const KnobCollapse& previouslyCollapsed) {
    const auto slots = stripSlots(previouslyCollapsed);
    return frame(width, height, ControlsStripPresentation::frame(width, height, slots.data(), slots.size()), labelWidths);
}

Frame frame(int width, int height, const ControlsStripPresentation::Frame& strip, const KnobWidths& labelWidths) {
    jassert(strip.slots.size() == SlotCount);
    if (strip.slots.size() != SlotCount) {
        return {};
    }

    Frame result;
    result.bounds = { 0, 0, width, height };
    result.horizontal = strip.horizontal;
    result.enable = strip.slots[Enable].bounds;
    result.selector = strip.slots[MeshChooser].bounds;
    const int knobSlots[] { PreampKnob, PostampKnob };
    for (int index = 0; index < Waveshaper::numWaveshaperParams; ++index) {
        const auto& placement = strip.slots[knobSlots[index]];
        // Preserve WaveshaperUI's y=1 override, even for a vertical strip.
        const auto bounds = placement.bounds.withY(1);
        result.knobs[index] = bounds;
        result.knobsCollapsed[index] = placement.collapsed;
        result.labels[index] = { bounds.getX() + (bounds.getWidth() - labelWidths[index]) / 2,
                                 bounds.getBottom(), labelWidths[index], 6 };
    }

    auto remaining = result.bounds.reduced(0, 3);
    remaining.removeFromLeft(result.knobs[Waveshaper::Postamp].getRight());
    remaining.removeFromLeft(15);
    auto oversample = remaining.removeFromLeft(70);
    result.oversampleLabel = oversample.removeFromBottom(8);
    oversample.removeFromBottom(1);
    result.oversampleBox = oversample.removeFromLeft(45);
    return result;
}

Style style(float padding) {
    Style result;
    result.grid = { padding, padding, padding, padding, false };
    result.initialZoom = { 0.5f * padding, 0.5f * padding, 1.f - padding, 1.f - padding };
    return result;
}

CurveViewportPresentation curve(float padding) {
    const auto facts = style(padding);
    CurveViewportPresentation result;
    result.bipolar = facts.bipolar;
    result.colourA = facts.colourA;
    result.colourB = facts.colourB;
    result.title = facts.title;
    result.nameCorner = facts.nameCorner;
    result.grid = facts.grid;
    result.initialZoom = facts.initialZoom;
    result.layers = curveLayers;
    return result;
}

juce::String pointerCoordinates(float x, float y, double padding) {
    const float inverseSize = 1.f / float(1.f - 2.f * padding);
    const auto transformedX = static_cast<float>((x - padding) * inverseSize);
    const auto transformedY = static_cast<float>((y - padding) * inverseSize);
    return juce::String(transformedX, 2) + ", " + juce::String(transformedY, 2);
}

}
