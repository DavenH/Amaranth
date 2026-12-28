#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

class QtRuntime;

class HostingProcessor final : public juce::AudioProcessor {
public:
    HostingProcessor();
    ~HostingProcessor() override;

    const juce::String getName() const override { return "Amaranth Qt Hosting Lab"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layout) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    juce::AudioParameterFloat* gain = nullptr;
    std::shared_ptr<QtRuntime> runtime;
};
