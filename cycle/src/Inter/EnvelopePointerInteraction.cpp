#include <Util/NumberUtils.h>
#include <Util/Util.h>

#include "EnvelopePointerInteraction.h"
#include "../App/CycleLayerGroups.h"

namespace EnvelopePointerInteraction {

juce::String coordinates(const Rasterization::SamplerView& sampler, const Readout& input) {
    const float length = input.tempoSync
            ? input.beats * input.effectiveScale : input.voiceLengthSeconds;
    const float time = length * input.worldX;
    const float value = sampler.isSampleableAt(input.worldX) ? sampler.sampleAt(input.worldX) : 0.f;
    juce::String y;
    switch (input.group) {
        case LayerGroups::GroupVolume:
            y = Util::getDecibelString(value);
            break;
        case LayerGroups::GroupPitch: {
            if (value == 0 || value == 1) {
                y = "undefined";
            } else {
                const double semitones = NumberUtils::unitPitchToSemis(value);
                const double frequency = NumberUtils::noteToFrequency(input.midiKey, semitones * 100);
                y = (semitones > 0 ? "+" : "") + juce::String(semitones, 2)
                        + " semitones (" + juce::String(frequency, 3) + "Hz)";
            }
            break;
        }
        case LayerGroups::GroupWavePitch: {
            if (value == 0 || value == 1) {
                y = "undefined";
            } else if (input.sampleFundamental.has_value()) {
                const double semitones = NumberUtils::unitPitchToSemis(value);
                const float frequency = NumberUtils::noteToFrequency(*input.sampleFundamental, semitones * 100);
                const float period = input.sampleRate / frequency;
                y = juce::String(frequency, 3) + "Hz, " + juce::String(period, 1) + " smp";
            }
            break;
        }
        case LayerGroups::GroupScratch:
            y = juce::String(value * length, 4) + "s";
            break;
        default:
            break;
    }
    auto message = (input.tempoSync ? juce::String(time, 2) + " beats, " : juce::String(time, 4) + "s, ") + y;
    if (input.worldX > 1) {
        message += " (release region)";
    }
    return message;
}

}
