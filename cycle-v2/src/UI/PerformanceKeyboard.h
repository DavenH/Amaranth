#pragma once

#include <JuceHeader.h>

#include <array>
#include <memory>
#include <vector>

#include <UI/Widgets/AmaranthMidiKeyboard.h>

#include "Graph/PresetPresentation.h"
#include "Runtime/RealtimeMidiEventQueue.h"
#include "UI/PatternPlaybackSchedule.h"
#include "UI/PerformanceWaveformPreview.h"

namespace CycleV2 {

class NodeCanvasViewport;

class PerformanceKeyboard final : public AmaranthMidiKeyboard {
public:
    static constexpr int visibleSemitones = 36;
    static constexpr int whiteKeyCount = visibleSemitones / 12 * 7 + 1;

    PerformanceKeyboard(MidiKeyboardState& state, MidiEventSink& sink);
    ~PerformanceKeyboard() override;

    int baseNote() const { return rangeStart; }
    int heldNote() const { return currentHeldNote; }
    float heldVelocity() const { return currentVelocity; }
    Rectangle<float> noteBounds(int noteNumber) const;
    String noteLabel(int noteNumber) const;

    void setPreviewNoteSelectedCallback(std::function<void(int)> callback) {
        previewNoteSelected = std::move(callback);
    }
    void setPrimaryGestureStartedCallback(std::function<void()> callback) {
        primaryGestureStarted = std::move(callback);
    }
    void shiftOctave(int octaveDelta);
    void revealNote(int midiNote);
    void revealRange(int lowest, int highest);
    void releaseAllNotes();
    void mirrorSequenceNote(int noteNumber, float velocity, bool noteOn);
    bool mouseDownOnKey(int midiNoteNumber, const MouseEvent& event) override;
    void resized() override;

private:
    class StateListener final : public MidiKeyboardState::Listener {
    public:
        explicit StateListener(PerformanceKeyboard& owner) : owner(owner) {}

        void handleNoteOn(
                MidiKeyboardState*,
                int midiChannel,
                int midiNoteNumber,
                float velocity) override;
        void handleNoteOff(
                MidiKeyboardState*,
                int midiChannel,
                int midiNoteNumber,
                float velocity) override;

    private:
        PerformanceKeyboard& owner;
    };

    void handleNoteOn(
            int midiChannel,
            int midiNoteNumber,
            float velocity);
    void handleNoteOff(
            int midiChannel,
            int midiNoteNumber,
            float velocity);
    void setRangeStart(int noteNumber);

    int rangeStart { 48 };
    int currentHeldNote { -1 };
    float currentVelocity {};

    std::function<void(int)> previewNoteSelected;
    std::function<void()> primaryGestureStarted;

    MidiKeyboardState& keyboardState;
    MidiEventSink& eventSink;
    bool mirroringSequenceNote {};
    StateListener stateListener;
};

class PerformanceKeyboardPanel final :
        public Component
    ,   private Timer {
public:
    PerformanceKeyboardPanel(MidiKeyboardState& state, MidiEventSink& sink);

    int baseNote() const { return keyboard.baseNote(); }
    int highestNote() const { return baseNote() + PerformanceKeyboard::visibleSemitones; }
    int heldNote() const { return keyboard.heldNote(); }
    float heldVelocity() const { return keyboard.heldVelocity(); }
    String baseNoteLabel() const { return keyboard.noteLabel(keyboard.baseNote()); }
    String highestNoteLabel() const { return keyboard.noteLabel(highestNote()); }
    Rectangle<float> noteBounds(int noteNumber) const;
    Rectangle<float> octaveDownBounds() const;
    Rectangle<float> octaveUpBounds() const;
    Component& controllerNode() { return controls; }
    const Component& controllerNode() const { return controls; }
    void layoutControllers(const NodeCanvasViewport& viewport, Rectangle<int> area, Rectangle<float> editor);
    std::function<Point<int>(Rectangle<int>, Point<int>)> controllerPosition;
    void resetControllerPosition() { controls.anchor.reset(); }
    const ComboBox& patternPicker() const { return picker; }
    ComboBox& patternPicker() { return picker; }
    bool playingPattern() const { return playing && !noteOnly; }
    void toggleAudition(bool pattern);
    Rectangle<float> modWheelBounds() const;
    Rectangle<float> controllerBounds(int controller) const;
    PerformanceWaveformPreview& waveformPreview() { return waveform; }
    const PerformanceWaveformPreview& waveformPreview() const { return waveform; }
    Rectangle<float> notePlayBounds() const { return noteButton.getBounds().toFloat(); }
    Rectangle<int> presetBounds() const { return selector; }
    Rectangle<float> playBounds() const { return playButton.getBounds().toFloat(); }
    size_t sequenceNoteCount() const {
        return sequence.has_value() ? sequence->notes.size() : 0;
    }
    size_t sequenceControlCount() const {
        return sequence.has_value() ? sequence->controls.size() : 0;
    }

    int modWheelValue() const { return modWheel.value(); }
    int controllerValue(int controller) const;
    const std::vector<int>& mappedControllerNumbers() const { return mappedControllers; }
    int previewNote() const { return selectedPreviewNote; }
    float playbackProgress() const { return progress; }
    double playbackPositionSeconds() const { return playbackPosition; }
    float playbackDurationSeconds() const { return playbackDuration; }
    bool isPlaying() const { return playing; }
    void setSequence(std::optional<PresetMidiSequence> sequence);
    void setMappedControllers(std::vector<int> controllers);
    void setPreviewNote(int midiNote);
    void setPreviewNoteSelectedCallback(std::function<void(int)> callback);
    void setModWheelValueChangedCallback(std::function<void(int)> callback);
    void setModWheelGestureStartedCallback(std::function<void()> callback);
    void setModWheelGestureEndedCallback(std::function<void()> callback);
    void setControllerValueChangedCallback(
            std::function<void(int, int)> callback);
    void setControllerGestureStartedCallback(std::function<void(int)> callback);
    void setControllerGestureEndedCallback(std::function<void(int)> callback);
    void setModWheelValue(int value);
    void reflectControllerValue(int controller, int value);
    void setControllerValueProvider(std::function<int(int)> provider) {
        controllerValueProvider = std::move(provider);
    }
    void setPlaybackDurationSeconds(float seconds);
    bool startPlayback(double nowMilliseconds);
    void seekPlayback(double seconds, double nowMilliseconds);
    void togglePlayback();
    void stopPlayback(bool resetProgress = true);
    void updatePlayback(double nowMilliseconds);
    void releaseAllNotes();
    void paint(Graphics& graphics) override;
    void resized() override;

private:
    class ControllerNode final : public Component {
    public:
        explicit ControllerNode(PerformanceKeyboardPanel& panel) : owner(panel) {}
        void paint(Graphics& graphics) override;
        void resized() override;
        void mouseDown(const MouseEvent& event) override;
        void mouseDrag(const MouseEvent& event) override;
        void mouseDoubleClick(const MouseEvent&) override { anchor.reset(); }
        void layout(const NodeCanvasViewport& viewport, Rectangle<int> area);
        std::optional<Point<float>> anchor;

    private:
        PerformanceKeyboardPanel& owner;
        static constexpr int headerHeight = 22;
        int cellHeight {};
        float dialScale {};
        static constexpr int maxRows = 2;
        int columns() const;
        int rows() const;
        const NodeCanvasViewport* canvas {};
        Rectangle<int> available;
        Point<int> dragOrigin;
        bool moved {};
    };

    class OctaveButton final : public Button {
    public:
        explicit OctaveButton(bool advancesOctave);

        void paintButton(Graphics& graphics, bool highlighted, bool down) override;

    private:
        bool advances;
    };

    class PatternButton final : public TextButton {
    public:
        enum class Action { Note, Pattern };
        explicit PatternButton(Action action);
        void paintButton(Graphics& graphics, bool hovered, bool down) override;

    private:
        Action action;
    };

    class PatternPicker final : public ComboBox {
    public:
        void paint(Graphics& graphics) override;
        void resized() override {} // Leave the native text label unpositioned for the icon-only control.
        String getTooltip() override;
    };

    class ModWheel final : public Slider {
    public:
        explicit ModWheel(int controllerNumber = 1);
        static constexpr int labelHeight = 16;
        void layout(Rectangle<int> bounds, float scale);
        int value() const { return roundToInt(getValue()); }
        int controller() const { return controllerNumber; }
        void setValue(int value, bool sendNotification);
        bool keyPressed(const KeyPress& key) override;
        void mouseDown(const MouseEvent& event) override;
        void paint(Graphics& graphics) override;
        String getTooltip() override;
        std::function<void(int)> onValueChanged;
        std::function<void()> onGestureStarted;
        std::function<void()> onGestureEnded;

    private:
        void valueChanged() override;
        void startedDragging() override;
        void stoppedDragging() override;
        int controllerNumber { 1 };
        float dialScale { 1.f };
    };

    void timerCallback() override;
    void sendModWheelValue();
    void sendControllerValue(int controller, int value);
    void dispatchSequenceEvents(double elapsedSeconds);
    bool scheduleSequenceEvents(double startSeconds, const std::vector<PatternPlaybackEvent>& events);
    bool schedulePlaybackWindow(double elapsedSeconds);
    void rebuildPlaybackEvents(double startSeconds = 0.0);
    double playbackLength() const;
    bool scheduleControlEventsUntil(double elapsedSeconds, double startSeconds);
    bool hasSequenceNotes() const;

    bool playing {};
    bool noteOnly {};
    bool usePatternDuration {};
    int selectedPreviewNote { 48 };
    int playbackNote { -1 };
    float playbackDuration { 1.f };
    float progress {};
    double playbackStartedAtMilliseconds {};
    double playbackPosition {};
    double scheduledLoopStartSeconds {};
    double displayedLoopStartSeconds {};
    double patternLoopDuration {};
    size_t nextPlaybackEvent {};
    std::array<int, 128> activePlaybackNoteCounts {};
    std::optional<PresetMidiSequence> sequence;
    std::vector<PatternPlaybackEvent> playbackEvents;
    std::vector<PatternControlScheduler> controlSchedulers;

    std::vector<int> mappedControllers;

    std::function<void(int)> modWheelValueChanged;
    std::function<int(int)> controllerValueProvider;
    std::function<void()> modWheelGestureStarted;
    std::function<void()> modWheelGestureEnded;
    std::function<void(int, int)> controllerValueChanged;
    std::function<void(int)> controllerGestureStarted;
    std::function<void(int)> controllerGestureEnded;

    MidiKeyboardState& keyboardState;
    MidiEventSink& eventSink;
    PerformanceKeyboard keyboard;
    Rectangle<int> selector;
    PerformanceWaveformPreview waveform;
    OctaveButton octaveDown { false };
    OctaveButton octaveUp { true };
    ControllerNode controls { *this };
    PatternPicker picker;
    Component controllerStrip;
    Viewport controllerViewport;
    ModWheel modWheel;
    std::vector<std::unique_ptr<ModWheel>> extraWheels;
    PatternButton playButton { PatternButton::Action::Pattern };
    PatternButton noteButton { PatternButton::Action::Note };
};

}
