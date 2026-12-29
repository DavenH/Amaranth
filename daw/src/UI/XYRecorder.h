#pragma once

#include "Commands/Session.h"
#include "Project/AutomationLane.h"
#include "UI/Icons.h"
#include "UI/Palette.h"
#include "Midi/MidiPatternMiniMap.h"

namespace Daw {

juce::String controllerLabel(int controller, bool compact = false, Tree track = {});
juce::PopupMenu controllerMenu(std::function<void(int)> choose, int current = -1, int disabled = -1, bool mixOnly = false);

class XYRecorder final : public juce::Component, private juce::Timer {
public:
    explicit XYRecorder(Session& owner, juce::Image wash);
    ~XYRecorder() override;
    void setTheme(const Theme&);
    void bind(Tree track, Tree selection);
    void toggleArm();
    void cancel();
    bool touching() const { return active; }
    std::function<void(juce::String)> notice;

    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    using Area = juce::Rectangle<int>;
    struct Axis {
        AutomationLane lane;
        AutomationTake take;
        Amaranth::MidiPatternMiniMap::RecordingTrace trace;
        juce::TextButton selector;
        Area bounds;
        int value = 0;
    };

    void choose(int axis);
    void reload();
    void timerCallback() override;
    double seconds() const;
    void update(const juce::MouseEvent& event);
    void sample(double time);
    void finish();
    void paintPad(juce::Graphics&);
    void paintCurves(juce::Graphics&);
    void paintLane(juce::Graphics&, int axis);
    juce::Point<float> puck(double time) const;

    Session& session;
    Theme palette;
    const juce::Image texture;
    IconButton arm { Icon::Record };
    Tree project;
    Tree track;
    Tree clip;
    using Mapping = std::array<int, 2>;
    std::map<juce::String, Mapping> mappings;
    Mapping cc { 1, 11 };
    Axis axes[2];
    Area pad;
    Area ruler;
    juce::Image curves;
    juce::Range<double> window;
    juce::Range<double> clipWindow;
    double lastBeat = -1.;
    float imageScale = 1.f;
    double scale = 0.5;
    double lastMotion = 0.;
    juce::uint64 pass = 0;
    int revision = -1;
    bool active = false;
    bool scrubbing = false;
};

}
