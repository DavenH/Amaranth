#pragma once

#include <JuceHeader.h>

namespace Effects {

using namespace juce;

constexpr int stageGap = 12;
constexpr int dialDragPixels = 120;
constexpr int dialHeight = 74;
constexpr int dialRowStride = dialHeight + 4;

struct Control {
    String id;
    String name;
    String unit;
    float low;
    float high;
    float initial;
    float step = 0.1f;
    float skew = 1.f;
    bool plotOnly {};
    StringArray choices;
    String caption;
    String help;
};

struct DialGroup {
    String name;
    int count;
    int span = count;
    String enabledBy;
};

// A row of headings or a plot with its own knob layout. Bounds are local to the overlay.
class DialOverlay : public Component {
public:
    struct Placement {
        Rectangle<int> bounds;
        Colour accent;
    };

    virtual int dialHeaderHeight() const { return 0; }
    virtual Placement placeDial(int slot, Rectangle<int> row) const = 0;
};

struct Plot {
    Graphics& g;
    Rectangle<float> area;
    Rectangle<float> bounds;
    static Rectangle<float> axes(Rectangle<float> bounds, float sideInset);
    static void intercept(Graphics& g, Point<float> centre, Colour colour, float diameter = 3.f);
    static Colour gridColour(bool major);
    void frequencyGrid(float upperHz) const;
    void grid(int columns, int rows, int majorX, int majorY) const;
    Colour accent(float level) const;
    void trace(Path line, float baseline, int textureOffset = 0) const;
    void label(String text, float x, float y) const;
    void tick(String text, float x) const;
};

class Processor : public AudioProcessor, private AudioProcessorValueTreeState::Listener {
public:
    Processor(int columns, std::vector<Control> controls, std::vector<DialGroup> groups = {});

    const String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    ~Processor() override;
    int getNumPrograms() override { return (int) programs.size(); }
    int getCurrentProgram() override { return current.load(); }
    void setCurrentProgram(int index) override;
    const String getProgramName(int index) override;
    String presetTitle() const;
    void compare();
    bool comparing() const { return sideB; }
    bool savePreset(const File& file);
    bool loadPreset(const File& file);
    void modelChanged();
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(AudioBuffer<float>&, MidiBuffer&) final;
    void processBlockBypassed(AudioBuffer<float>&, MidiBuffer&) override;
    void reset() override { delayed.clear(); }
    void releaseResources() override {}
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    virtual int revision() const { return 0; }
    virtual void draw(const Plot&) {}
    virtual std::unique_ptr<Component> createOverlay(Component&) { return {}; }
    virtual int editorWidth() const { return plotHeight() == 0 ? 388 : 680; }
    virtual bool centredPresets() const { return false; }
    virtual String dialParameter(const Control& control) const { return control.id; }
    virtual int dialPosition(int index) const { return index; }
    virtual int plotHeight() const { return 186; }
    const int columns;
    const std::vector<Control> controls;
    const std::vector<DialGroup> dialGroups;
    AudioProcessorValueTreeState state;
    std::atomic<float> peak {};

protected:
    void prepareLatency(int frames, int latency);
    dsp::AudioBlock<const float> delayedInput(int frames) const;
    using SettingsList = std::initializer_list<std::pair<const char*, float>>;
    void program(String name, SettingsList values, std::initializer_list<ValueTree> models = {});
    virtual void appendState(ValueTree&) const {}
    virtual void migrateState(ValueTree&) const {}
    virtual void restoreState(ValueTree&) {}
    virtual void process(AudioBuffer<float>&) = 0;
    float value(int index) const { return parameters[index]->load(); }

    void parameterChanged(const String&, float) override { modified = true; }

private:
    void processBlocks(AudioBuffer<float>& audio, bool bypassed);
    AudioBuffer<float> delayed;
    ValueTree snapshot();
    void recall(ValueTree tree);
    std::vector<ValueTree> programs;
    std::atomic<int> current {};
    std::atomic<bool> modified {};
    ValueTree other;
    bool sideB {};
    std::vector<std::atomic<float>*> parameters;
};

}
