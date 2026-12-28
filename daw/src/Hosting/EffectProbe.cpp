#include "Hosting/EffectProbe.h"

namespace Daw {

using namespace juce;

static String recallSettings(AudioPluginInstance& effect, const StringArray& settings) {
    std::vector<std::pair<AudioProcessorParameter*, float>> changes;
    for (auto& setting : settings) {
        const auto name = setting.upToFirstOccurrenceOf("=", false, false);
        AudioProcessorParameter* parameter = nullptr;
        for (auto* candidate : effect.getParameters()) {
            if (candidate->getName(128) == name) {
                parameter = candidate;
                break;
            }
        }
        if (!parameter || parameter->getName(128) != name || !setting.containsChar('=')) {
            return "Unknown parameter " + name;
        }
        const float value = setting.fromFirstOccurrenceOf("=", false, false).getFloatValue();
        parameter->setValueNotifyingHost(value);
        changes.emplace_back(parameter, parameter->getValue());
    }
    MemoryBlock state;
    effect.getStateInformation(state);
    for (auto [parameter, value] : changes) {
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }
    effect.setStateInformation(state.getData(), (int) state.getSize());
    for (auto [parameter, value] : changes) {
        if (std::abs(parameter->getValue() - value) > 0.0001f
                && parameter->getText(parameter->getValue(), 128) != parameter->getText(value, 128)) {
            return "Parameter recall failed " + parameter->getName(128);
        }
    }
    return {};
}

String probeEffect(AudioPluginInstance& effect, const StringArray& settings) {
    if (effect.getTotalNumInputChannels() != 2 || effect.getTotalNumOutputChannels() != 2) {
        return "Expected a stereo insert";
    }
    if (auto error = recallSettings(effect, settings); error.isNotEmpty()) {
        return error;
    }
    effect.prepareToPlay(48000, 512);
    constexpr int toneStart = 144000;
    AudioBuffer<float> audio(2, toneStart + 48000);
    audio.clear();
    for (int channel = 0; channel < 2; ++channel) {
        const float amplitude = channel == 0 ? 1.f : 0.5f;
        audio.setSample(channel, 0, amplitude);
        for (int i = toneStart; i < audio.getNumSamples(); ++i) {
            audio.setSample(channel, i, amplitude * std::sin(MathConstants<double>::twoPi * i / 48));
        }
    }
    MidiBuffer midi;
    for (int i = 0; i < audio.getNumSamples(); i += 511) {
        AudioBuffer<float> block(audio.getArrayOfWritePointers(), 2, i, jmin(511, audio.getNumSamples() - i));
        effect.processBlock(block, midi);
        midi.clear();
    }
    for (int channel = 0; channel < 2; ++channel) {
        auto* samples = audio.getReadPointer(channel);
        if (!std::all_of(samples, samples + audio.getNumSamples(), [](float x) { return std::isfinite(x); })) {
            return "Non-finite output";
        }
        const float peak = audio.getMagnitude(channel, 0, audio.getNumSamples());
        if (peak == 0) {
            return "Silent output";
        }
        std::cout << "channel=" << channel << " peak=" << peak
                  << " early=" << audio.getRMSLevel(channel, 1, 11999)
                  << " tap=" << samples[12000] << " repeat=" << samples[24000]
                  << " late=" << audio.getRMSLevel(channel, 48000, 48000)
                  << " tone=" << audio.getRMSLevel(channel, toneStart + 38400, 9600) << std::endl;
    }
    return {};
}

}
