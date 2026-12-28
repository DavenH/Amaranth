#include <algorithm>

#include <Audio/CycleDsp/IrModel.h>
#include <UI/Panels/CurvePanelDrawing.h>
#include <UI/Presentation/CurvePresentation.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <Util/Arithmetic.h>
#include <Util/CommonEnums.h>
#include <Util/NumberUtils.h>

#include "IrModellerPresentation.h"

#include "../../Audio/Effects/IrModellerState.h"

namespace IrModellerPresentation {
namespace {
    CurveViewportPresentation::Layers curveLayers(const ViewportGeometry::Bounds& bounds,
            const ZoomRect& zoom, const ViewportGeometry::GridSpec& grid) {
        const auto product = CurvePanelDrawing::impulseResponseBounds(bounds.height, grid.paddingLeft,
                [&bounds, &zoom](float x) { return int(ViewportGeometry::scaleX(x, bounds, zoom)); });
        CurveViewportPresentation::Layers result;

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

EffectKnobPresentation::Spec parameter(int index, int width) {
    juce::ignoreUnused(width);
    if (!juce::isPositiveAndBelow(index, IrModellerState::parameterSize)) {
        return {};
    }

    const char* captions[] { "len", "gain", "hp" };
    const char* hints[] { "Impulse Response Length", "Postamp", "Highpass filter" };
    EffectKnobPresentation::Spec result { captions[index], hints[index] };
    // HSlider's untouched functions both default to one decimal place.
    result.display = StringFunction();
    result.console = StringFunction();
    if (index == IrModellerState::Length) {
        result.display = StringFunction(0).mul(7.f).add(7.f);
        // Preserve the original pow (not powRev), truncation and display/DSP discrepancy.
        result.console = StringFunction(0).mul(7.f).add(7.f).flr().pow(2.f).withPostString(" samples");
    } else if (index == IrModellerState::Postamp) {
        result.display = StringFunction(0).mul(2.f).sub(1.f).mul(30.f);
        result.console = result.display.withPostString(" dB");
    }
    return result;
}

ActionSpec action(Action which) {
    switch (which) {
        case Action::Enable:     return { 5, 5, "Enable Impulse Modeller" };
        case Action::ZoomAttack: return { 6, 2, "Zoom to zero" };
        case Action::ZoomFull:   return { 6, 3, "Zoom out" };
        case Action::LoadWave:   return { 4, 5, "Load Audio Impulse (.wav)" };
        case Action::UnloadWave: return { 3, 5, "Unload Audio Impulse" };
        case Action::ModelWave:  return { 5, 1, "Model Audio Impulse" };
    }
    return {};
}

PanelControlsPresentation::Spec controlSlots() {
    PanelControlsPresentation::Spec result;
    result.leftItems = { { 1 }, { 27 }, { 6 }, { 51 } };
    result.rightItems = { { 76 } };
    result.sliderCount = IrModellerState::parameterSize;
    result.haveMeshSelector = true;
    return result;
}

IRFrame frame(int width, int height) {
    return frame(width, height, PanelControlsPresentation::frame(width, height, controlSlots()));
}

IRFrame frame(int width, int height, const PanelControlsPresentation::Frame& controls) {
    jassert(controls.leftItems.size() == 4 && controls.rightItems.size() == 1 && controls.sliders.size() == 3);
    if (controls.leftItems.size() != 4 || controls.rightItems.size() != 1 || controls.sliders.size() != 3) {
        return {};
    }

    IRFrame result;
    result.bounds = { 0, 0, width, height };
    result.enable = controls.leftItems[1];
    result.zoomGroup = controls.leftItems[3];
    result.waveGroup = controls.rightItems[0];
    for (int index = 0; index < int(result.zoom.size()); ++index) {
        result.zoom[index] = { result.zoomGroup.getX(), result.zoomGroup.getY() + 24 * index, 24, 24 };
    }
    for (int index = 0; index < int(result.wave.size()); ++index) {
        result.wave[index] = { result.waveGroup.getX(), result.waveGroup.getY() + 24 * index, 24, 24 };
    }
    std::copy(controls.sliders.begin(), controls.sliders.end(), result.parameters.begin());
    result.meshChooser = controls.meshSelector;
    result.outlines = { PanelControlsPresentation::outline(result.enable, true),
                        PanelControlsPresentation::outline(result.zoomGroup),
                        PanelControlsPresentation::outline(result.waveGroup) };
    result.zoomCollapsed = result.zoomGroup.getHeight() < 51;
    result.waveCollapsed = result.waveGroup.getHeight() < 76;
    return result;
}

Style style() {
    Style result;
    result.domainPadding = CycleDsp::irDomainPadding;
    result.grid = { result.domainPadding, 0.f, 0.f, 0.f, false };
    return result;
}

CurveViewportPresentation curve() {
    return curve(style());
}

CurveViewportPresentation curve(const Style& facts) {
    CurveViewportPresentation result;
    result.bipolar = facts.bipolar;
    result.colourA = facts.colourA;
    result.colourB = facts.colourB;
    result.title = facts.title;
    result.nameCorner = facts.nameCorner;
    result.paddingLeft = facts.paddingLeft;
    result.paddingRight = facts.paddingRight;
    result.verticalPadding = facts.verticalPadding;
    result.grid = facts.grid;
    result.initialZoom = facts.initialZoom;
    result.zoomAnchors = facts.zoomAnchors;
    result.layers = curveLayers;
    return result;
}

LengthAxisStyle lengthAxisStyle(int pointSizeScale) {
    const float height = PointOverlayPresentation::fontStyle(pointSizeScale).height;
    return { height, 7.f + juce::jmin(11.f, pointSizeScale * 4.f),
             pointSizeScale == ScaleSizes::ScaleSmall ? 0.65f : 0.85f };
}

ZoomRect buttonZoom(ZoomRect current, Action which) {
    if (which == Action::ZoomAttack) {
        ViewportGeometry::zoomToAttack(current);
    } else if (which == Action::ZoomFull) {
        ViewportGeometry::zoomToFull(current, true, true);
    }
    return current;
}

ZoomRect domainZoom(ZoomRect current, Action which) {
    if (which == Action::ZoomAttack) {
        current.x = CycleDsp::irDomainPadding;
        current.w *= 0.2f;
    } else if (which == Action::ZoomFull) {
        current.x = 0.f;
        current.w = 1.f;
    }
    return current;
}

void prepareSampleOverlay(const Buffer<float>& samples, BufferXY& domain, Buffer<float> alpha) {
    jassert(domain.size() == samples.size() && alpha.size() == samples.size());
    if (samples.empty()) {
        return;
    }

    const auto facts = style();
    const int nextPow2 = Arithmetic::getNextPow2(float(samples.size()));
    const float increment = (1.f - facts.domainPadding) / float(nextPow2);
    domain.x.ramp(facts.domainPadding, increment);
    samples.copyTo(domain.y);
    CurvePresentation::prepareAlpha(domain.y, alpha, facts.sampleBaseAlpha);
    Arithmetic::unpolarize(domain.y);
}

LengthTick lengthTick(float domainX, int commandedImpulseLength) {
    const float fraction = CycleDsp::irSampleFractionAtDomainPosition(domainX);
    const int samples = juce::roundToInt(commandedImpulseLength * fraction);
    const auto text = samples > 800 ? juce::String(juce::roundToInt(samples * 0.001f)) + "k"
                                    : juce::String(samples);
    return { domainX, samples, text };
}

juce::String pointerCoordinates(float x, float y, double padding, int commandedImpulseLength) {
    const float paddedX = (x - padding) / (1.f - padding);
    const int sampleNum = commandedImpulseLength * paddedX;
    const float bipolarY = (y - 0.5f) * 2.f;
    const auto decibels = bipolarY == 0 ? juce::String(L"\t-\u221edB")
            : juce::String(NumberUtils::toDecibels(bipolarY), 2) + " dB";
    return "smp: " + juce::String(sampleNum) + ", " + decibels;
}

}
