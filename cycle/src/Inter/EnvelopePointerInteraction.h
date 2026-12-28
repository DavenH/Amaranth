#pragma once

#include <optional>

#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

namespace EnvelopePointerInteraction {

struct Readout {
    int group {};
    float worldX {};
    bool tempoSync {};
    float effectiveScale { 1.f };
    float voiceLengthSeconds {};
    int beats { 4 };
    int midiKey {};
    std::optional<float> sampleFundamental;
    float sampleRate {};
};

// Borrows the prepared sampler only for this synchronous call; metadata is owned.
// No display-polyline interpolation or graphical preparation occurs here.
juce::String coordinates(const Rasterization::SamplerView& sampler, const Readout& input);

}
