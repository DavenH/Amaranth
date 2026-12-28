#pragma once

#include <array>

#include <Array/BufferXY.h>
#include <UI/Presentation/PanelControlsPresentation.h>

#include "CurveViewportPresentation.h"
#include "EffectKnobPresentation.h"

namespace IrModellerPresentation {

// Index/order is IrModellerState::Parameter. Resets remain owned by IrModellerState.
EffectKnobPresentation::Spec parameter(int index, int width);

enum class Action { Enable, ZoomAttack, ZoomFull, LoadWave, UnloadWave, ModelWave };

struct ActionSpec {
    int iconX {};
    int iconY {};
    const char* hint {};
};

ActionSpec action(Action which);

struct IRFrame {
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> enable;
    juce::Rectangle<int> zoomGroup;
    std::array<juce::Rectangle<int>, 2> zoom;
    juce::Rectangle<int> waveGroup;
    // Load, unload, model. The last slot is reserved until the real modelling workflow is available.
    std::array<juce::Rectangle<int>, 3> wave;
    std::array<juce::Rectangle<int>, 3> parameters;
    juce::Rectangle<int> meshChooser;
    // Enable, zoom, wave; preserve the enable container's translateUp1 outline.
    std::array<PanelControlsPresentation::Outline, 3> outlines;
    bool zoomCollapsed {};
    bool waveCollapsed {};
};

// Size facts from addEnablementIcon and the two original vertical RetractableCallouts.
PanelControlsPresentation::Spec controlSlots();
IRFrame frame(int width, int height);
IRFrame frame(int width, int height, const PanelControlsPresentation::Frame& controls);

struct Style {
    bool bipolar { true };
    float baseline { 0.5f };
    int paddingLeft {};
    int paddingRight {};
    int verticalPadding {};
    float domainPadding {};
    Color colourA { EffectCurvePresentation::colour() };
    Color colourB { EffectCurvePresentation::colour() };
    Color sampleColour { 0.7f, 0.3f, 0.5f, 0.3f };
    float sampleBaseAlpha { 0.3f };
    Color impulseColour { 1.f, 0.62f, 0.7f, 0.75f };
    const char* title { "IR Modeller" };
    const char* controlsTitle { "IMPULSE MODELLER" };
    juce::Point<float> nameCorner { -8.f, 5.f };
    ViewportGeometry::GridSpec grid;
    ZoomRect initialZoom;
    ViewportGeometry::ZoomAnchors zoomAnchors { false, true, false, true, false };
};

Style style();
CurveViewportPresentation curve();
CurveViewportPresentation curve(const Style& facts);

struct LengthAxisStyle {
    float height {};
    float bottomOffset {};
    float brightness {};
};

// MiscGraphics font heights and IrModellerUI's existing scale placement/ink facts.
LengthAxisStyle lengthAxisStyle(int pointSizeScale);

// Visible buttons use ZoomPanel/ViewportGeometry, including full vertical reset.
// These calculate requests only; the host retains constraints and notification.
ZoomRect buttonZoom(ZoomRect current, Action which);
// The separate legacy IrModellerUI::doZoomAction aligns attack to the domain padding
// and leaves the vertical view unchanged. Do not substitute it for the button path.
ZoomRect domainZoom(ZoomRect current, Action which);

// Caller-owned, equally-sized domain buffers. O(sampleCount), no decoding, resampling,
// peak normalization or DSP. Alpha uses the raw samples before unpolarization.
// The sample overlay supplements, never replaces, the independently authored curve.
// Visibility is waveLoaded, not usingWave; resource publication/caching stays with the host.
void prepareSampleOverlay(const Buffer<float>& samples, BufferXY& domain, Buffer<float> alpha);

struct LengthTick {
    float domainX {};
    int samples {};
    juce::String text;
};

// Pass the raw commanded impulse length, not a length reconstructed from a clamped slider.
LengthTick lengthTick(float domainX, int commandedImpulseLength);

// Preserve the original padded float sample index and NumberUtils dB feedback.
juce::String pointerCoordinates(float x, float y, double padding, int commandedImpulseLength);

}
