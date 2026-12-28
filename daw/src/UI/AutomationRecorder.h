#pragma once

#include "Commands/Session.h"
#include "Project/AutomationTake.h"
#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {

class AutomationRecorder final :
        public juce::Component
    ,   public juce::SettableTooltipClient
    ,   private juce::Timer {
public:
    explicit AutomationRecorder(Session& owner);
    ~AutomationRecorder() override;
    void setTheme(const Theme&);
    void bind(Tree target, Phrase sequence);
    void setPlaybackPosition(double seconds);
    void toggleArm();
    void cancel();
    const AutomationTake::Points& preview() const { return take.points(); }
    std::function<void(juce::String)> notice;

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    bool writing() const { return !take.points().empty(); }
    void timerCallback() override;
    double seconds() const;
    void update(const juce::MouseEvent& event);
    void finish();
    void updateArm();

    Session& session;
    Theme palette;
    IconButton arm { Icon::Record };
    Tree clip;
    juce::String track;
    juce::var original;
    Phrase source;
    AutomationTake take;
    int controller = -1;
    double value = 0.;
    double lastMotion = 0.;
    double start = 0.;
    double offset = 0.;
    juce::uint64 pass = 0;
};

}
