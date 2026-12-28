#pragma once

#include <array>

#include <UI/Presentation/ControlsStripPresentation.h>
#include "CurveViewportPresentation.h"
#include "EffectKnobPresentation.h"

namespace WaveshaperPresentation {

// Index zero retains the original ComboBox's no-selection fallback.
inline constexpr int oversampFactors[5] { 1, 1, 2, 4, 8 };

// Parameter order is Waveshaper::Preamp (0), Postamp (1); reset values stay in WaveshaperState.
EffectKnobPresentation::Spec knob(int index, int width);
int oversampleFactorForSelectedId(int selectedId);
int oversampleSelectedIdForFactor(int factor);

// The chooser keeps its original allocation even when a host omits the unmigrated control.
enum StripSlot {
    LeadingSpace,
    Enable,
    EnableSpace,
    PreampKnob,
    KnobSpace,
    PostampKnob,
    AntiAliasSpace,
    MeshChooser,
    SlotCount
};

using StripSlots = std::array<ControlsStripPresentation::Slot, SlotCount>;
using KnobWidths = std::array<int, 2>;
using KnobCollapse = std::array<bool, 2>;

StripSlots stripSlots(const KnobCollapse& previouslyCollapsed = {});

struct Frame {
    juce::Rectangle<int> bounds;
    bool horizontal {};
    juce::Rectangle<int> enable;
    std::array<juce::Rectangle<int>, 2> knobs;
    std::array<juce::Rectangle<int>, 2> labels;
    KnobCollapse knobsCollapsed {};
    juce::Rectangle<int> oversampleBox;
    juce::Rectangle<int> oversampleLabel;
    juce::Rectangle<int> selector;
};

// Text advances come from the host font; parameter values and render products are not inputs.
Frame frame(int width, int height, const KnobWidths& labelWidths = {},
            const KnobCollapse& previouslyCollapsed = {});
Frame frame(int width, int height, const ControlsStripPresentation::Frame& strip,
            const KnobWidths& labelWidths);

struct Style {
    bool bipolar { false };
    Color colourA { EffectCurvePresentation::colour() };
    Color colourB { EffectCurvePresentation::colour() };
    const char* title { "Waveshaper" };
    juce::Point<float> nameCorner { -25.f, 25.f };
    const char* oversampleCaption { "AA factor" };
    juce::Colour labelInk { juce::Colour::greyLevel(0.55f) };
    juce::Colour oversampleLabelInk { juce::Colour::greyLevel(0.65f) };
    ViewportGeometry::GridSpec grid;
    ZoomRect initialZoom;
};

// Supply Constants::WaveshaperPadding from the existing engine configuration.
Style style(float padding);
CurveViewportPresentation curve(float padding);
juce::String pointerCoordinates(float x, float y, double padding);

}
