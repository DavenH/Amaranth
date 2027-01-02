#include "Processor.h"

namespace Inlay {

using namespace juce;

Processor::Processor() :
        AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)) {
    auto parameter = [this](String name, float low, float high, float initial, String unit, float skew = 1.f) {
        NormalisableRange<float> range(low, high, 1.f, skew);
        auto* control = new AudioParameterFloat(ParameterID(name.toLowerCase(), 1), name, range, initial,
                AudioParameterFloatAttributes().withLabel(unit));
        addParameter(control);
        return control;
    };
    attack = parameter("Attack", 0, 4000, 8, "ms", .3f);
    decay = parameter("Decay", 0, 4000, 310, "ms", .4f);
    sustain = parameter("Sustain", 0, 100, 72, "%");
    release = parameter("Release", 0, 8000, 680, "ms", .4f);
    gain = parameter("Output", -60, 12, -6, "dB");
    overlap = parameter("Crossfade", 0, 50, 25, "%");
    cycles = new AudioParameterBool(ParameterID("cycles", 1), "Timestretch", true);
    addParameter(cycles);
    // Append to preserve the parameter order of existing Strata sessions.
    const auto bend = [this](const String& stage) {
        const auto coordinate = [this, &stage](const String& axis, float initial) {
            const String name = stage + " " + axis;
            auto* parameter = new AudioParameterFloat(ParameterID(stage.toLowerCase() + axis, 1), name,
                    NormalisableRange<float>(0.f, 1.f), initial);
            addParameter(parameter);
            return parameter;
        };
        return BendParameters { coordinate("X", .5f), coordinate("Y", .5f),
                coordinate("Sharpness", (float) Amaranth::ControlBend::defaultSharpness) };
    };
    curves = { bend("Attack"), bend("Decay"), bend("Release") };
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const {
    return layout.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

const String Processor::getProgramName(int) {
    const ScopedLock guard(lock);
    return committed.name;
}

Instrument Processor::snapshot(String& warning, int& version) {
    const ScopedLock guard(lock);
    warning = message;
    version = revision.load();
    return committed;
}

void Processor::preview(const Instrument& instrument) {
    const ScopedLock guard(lock);
    playback.prepareSources(instrument);
    prepared.next() = instrument;
    playback.discardRequests();
    prepared.publish();
}

void Processor::publish(const Instrument& instrument, bool notify, const String& warning) {
    {
        const ScopedLock guard(lock);
        committed = instrument;
        message = warning;
        preview(committed);
        ++revision;
    }
    if (notify) {
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }
}

void Processor::prepareToPlay(double sampleRate, int) {
    rate = sampleRate;
    playback.reset(rate);
    level.reset(rate, .01);
    level.setCurrentAndTargetValue(Decibels::decibelsToGain(gain->get(), -60.f));
}

void Processor::releaseResources() {
    playback.reset(rate);
}

ADSR::Parameters Processor::amplitudeEnvelope() const {
    return { attack->get() * .001f, decay->get() * .001f, sustain->get() * .01f, release->get() * .001f };
}

void Processor::processBlock(AudioBuffer<float>& output, MidiBuffer& midi) {
    const ScopedNoDenormals guard;
    if (prepared.consume()) {
        playback.reset(rate);
    }
    Settings settings;
    settings.envelope = amplitudeEnvelope();
    for (size_t i = 0; i < curves.size(); ++i) {
        settings.bends[i] = curves[i].get();
    }
    settings.cycles = cycles->get();
    settings.offline = isNonRealtime();
    settings.overlap = overlap->get() * .01f;
    playback.process(prepared.current(), settings, output, midi);
    level.setTargetValue(Decibels::decibelsToGain(gain->get(), -60.f));
    level.applyGain(output, output.getNumSamples());
    midi.clear();
}

// The original patch key predates the user-facing Timestretch name.
static String stateKey(const AudioProcessorParameter& parameter, const AudioParameterBool* cycles) {
    return &parameter == cycles ? String("Cycles") : parameter.getName(32);
}

void Processor::getStateInformation(MemoryBlock& data) {
    const ScopedLock guard(lock);
    auto state = committed.save();
    for (auto* control : getParameters()) {
        state.setProperty(stateKey(*control, cycles), control->getValue(), nullptr);
    }
    MemoryOutputStream stream(data, false);
    state.writeToStream(stream);
}

void Processor::setStateInformation(const void* data, int size) {
    if (!data || size <= 0) {
        return;
    }
    const auto state = ValueTree::readFromData(data, (size_t) size);
    if (!state.hasType("Inlay")) {
        return;
    }
    String error;
    auto instrument = Instrument::restore(state, error);
    for (auto* control : getParameters()) {
        const float value = state.getProperty(stateKey(*control, cycles), control->getDefaultValue());
        if (value >= 0 && value <= 1) {
            control->setValueNotifyingHost(value);
        }
    }
    publish(instrument, false, error);
}

}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new Inlay::Processor();
}
