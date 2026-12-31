#include "UI/OutputMeterPresentation.h"
#include "UI/CanvasChromePalette.h"

#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <UI/Properties/RotaryDial.h>

namespace CycleV2 {

using juce::jmin;
using juce::jmax;

bool OutputMeterBallistics::update(OutputMeterLevels measured) {
    const OutputMeterLevels next {
            nextLevel(currentLevels.left, measured.left),
            nextLevel(currentLevels.right, measured.right)
    };
    const bool changed = next != currentLevels;
    currentLevels = next;
    return changed;
}

void OutputMeterBallistics::reset() {
    currentLevels = {};
}

float OutputMeterBallistics::nextLevel(float current, float measured) {
    constexpr float releaseMultiplier = 0.8f;
    constexpr float silenceFloor = 0.001f;
    const float target = juce::jlimit(0.f, 1.f, measured);
    if (target >= current) {
        return target;
    }

    const float released = current * releaseMultiplier;
    return released > silenceFloor ? juce::jmax(target, released) : target;
}

OutputMeterLayout OutputMeterPresentation::layout(
        juce::Rectangle<float> area,
        float zoom) {
    const auto content = area.reduced(6.f * zoom);
    const float labelHeight = jmin(20.f * zoom, content.getHeight() * 0.25f);
    const float diameter = jmax(0.f, jmin(72.f * zoom, content.getHeight() - labelHeight, content.getWidth()));
    auto group = content.withSizeKeepingCentre(diameter, diameter + labelHeight);
    const auto target = group.removeFromTop(diameter);
    return { target, target.reduced(5.f * zoom), group };
}

float OutputMeterPresentation::displayLevelForAmplitude(float amplitude) {
    constexpr float floorDecibels = -60.f;
    const float clamped = juce::jlimit(0.f, 1.f, amplitude);
    if (clamped <= 0.f) {
        return 0.f;
    }

    const float decibels = juce::Decibels::gainToDecibels(clamped, floorDecibels);
    return juce::jlimit(0.f, 1.f, (decibels - floorDecibels) / -floorDecibels);
}

juce::String OutputMeterPresentation::gainLabel(float gainUnitValue) {
    const float decibels = CycleDsp::outputGainDecibels(gainUnitValue);
    const int rounded = juce::roundToInt(decibels);
    if (rounded == 0) {
        return "0 dB";
    }

    return juce::String(rounded > 0 ? "+" : "") + juce::String(rounded) + " dB";
}

void OutputMeterPresentation::paint(
        juce::Graphics& graphics,
        juce::Rectangle<float> area,
        float leftLevel,
        float rightLevel,
        juce::Colour colour,
        float gainUnitValue,
        float zoom) {
    const auto control = layout(area, zoom);
    if (control.gainHitTarget.isEmpty()) {
        return;
    }
    const float scale = jmin(zoom, control.gainHitTarget.getWidth() / 52.f);
    Amaranth::Properties::paintRotaryDial(graphics, control.gainDial, gainUnitValue, 0.5f,
            { CanvasChromePalette::strongBorder, colour, CanvasChromePalette::mutedText,
              CanvasChromePalette::raisedSurface, CanvasChromePalette::strongBorder, CanvasChromePalette::text },
            false, scale);

    const float level = displayLevelForAmplitude(jmax(leftLevel, rightLevel));
    if (level > 0.f) {
        const float radius = control.gainHitTarget.getWidth() * 0.5f - 1.5f * scale;
        const float limit = juce::MathConstants<float>::pi * 0.78f;
        const auto centre = control.gainHitTarget.getCentre();
        juce::Path arc;
        arc.addCentredArc(centre.x, centre.y, radius, radius, 0.f, -limit, (2.f * level - 1.f) * limit, true);
        graphics.setColour(level >= 1.f ? juce::Colour(0xffff705f) : juce::Colour(0xff89d8ae));
        graphics.strokePath(arc, juce::PathStrokeType(2.5f * scale,
                juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    graphics.setColour(juce::Colours::white.withAlpha(0.74f));
    graphics.setFont(juce::jmax(8.5f, juce::jmin(
            12.f * zoom, control.gainLabel.getHeight() * 0.85f)));
    graphics.drawFittedText(
            gainLabel(gainUnitValue),
            control.gainLabel.toNearestInt(),
            juce::Justification::centred,
            1);
}

}
