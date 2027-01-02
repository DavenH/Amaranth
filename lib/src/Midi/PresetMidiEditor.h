#pragma once

#include <JuceHeader.h>

#include <optional>
#include <set>
#include <vector>

#include "Midi/CanvasChromePalette.h"
#include "Midi/Sequence.h"
#include "Midi/MidiEditHistory.h"
#include "Midi/MidiPatternMiniMap.h"
#include "Midi/VectorKey.h"

namespace Amaranth {

struct MidiEditorPalette {
    enum class DividerStyle { Panel, Lane };
    static constexpr int dividerHeight = 8;
    void paintDivider(juce::Graphics&, juce::Rectangle<int> strip, int centreX, DividerStyle, bool active) const;

    juce::Colour divider = CanvasChromePalette::insetBackground;
    juce::Colour dividerGrip = CanvasChromePalette::strongBorder;
    juce::Colour canvasBackground = CanvasChromePalette::canvasBackground;
    juce::Colour dockSurface = CanvasChromePalette::dockSurface;
    juce::Colour raisedSurface = CanvasChromePalette::raisedSurface;
    juce::Colour restingControlSurface = CanvasChromePalette::restingControlSurface;
    juce::Colour text = CanvasChromePalette::text;
    juce::Colour mutedText = CanvasChromePalette::mutedText;
    juce::Colour focus = CanvasChromePalette::focus;
    VectorKeyPalette rollKeys = VectorKeyPalette::Silver;
    juce::Colour bendGrip { 0xff68cfca };
    juce::Colour patternAutomation = CanvasChromePalette::patternAutomation;
    juce::Colour navigationAccent = CanvasChromePalette::navigationAccent;
    juce::Colour grid = juce::Colours::white;
    std::optional<std::array<juce::Colour, 12>> pitches;
};

struct PianoRollNote {
    static constexpr float minimumLabelHeight = 8.45f;
    juce::Rectangle<float> bounds;

    void fill(juce::Graphics&, juce::Colour) const;
    void paintEdge(juce::Graphics&, const MidiEditorPalette&) const;
    void outline(juce::Graphics&, juce::Colour, float thickness) const;
    void paintPitchLabel(juce::Graphics&, int pitch, juce::Colour ink) const;
};

struct PianoRollGrid {
    static constexpr int keyboardWidth = 80;
    static constexpr double maximumRowHeight = 22.;
    juce::Rectangle<float> grid;
    juce::Range<int> pitches;

    juce::Rectangle<float> pitchRow(int pitch) const;
    void paint(juce::Graphics&, const MidiEditorPalette&, const VectorKeyPainter&, int auditionPitch = -1) const;

private:
    void paintKeyboard(juce::Graphics&, const MidiEditorPalette&, const VectorKeyPainter&, int auditionPitch) const;
};

class PresetMidiEditor final :
        public juce::Component
    ,   public juce::SettableTooltipClient
    ,   private juce::Timer
    ,   private juce::ScrollBar::Listener {
public:
    using ChangeCallback = std::function<void(PresetMidiSequence)>;
    using AuditionCallback = std::function<void(int, int, bool)>;
    using SeekCallback = std::function<void(double)>;
    using PlaybackTimeCallback = std::function<std::optional<double>()>;

    PresetMidiEditor(PresetMidiSequence phrase, ChangeCallback callback,
            std::function<void()> togglePlayback = {},
            AuditionCallback audition = {},
            PlaybackTimeCallback playbackTime = {},
            std::vector<int> mappedControllers = {},
            SeekCallback seek = {}, double initialPlaybackPosition = 0.0,
            bool fixedLength = false);
    void restoreNoteTools(const PresetMidiEditor& prior);
    std::function<void(size_t, juce::Range<double>, const std::vector<PresetMidiControl>&)> onPasteControls;
    void setVoiceTargets(std::map<int, juce::String>);
    ~PresetMidiEditor() override;

    juce::String getTooltip() override;
    juce::Rectangle<int> tooltipBounds() const { return tipBounds; }
    juce::Rectangle<float> noteGrid() const;
    juce::Rectangle<float> pitchRow(int pitch) const;
    juce::Rectangle<float> velocityGrid() const;
    juce::Rectangle<float> controlGrid() const;
    juce::Rectangle<float> controlGrid(int controller) const;
    juce::Rectangle<float> miniMap() const;
    juce::Rectangle<float> playbackRuler() const;
    const std::vector<int>& controllerLanes() const { return controllers; }

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseWheelMove(const juce::MouseEvent& event,
            const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify(const juce::MouseEvent&, float factor) override;
    void zoom(double factor, double anchor = 0.5);
    bool keyPressed(const juce::KeyPress& key) override;

    const PresetMidiSequence* noteClipboard = nullptr;
    PresetMidiSequence copyNotes() const;
    bool pasteNotes(const PresetMidiSequence& notes, double startSeconds);
    struct ControlRegion {
        int controller;
        juce::Range<double> seconds;
        size_t first, count;
        std::optional<PresetMidiControl> before, after;
    };

    const std::set<int>& controlSelection() const { return boxedControls; }
    void setLaneVisibility(bool velocity, bool controllersVisible);
    void setPlaybackPosition(double seconds);
    void setAutomationLimit(double seconds);
    void setControlRegions(std::vector<PresetMidiControl> points, std::vector<ControlRegion> regions,
            int singleController);
    std::function<juce::String(const juce::String& eventId)> noteTooltip;
    std::function<juce::String(int)> controlLabel;
    std::function<void(int, const PresetMidiControl*)> onControlEdit;
    std::function<void(const std::set<int>&)> onRemoveControls;
    std::function<void(size_t, int, const ControlBend&)> onCurveEdit;
    std::function<const std::vector<PresetMidiControl>&()> recordingPreview;
    void clearEvents();
    void setSnapEnabled(bool enabled);
    void setPalette(const MidiEditorPalette& colours);
    void setNoteColour(juce::Colour colour);
    struct ViewState {
        double steps, offsetSteps, rowHeight;
        int centre;
    };
    ViewState viewState() const { return { viewSteps, timeOffsetSteps, pitchRowHeight, pitchCentre }; }
    void restoreView(ViewState state);
    void panTo(double startSeconds, int firstPitch);
    juce::Range<double> visibleTime() const;
    juce::Range<int> visiblePitchRange() const;
    juce::Range<int> overviewPitches() const;
    std::function<void()> onViewChange;
    void setSaveRequest(std::function<void()> callback);
    std::function<bool()> isVerticalPinch;
    std::function<void()> onSaveRequest;
    std::function<void()> onCloseRequest;

private:
    friend class NoteTools;
    friend class ExpressionLane;
    std::unique_ptr<class NoteTools> tools;
    juce::Rectangle<int> tipBounds;
    juce::String hoveredEvent;
    juce::uint32 noteHoverStart = 0;
    void hoverNote(int index, juce::Point<float> point);

    class SnapToggle final : public juce::ToggleButton {
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
    };

    const bool fixedClip;
    int visiblePitches;
    MidiEditorPalette palette;
    VectorKeyPainter keyPainter;
    juce::Colour noteColour;
    juce::Colour noteTint(int pitch) const;
    static constexpr int laneGap = 4;
    static constexpr int controllerHeight = 76;
    static constexpr int controllerStride = controllerHeight + laneGap;

    int lowestPitch() const;
    int velocityHeight() const;
    void viewChanged();
    void panToSteps(double steps, int firstPitch);
    int pitchSpan(double height) const;
    void updatePitchRange();
    void zoomAt(const juce::MouseEvent&, double factor, bool vertical);
    void zoomPitch(double factor, float y);
    void timerCallback() override;
    void scrollBarMoved(juce::ScrollBar*, double) override;
    juce::Rectangle<float> automationBounds() const;

    void paintNoteGrid(juce::Graphics& graphics) const;
    void paintNotes(juce::Graphics& graphics) const;
    void paintVelocity(juce::Graphics& graphics) const;
    enum class Lane { Velocity, Automation };
    void paintLaneGrid(juce::Graphics& graphics, juce::Rectangle<float> grid, Lane lane) const;
    void paintLaneLabel(juce::Graphics& graphics, juce::Rectangle<float> grid,
            const juce::String& label) const;
    void paintModulation(juce::Graphics& graphics);
    void paintRecording(juce::Graphics& graphics, const std::vector<PresetMidiControl>& points);
    void paintModulationLane(juce::Graphics& graphics, int controller) const;
    void paintMiniMap(juce::Graphics& graphics) const;
    void paintPlaybackCursor(juce::Graphics& graphics) const;
    int pitchAt(float y) const;
    double timeAt(float x) const;
    double rawTimeAt(float x) const;
    double noteTimeAt(float x) const;
    float xForTime(double time) const;
    double visibleDuration() const;
    double timelineDuration() const;
    double durationLimit() const;
    int firstGridStep() const;
    int lastGridStep() const;
    double gridStep() const;
    double timeOffset() const;
    int maximumTimeOffsetSteps() const;
    int timeOffsetLimit(double endSeconds) const;
    int velocityAt(float y) const;
    void publishControl(int index, bool removed);
    double limitControlTime(int index, double seconds) const;
    struct Vertex {
        const PresetMidiControl* point;
        int index;
    };
    struct Segment {
        size_t region;
        int index;
        juce::Point<double> span;
        ControlBend original;
        bool onGrip;
        juce::Range<double> seconds;
    };
    void paintCurvePoint(juce::Graphics&, juce::Point<float>, bool selected) const;
    void paintCurveGrip(juce::Graphics&, juce::Point<float>, bool hot) const;
    void paintBendGrips(juce::Graphics&, const std::vector<Vertex>& vertices, size_t regionIndex) const;
    std::vector<Vertex> controlVertices(const ControlRegion&) const;
    juce::Point<float> controlPosition(const PresetMidiControl&) const;
    std::optional<Segment> segmentAt(juce::Point<float>) const;
    void updateControlBox(juce::Point<float>);
    void bendSegment(juce::Point<float> position);
    bool adjustSharpness(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel);
    void finishSegment();
    PresetMidiControl& segmentStart();
    void clearControlGesture();
    bool updateControlLayer(juce::Span<const PresetMidiControl> points, juce::Span<const ControlRegion> regions);
    void invalidateControls(juce::Range<double> seconds);
    void invalidateHandle(int index);
    void invalidateMove(int index, double previousTime);
    int controlAt(juce::Point<float> point) const;
    bool resizeZone(int index, float x) const;
    int noteAt(juce::Point<float> point) const;
    int velocityNoteAt(float x) const;
    void scrubPlayback(juce::Point<float> point);
    void seekPlayback(double seconds, bool reveal);
    void revealPlaybackCursor(double seconds);
    double cursorPosition() const;
    void updateDurationRange();
    void extendDurationTo(double endTime);
    double minimumNoteDuration() const;
    double resizedDuration(double start, double duration, float dx) const;
    std::optional<juce::Point<double>> pasteTiming(const PresetMidiSequence&, double start) const;
    bool clipShortcut(const juce::KeyPress& key);
    bool moveSelectedNotes(int semitones, double seconds);
    bool isNoteSelected(int index) const;
    void selectNote(int index);
    void selectAllNotes();
    juce::Rectangle<float> noteBounds(const PresetMidiNote& note) const;
    void updateBoxSelection(juce::Point<float> position);
    void dragSelectedNotes(juce::Point<float> position);
    void audition(int pitch, int velocity);
    void releaseAudition();
    void configureControllers(std::vector<int> mappedControllers);
    int controllerAt(juce::Point<float> point) const;
    void editControl(juce::Point<float> point, int controller);
    void publish(bool fromTool = false);

    PresetMidiSequence sequence;
    MidiEditHistory history;
    ChangeCallback onChange;
    std::function<void()> onTogglePlayback;
    AuditionCallback onAudition;
    PlaybackTimeCallback playbackTime;
    SeekCallback onSeek;
    juce::TextButton clearButton { "Clear" };
    juce::TextButton saveButton { "Save..." };
    SnapToggle snapButton;
    std::vector<int> controllers;
    std::vector<ControlRegion> controlRegions;
    MidiPatternMiniMap::RecordingTrace trace;
    juce::Image controlLayer;
    juce::Range<int> dirtyColumns;
    juce::Image controlDot;
    juce::Image selectedDot;
    float controlScale = 0.f;
    bool automationOnly = false;
    bool showVelocity = true;
    bool showControllers = true;
    juce::Label tempoValue;
    juce::ScrollBar automationScroll { true };
    juce::Range<int> notePitches;
    int pitchCentre { 66 };
    static constexpr double defaultRowHeight = 10.;
    double pitchRowHeight = defaultRowHeight;
    int activeNote { -1 };
    int activeVelocity { -1 };
    int selectedNote { -1 };
    int activeControl { -1 };
    int selectedControl { -1 };
    int hoveredControl { -1 };
    std::optional<Segment> hoveredSegment;
    std::optional<Segment> activeSegment;
    bool bending = false;
    std::optional<juce::Rectangle<float>> controlBox;
    std::set<int> boxedControls;
    int auditionPitch { -1 };
    double timeOffsetSteps {};
    double viewSteps = 64.;
    double automationLimit = 0.;
    double contentEndSeconds {};
    double cursorSeconds {};
    float horizontalWheelRemainder {};
    float verticalWheelRemainder {};
    juce::Point<float> gestureStart;
    PresetMidiNote originalNote;
    std::set<int> selectedNotes;
    std::set<int> selectionBeforeBox;
    std::vector<std::pair<int, PresetMidiNote>> draggedNotes;
    std::optional<juce::Rectangle<float>> selectionBox;
    std::optional<PresetMidiNote> lastEditedNote;
    bool draggingPlayback {};
    bool draggingOverview {};
    bool resizingNote {};
    bool velocitySelected {};
    bool wasPlaybackActive {};
    bool pendingChange {};
};

}
