#pragma once

#include "Commands/Session.h"
#include "Project/ClipPlacement.h"
#include "UI/AutomationRecorder.h"
#include "UI/Icons.h"
#include "UI/Palette.h"
#include "UI/Trackpad.h"
#include "UI/XYRecorder.h"
#include "Midi/PresetMidiEditor.h"

namespace Daw {

class SpectrumLane;

class Workspace final :
        public juce::Component
    ,   public juce::SettableTooltipClient
    ,   private juce::Timer
    ,   private juce::AsyncUpdater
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
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

private:
    using Area = juce::Rectangle<int>;
    enum class Mode { Dock, Mixer, Roll };
    enum class Gesture { None, Scrub, Marquee, Move, Duplicate, Left, Right, Split, Gain };

    static juce::Image makeTexture();
    void paintTexture(juce::Graphics&, Area) const;
    void timerCallback() override;
    void updateTransport();
    void handleAsyncUpdate() override;
    juce::var send(juce::var command);
    void simple(const juce::String& op);
    void togglePlay();
    void toggleLoop();
    void bindRoll(Tree clip);
    void simplifyAutomation();
    void refreshAutomation(bool force);
    void editControl(int index, const Amaranth::PresetMidiControl* point);
    void removeControls(const std::set<int>& indices);
    void bendControl(size_t source, int index, double curve);
    juce::AlertWindow* prompt(const juce::String& title, const juce::String& body);
    void showReport(const juce::String& title, const juce::String& body);
    void notice(const juce::String& text);
    void choose(const juce::String& operation);
    void menu(juce::PopupMenu& items, juce::Point<int> at);
    void zoomTimeline(double factor, double anchor);
    void remember(const juce::File& file);
    void save();
    void newProjectPrompt();
    void stepTrack(int direction);
    void clipboardAction(int key);
    void shortcuts();
    juce::PopupMenu automationMenu(Tree track, double start, double length);
    void automate(Tree track, Area button);
    Area mixerControlAt(juce::Point<int> point, juce::String& hint, juce::MouseCursor& cursor) const;
    void insertClip(Tree track, int controller, double start, double length);
    void trackMenu(Tree track, juce::Point<int> at);
    void pluginMenu(Tree track, bool effect, juce::Point<int> at);
    void duplicateClip(const juce::String& id);
    void clipMenu(Tree clip, juce::Point<int> at);
    void renderOptions();
    void showActivity();
    void paintTimeline(juce::Graphics&);
    void paintTrack(juce::Graphics&, int index, Area row);
    void paintClip(juce::Graphics&, Tree clip, Area bounds, bool selected);
    void paintAutomationPreview(juce::Graphics&, Tree clip, Area bounds);
    void paintMixer(juce::Graphics&);
    void paintStrip(juce::Graphics&, Tree track, Area bounds);
    void meter(juce::Graphics&, Tree track, Area bounds, const juce::FillType& fill);
    void mixerDown(const juce::MouseEvent&);
    void dragGain(const juce::MouseEvent&);
    void trackDown(int index, Area row, const juce::MouseEvent&);
    void scrub(int x);
    void finishDrag();
    void updateMarquee(const juce::MouseEvent&);
    void selectPrimary(Tree clip);
    void moveSelection(double delta, bool duplicate = false);
    double snapDrag(const juce::MouseEvent&) const;
    void setMix(Tree track, const juce::String& key, juce::var value);
    void layoutMixer();
    juce::Colour colour(Tree track) const;
    Tree selectedTrack() const;
    Area spectrumBounds(int index) const;
    Area clipRow(int index) const;
    void updateSpectra();
    Area trackBounds(int index) const;
    Area clipBounds(Tree clip, Area row) const;
    double beatAt(int x) const;
    int xAt(double beat) const;
    void layoutTimeline();
    int rowAt(int y) const;
    bool snapshot(const juce::File& path);

    Session& session;
    juce::File activeFile;
    juce::RecentlyOpenedFilesList recent;
    const juce::File recentFile;
    Phrase copiedNotes;
    Tree copiedClip;
    Mode mode = Mode::Dock;
    Gesture gesture = Gesture::None;
    juce::String currentTrack;
    juce::String boundId;
    juce::String message;
    juce::String job;
    juce::String scan;
    juce::StringArray activity;
    juce::uint32 expires = 0;
    double displayBeat = 0.;
    double firstBeat = 0;
    double span = 96;
    double dragValue = 0;
    double original = 0;
    double boundTempo = 0;
    double boundLength = 0;
    double boundOffset = 0;
    int firstRow = 0;
    int firstStrip = 0;
    float rowWheel = 0.f;
    float stripWheel = 0.f;
    int insertOffset = 0;
    int insertRows = 0;
    double gainPerPixel = 0.;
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
    std::vector<std::pair<size_t, int>> owners;
    Area timeline, detail, mixer, rail, divider, controlHover;
    std::vector<Tree> tracks;
    struct Lane {
        Tree track;
        int controller;
        double end = 0.;
        int top = 0;
        int height = 0;
    };
    std::vector<Lane> rows;
    static constexpr int spectrumHeight = 72;
    struct Spectrum {
        int index = -1;
        std::shared_ptr<SpectrumLane> view;
    };
    std::map<juce::String, Spectrum> spectra;
    Area nextClipBounds(int index) const;
    int lastFirstRow = 0;
    std::vector<std::pair<Tree, Area>> strips;
    struct Preview {
        void refresh(Tree clip, double bpm);

        Phrase phrase;
        juce::var events;
        double offset = 0.;
        double length = 0.;
        juce::Image automationImage;
        Area imageBounds;
        Area dirtyArea;
    };

    std::map<juce::String, Preview> previews;
    std::unique_ptr<juce::FileChooser> chooser;
    const juce::Image texture { makeTexture() };
    IconButton xy { Icon::XY };
    XYRecorder pad { session, texture };
    AutomationRecorder recorder { session };
    Amaranth::MidiPatternMiniMap::RecordingTrace trace;
    std::unique_ptr<Amaranth::PresetMidiEditor> roll;
    Amaranth::PresetMidiEditor idleRoll { {}, {}, {}, {}, {}, {}, {}, 0., true };
    juce::TooltipWindow tooltips { this, 450 };
    juce::TextButton project, agent { "Agent activity" }, render { "Render" }, add { "+ Track" };
    IconButton simplify { Icon::Simplify };
    IconButton clear { Icon::Clear }, snap { Icon::Snap };
    IconButton previousStrip { Icon::Previous }, nextStrip { Icon::Next };
    IconButton velocity { Icon::Velocity }, controllers { Icon::Controllers };
    IconButton undo { Icon::Undo }, redo { Icon::Redo }, home { Icon::Home },
            play { Icon::Play }, stop { Icon::Stop }, loop { Icon::Loop },
            expand { Icon::Mixer }, focus { Icon::Expand },
            zoomIn { Icon::ZoomIn }, zoomOut { Icon::ZoomOut },
            rollIn { Icon::ZoomIn }, rollOut { Icon::ZoomOut };
    juce::Label tempo;
    juce::LookAndFeel_V4 style;
    static constexpr int header = 44;
    static constexpr int left = 184;
    static constexpr int ruler = 30;
    static constexpr int bar = ruler;
    static constexpr int stripWidth = 76;
    static constexpr int mixerTracks = 3;
    std::array<std::array<float, 2>, mixerTracks + 1> meterPeaks {};
    static constexpr double defaultSplit = 0.41;
    static constexpr int splitHeight = 8;
    static constexpr int minTracks = 218;
    static constexpr int minRoll = 268;
    static constexpr double newClipLength = 16.;
};

}
