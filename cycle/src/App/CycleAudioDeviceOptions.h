#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "JuceHeader.h"

class AudioHub;
class CycleAudioPlayback;

// Concrete standalone device intentions over the existing AudioHub manager.
// No toolkit objects, duplicate device manager, playback engine or preset edits.
class CycleAudioDeviceOptions final : private juce::ChangeListener {
public:
    struct SelectorFacts {
        int minInputs { 0 };
        int maxInputs { 0 };
        int minOutputs { 2 };
        int maxOutputs { 2 };
        bool midiInputs { true };
        bool midiOutput { false };
        bool stereoPairs { true };
        bool hideAdvanced { false };
    };

    struct Context {
        juce::String type;
        juce::String output;
        juce::StringArray channelNames;
    };

    struct NumericChoice {
        int value {};
        juce::String text;
    };

    struct ToggleRow {
        juce::String identifier;
        juce::String text;
        bool enabled {};
    };

    struct State {
        Context context;
        juce::StringArray types;
        juce::StringArray outputs;
        std::vector<NumericChoice> rates;
        std::vector<NumericChoice> buffers;
        std::vector<ToggleRow> channels;
        std::vector<ToggleRow> midi;
        int selectedRate {};
        int selectedBuffer {};
        bool backendAvailable {};
        bool separateOutputs {};
        bool currentDevice {};
        bool testAvailable {};
        bool controlPanel {};
        bool bluetooth {};
        bool outputRunning {};
    };

    struct Result {
        bool accepted {};
        juce::String error;
        bool noOp {};
    };

    using Current = std::function<bool()>;
    using Notice = std::function<void(const juce::String&)>;

    CycleAudioDeviceOptions(AudioHub& hub, CycleAudioPlayback& playback, Notice changed);
    ~CycleAudioDeviceOptions() override;
    CycleAudioDeviceOptions(const CycleAudioDeviceOptions&) = delete;
    CycleAudioDeviceOptions& operator=(const CycleAudioDeviceOptions&) = delete;

    static constexpr SelectorFacts standaloneSelectorFacts() { return {}; }
    void observe();
    State state() const;
    void scanCurrentType();
    Result selectType(const Context& opening, const juce::String& name, Current current);
    Result selectOutput(const Context& opening, const juce::String& name, Current current);
    Result selectRate(const Context& opening, int rate, Current current);
    Result selectBuffer(const Context& opening, int size, Current current);
    Result toggleOutput(const Context& opening, int row, Current current);
    Result toggleMidi(const Context& opening, const juce::String& identifier, Current current);
    Result test(const Context& opening);
    Result controlPanel(const Context& opening, Current current);
    Result reset(const Context& opening, Current current);
    Result bluetooth(Current current);

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    bool currentType(const Context& opening) const;
    bool currentDevice(const Context& opening) const;
    Result restartDevice(const Context& opening, Current current);
    Result finishSetup(const juce::String& error, const Current& current);

    AudioHub& m_hub;
    CycleAudioPlayback& m_playback;
    juce::AudioDeviceManager* m_manager {};
    std::shared_ptr<bool> m_alive { std::make_shared<bool>(true) };
    Notice m_changed;
};
