#pragma once

#include <JuceHeader.h>

namespace Effects {

using namespace juce;

struct Control {
    String id;
    String name;
    String unit;
    float low;
    float high;
    float initial;
    float step = 0.1f;
    float skew = 1.f;
};

struct Plot {
    Graphics& g;
    Rectangle<float> area;
    Rectangle<float> bounds;
    void grid(int columns, int rows, int majorX, int majorY) const;
    Colour accent(float level) const;
    void trace(Path line, float baseline) const;
    void label(String text, float x, float y) const;
};

class Processor : public AudioProcessor {
public:
    Processor(String description, int columns, std::vector<Control> controls);

    const String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(AudioBuffer<float>&, MidiBuffer&) final;
    void releaseResources() override {}
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    virtual int revision() const { return 0; }
    virtual void draw(const Plot&) {}
    virtual std::unique_ptr<Component> createOverlay() { return {}; }
    virtual int plotHeight() const { return 186; }
    const String description;
    const int columns;
    const std::vector<Control> controls;
    AudioProcessorValueTreeState state;
    std::atomic<float> peak {};

protected:
    virtual void appendState(ValueTree&) const {}
    virtual void restoreState(ValueTree&) {}
    virtual void process(AudioBuffer<float>&) = 0;
    float value(int index) const { return parameters[index]->load(); }

private:
    std::vector<std::atomic<float>*> parameters;
};

}
