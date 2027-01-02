#pragma once

#include <optional>

#include "Commands/Session.h"
#include "Project/ClipPlacement.h"
#include "UI/ClipEditor.h"
#include "UI/AutomationRecorder.h"
#include "UI/Icons.h"
#include "UI/Palette.h"
#include "UI/Trackpad.h"
#include "UI/StepEditor.h"
#include "UI/XYRecorder.h"
#include "Midi/PresetMidiEditor.h"

namespace Daw {

class ConnectionPanel;
class NoteReview;
class SampleBrowser;
class SpectrumLane;

class Workspace final :
        public juce::Component
    ,   public juce::SettableTooltipClient
    ,   private juce::Timer
    ,   private juce::AsyncUpdater
    ,   public juce::DragAndDropContainer
    ,   public juce::DragAndDropTarget
    ,   public juce::FileDragAndDropTarget {
public:
    explicit Workspace(Session& owner, juce::File recentStore = {});
    juce::PopupMenu fileMenu();
    void logEdit(const juce::String& entry);
    void confirmDiscard(std::function<void()> proceed);
    ~Workspace() override;

    PinchAxis pinchAxis;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseMagnify(const juce::MouseEvent&, float factor) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    bool shouldDropFilesWhenDraggedExternally(const SourceDetails&, juce::StringArray&, bool&) override;
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragMove(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

private:
    using Area = juce::Rectangle<int>;
    enum class Mode { Dock, Mixer, Roll };
    enum class Gesture { None, Scrub, Loop, PanRoll, Marquee, Move, Duplicate, Left, Right, Split, Gain, Effect, Bypass, Connect };

    Theme palette;
    void applyTheme(bool light);
    void updateHover(Area target, const juce::String& hint);
    void paintBrand(juce::Graphics&) const;
    static juce::Image makeTexture();
    void paintTexture(juce::Graphics&, Area) const;
    void timerCallback() override;
    void updateTransport();
    void updatePlaybackSettings(bool lanesChanged = false);
    void refreshAuditionClips(Tree score);
    void updatePlayhead(OutputClock::Position position);
    void startDisplay();
    void displayFrame(double seconds);
    void handleAsyncUpdate() override;
    juce::var send(juce::var command);
    void simple(const juce::String& op);
    void configurePitch();
    void commitPitch();
    void togglePlay();
    void toggleLoop();
    void loopClip(Tree clip);
    void bindRoll(Tree clip);
    void createStepsTrack();
    void revealLastTrack();
    void toggleSteps(Tree track);
    void repaintRollPreview();
    struct RollMap {
        Area bounds;
        juce::Range<int> pitches;
        double duration;
        Area viewport(const Amaranth::PresetMidiEditor& editor) const;
        double seconds(float pixels) const { return pixels * duration / bounds.getWidth(); }
        double rows(float pixels) const { return pixels * (double) pitches.getLength() / bounds.getHeight(); }
    };
    std::optional<RollMap> rollMapAt(int index, const juce::MouseEvent& event) const;
    void beginRollPan(RollMap map, const juce::MouseEvent& event);
    void panRoll(double seconds, int firstPitch);
    void audioSettings();
    void simplifyAutomation();
    void refreshLanes(Tree root);
    void refreshAutomation(bool force);
    void editControl(int index, const Amaranth::PresetMidiControl* point);
    void pasteControls(size_t index, juce::Range<double>, const std::vector<Amaranth::PresetMidiControl>&);
    void removeControls(const std::set<int>& indices);
    void bendControl(size_t source, int index, const Amaranth::ControlBend& bend);
    juce::AlertWindow* prompt(const juce::String& title, const juce::String& body);
    void showReport(const juce::String& title, const juce::String& body);
    void notice(const juce::String& text);
    void scanPlugins(const juce::String& path = {});
    void choose(const juce::String& operation, std::function<void()> afterSave = {});
    void menu(juce::PopupMenu& items, juce::Point<int> at);
    void zoomTimeline(double factor, double anchor);
    void remember(const juce::File& file);
    void save(std::function<void()> afterSave = {});
    void saveTo(const juce::File& file, const std::function<void()>& afterSave);
    void confirmClear();
    void updateProjectTitle();
    void openHistory();
    void toggleEditHistory();
    void refreshEditHistory();
    juce::var savedVersions;
    int versionListRevision = -1;
    void layoutEdits(Area cells, int transportLeft);
    void showReview(std::unique_ptr<NoteReview>);
    juce::PopupMenu versionMenu();
    void promptVersion(juce::var command, const juce::String& title, const juce::String& body = {});
    void listenToHistory(const juce::var& point, std::function<void(juce::String)> ready);
    void compareNotes(const juce::String& id, const juce::String& name, const juce::String& branch);
    std::unique_ptr<NoteReview> review;
    bool showingDirty = false;
    void newProjectPrompt();
    bool rollShortcut(const juce::KeyPress& key, bool focused, bool expanded);
    bool arrangementNavigation(const juce::KeyPress& key);
    void seekTimeline(double beat);
    void stepTrack(int direction);
    void clipboardAction(int key, bool editing);
    void shortcuts();
    juce::PopupMenu automationMenu(Tree track, double start, double length);
    juce::PopupMenu pluginAutomationMenu(Tree track, Tree slot, double start, double length);
    juce::PopupMenu automationAtSelection(Tree target);
    void automate(Tree track, Area button);
    Area mixerControlAt(juce::Point<int> point, bool reverse, juce::String& hint, juce::MouseCursor& cursor) const;
    void insertClip(Tree track, int controller, double start, double length, juce::var command = object({}));
    void addRoutingMenu(juce::PopupMenu& items, Tree track);
    void trackMenu(Tree track, juce::Point<int> at);
    void addRelinkMenu(juce::PopupMenu& items, Tree slot);
    friend class ConnectionPanel;
    void openEffect(Tree slot);
    void pickSource(Tree slot, juce::Point<int> at);
    void addConnections(juce::PopupMenu&, Tree track, int index);
    void connectChannel(Tree track, juce::String kind, Tree peer, int lane, Tree slot, int index);
    juce::PopupMenu sourceMenu(Tree track, juce::String kind, Tree slot, int index);
    void finishConnection(juce::Point<int>);
    void paintConnection(juce::Graphics&);
    void pluginMenu(Tree track, bool effect, juce::Point<int> at, int insert = -1);
    void duplicateClip(const juce::String& id);
    void clipMenu(Tree clip, juce::Point<int> at);
    void renderOptions();
    void showActivity();
    void paintTimeline(juce::Graphics&);
    void paintTrack(juce::Graphics&, int index, Area row);
    void paintClip(juce::Graphics&, Tree clip, Area bounds, bool selected);
    void paintAutomationGrid(juce::Graphics&, Area visible) const;
    void paintAutomationPreview(juce::Graphics&, Tree clip, Area bounds, juce::Colour tint);
    struct MixRow {
        Tree track;
        Area bounds;
        std::vector<Tree> slots;
        std::vector<int> labelWidths;
        float peak = 0.f;

        int firstEmpty(int requested) const {
            const int first = offset(requested);
            for (int i = first; i < first + effectSlotCount; ++i) {
                if (!slots[i].isValid()) {
                    return i;
                }
            }
            return -1;
        }

        int offset(int requested) const {
            return juce::jmin(requested, (int) slots.size() - effectSlotCount);
        }
    };
    juce::PopupMenu effectMenu(Tree slot);
    const MixRow* mixRowAt(juce::Point<int>) const;
    void paintStrip(juce::Graphics&, const MixRow&);
    void paintController(juce::Graphics&, int index);
    void paintMaster(juce::Graphics&);
    SignalMode signalMode(const juce::String& id) const;
    void selectSignal(int index, SignalMode mode);
    void finishEffect(const juce::MouseEvent&);
    int destination(juce::Point<int>) const;
    void updateMixer();
    bool mixerDown(const juce::MouseEvent&);
    void dragGain(const juce::MouseEvent&);
    void trackDown(int index, Area row, const juce::MouseEvent&);
    void trimToLastNote(Tree clip);
    void paintRuler(juce::Graphics& g);
    Area loopStrip() const;
    std::optional<double> oppositeLoopEdge(int x) const;
    double gridStep() const;
    double snapBeat(double beat, bool free) const;
    void rulerDown(const juce::MouseEvent&);
    void dragLoop(const juce::MouseEvent&);
    void commitLoop();
    void scrub(int x);
    void finishDrag();
    void updateMarquee(const juce::MouseEvent&);
    void selectPrimary(Tree clip);
    void moveSelection(double delta, bool duplicate = false);
    static juce::Range<double> availableClipRange(Tree placement);
    double snapDrag(const juce::MouseEvent&) const;
    void setMix(Tree track, const juce::String& key, juce::var value);
    void layoutMixer();
    juce::Colour colour(Tree track) const;
    Tree selectedTrack() const;
    Area signalBounds(int index) const;
    Area clipRow(int index) const;
    void updateSignals();
    Area trackViewport() const { return timeline.withTop(masterLane.getBottom()); }
    Area trackBounds(int index) const;
    Area clipBounds(Tree clip, Area row) const;
    double beatAt(int x) const;
    int laneStart() const { return mixer.getRight(); }
    int xAt(double beat) const;
    float playheadX(double beat) const;
    void layoutTimeline();
    void layoutTrackButtons();
    int rowAt(int y) const;
    bool snapshot(const juce::File& path);

    void prepareBrowser();
    void toggleSamples();
    void chooseKitSample(int row);
    void closeKitBrowser();
    void useKitSample(const juce::File& file, juce::Range<int> region);
    Tree sampleTrack;
    int sampleLane = -1;
    void audioDrop(const juce::File& file, int x, int y, juce::Range<int> range = {});
    Area sampleTarget;
    AudioPreview waveforms;
    Session& session;
    ClipEditor audioEditor { session, waveforms };
    juce::File activeFile;
    juce::RecentlyOpenedFilesList recent;
    const juce::File recentFile;
    inline static Phrase copiedNotes;
    Tree copiedClip;
    Mode mode = Mode::Dock;
    juce::Point<int> connectionPoint;
    Gesture gesture = Gesture::None;
    juce::String currentTrack;
    juce::String boundId;
    juce::String message;
    juce::String helperFailure;
    juce::String buildWarning;
    int buildCheck = 0;
    juce::String job;
    juce::String scan;
    juce::StringArray activity;
    juce::uint32 expires = 0;
    OutputClock::Position displayPosition;
    double lastDisplayTime = 0.;
    juce::VBlankAttachment display;
    juce::uint32 lastFrameMs = 0;
    double firstBeat = 0;
    double span = 96;
    double dragValue = 0;
    double original = 0;
    double loopAnchor = 0;
    juce::Range<double> loopPreview;
    double boundTempo = 0;
    double boundLength = 0;
    double boundOffset = 0;
    int firstRow = 0;
    int effectTarget = -1;
    std::optional<int> effectDelta;
    float rowWheel = 0.f;
    float stripWheel = 0.f;
    int insertOffset = 0;
    int maxOffset = 0;
    double splitRatio = defaultSplit;
    juce::var options;
    ClipSelection selection;
    ClipSelection beforeMarquee;
    ClipPlacement placement;
    Area marquee;
    Tree marqueePrimary;
    Tree dragging;
    Tree displayedProject;
    Tree boundClip;
    juce::var boundNotes;
    struct Source {
        Tree clip;
        juce::var events;
        juce::Range<double> beats;
        double origin;
        int precedingIndex = -1;

        bool operator==(const Source& other) const {
            return clip == other.clip && events.getArray() == other.events.getArray()
                    && beats == other.beats && origin == other.origin;
        }
    };
    std::vector<Source> automation;
    bool showAutomation = false;
    bool editEmptyModulation = false;
    std::vector<std::pair<size_t, int>> owners;
    Area masterLane;
    Area timeline, detail, mixer, rail, divider, controlHover;
    std::vector<Tree> tracks;
    struct Lane {
        Lane(Tree owner, int cc) : track(owner), controller(cc) {}

        Tree track;
        Tree sounding;
        int controller;
        double end = 0.;
        int top = 0;
        int height = 0;
        std::vector<Source> sources;
        double tempo = 0.;
        std::optional<AutomationLane> values;
        juce::String parameterLabel;
        int value = -1;
    };
    std::vector<Lane> rows;
    int signalHeight = 72;
    struct Signal {
        SignalMode mode = SignalMode::Waveform;
        int index = -1;
        std::shared_ptr<SpectrumLane> view;
    };
    std::map<juce::String, Signal> signals;
    Area nextClipBounds(int index) const;
    int lastFirstRow = 0;
    std::vector<MixRow> strips;
    struct Preview {
        void refresh(Tree clip, double bpm);

        Phrase phrase;
        std::optional<Amaranth::PresetMidiEditor::ViewState> rollView;
        juce::var events;
        double offset = 0.;
        double length = 0.;
        juce::Image automationImage;
        juce::Colour automationTint;
        Area imageBounds;
        float imageScale = 1.f;
        juce::Range<int> dirtyColumns;
    };

    std::map<juce::String, Preview> previews;
    Tree auditionScore;
    std::map<juce::String, Preview> auditionPreviews;
    std::unique_ptr<juce::FileChooser> chooser;
    const juce::Image texture { makeTexture() };
    bool boundSteps = false;
    StepEditor steps { palette, texture, waveforms };
    IconButton stepMode { Icon::Steps };
    struct TrackButton final : juce::TextButton {
        TrackButton(const juce::String& label, const Theme& theme);
        void paintButton(juce::Graphics&, bool over, bool down) override;
        const Theme& palette;
    };
    TrackButton addPlugin { "Plugin", palette }, addSteps { "Steps", palette };
    IconButton xy { Icon::XY };
    XYRecorder pad { session, texture };
    AutomationRecorder recorder { session };
    Amaranth::MidiPatternMiniMap::RecordingTrace trace;
    RollMap panMap {};
    double panStart = 0.;
    int panPitch = 0;
    std::optional<double> lastPitchHeight;
    std::unique_ptr<Amaranth::PresetMidiEditor> roll;
    Amaranth::PresetMidiEditor idleRoll { {}, {}, {}, {}, {}, {}, {}, 0., true };
    struct Style final : juce::LookAndFeel_V4 {
        explicit Style(Workspace& workspace) : owner(workspace) {}
        Workspace& owner;
        void drawLabel(juce::Graphics&, juce::Label&) override;
        void drawPopupMenuItemWithOptions(juce::Graphics&, const Area&, bool highlighted,
                const juce::PopupMenu::Item&, const juce::PopupMenu::Options&) override;
        Area getTooltipBounds(const juce::String&, juce::Point<int>, Area) override;
        void drawTooltip(juce::Graphics&, const juce::String&, int width, int height) override;

        const juce::Font tipFont { juce::FontOptions("Helvetica Neue", 16.f, juce::Font::plain) };
    };
    Style style { *this };
    juce::TooltipWindow tooltips { this, 0 };
    juce::TextButton project, variation, agent { "Agent activity" }, render { "Render" };
    juce::TextButton samples { "Samples" };
    std::unique_ptr<SampleBrowser> browser;
    std::unique_ptr<ConnectionPanel> connections;
    IconButton routing { Icon::Connections };
    IconButton simplify { Icon::Simplify };
    IconButton clear { Icon::Clear }, snap { Icon::Snap };
    IconButton velocity { Icon::Velocity }, controllers { Icon::Controllers };
    IconButton editHistory { Icon::History };
    IconButton undo { Icon::Undo }, redo { Icon::Redo }, home { Icon::Home },
            play { Icon::Play }, stop { Icon::Stop }, loop { Icon::Loop },
            expand { Icon::Mixer }, focus { Icon::Expand },
            zoomIn { Icon::ZoomIn }, zoomOut { Icon::ZoomOut },
            rollIn { Icon::ZoomIn }, rollOut { Icon::ZoomOut };
    struct PitchSlider final : juce::Slider {
        explicit PitchSlider(const Theme& theme) : palette(theme) {}
        void paint(juce::Graphics&) override;
        const Theme& palette;
    };
    PitchSlider pitchSlider { palette };
    juce::TextEditor tempo { "Tempo" };
    juce::String displayedTempo;
    static constexpr int header = 44;
    static constexpr int clockWidth = 262;
    static constexpr int ruler = 30;
    static constexpr int compactHeaderWidth = 336;
    static constexpr int masterHeight = 60;
    static constexpr int minExpandedWidth = 620;
    static constexpr double defaultSplit = 0.41;
    static constexpr int splitHeight = Theme::dividerHeight;
    static constexpr int minTracks = 218;
    static constexpr int minRoll = 268;
    static constexpr double newClipLength = 16.;
};

}
