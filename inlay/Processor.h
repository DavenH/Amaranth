#pragma once

#include "Playback.h"
#include "Audio/PreparedSlots.h"

namespace Inlay {

class Processor final : public juce::AudioProcessor, private juce::VST3ClientExtensions {
public:
    Processor();
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }
    int32_t queryIAudioProcessor(const Steinberg::TUID, void**) override;
    bool stage(const juce::String&, juce::Range<int>);
    void setLight(bool);
    const juce::String getName() const override { return "Inlay"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::ADSR::Parameters amplitudeEnvelope() const;
    struct BendParameters {
        juce::AudioParameterFloat* x;
        juce::AudioParameterFloat* y;
        juce::AudioParameterFloat* sharpness;

        Amaranth::ControlBend get() const {
            return { { x->get(), y->get() }, sharpness->get() };
        }
    };
    std::array<BendParameters, 3> curves;
    Instrument snapshot(juce::String& warning, int& version);
    void preview(const Instrument&);
    void publish(const Instrument&, bool notify = true, const juce::String& warning = {});

    std::atomic<int> revision {};
    Playback playback;
    juce::AudioParameterFloat* attack;
    juce::AudioParameterFloat* decay;
    juce::AudioParameterFloat* sustain;
    juce::AudioParameterFloat* release;
    juce::AudioParameterFloat* gain;
    juce::AudioParameterFloat* overlap;
    juce::AudioParameterBool* cycles;
    bool light {};

private:
    juce::CriticalSection lock;
    Instrument committed;
    juce::String message;
    Amaranth::PreparedSlots<Instrument> prepared;
    juce::SmoothedValue<float> level;
    double rate = 44100.;
    JUCE_DECLARE_WEAK_REFERENCEABLE(Processor)
};

}
