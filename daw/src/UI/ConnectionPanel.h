#pragma once

#include "Project/Connection.h"
#include "Playback/ChannelLink.h"
#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {

class Workspace;

class ConnectionPanel final :
        public juce::Component
    ,   private juce::Timer {
public:
    explicit ConnectionPanel(Workspace& owner);
    void open(Tree effect = {});
    void refresh();
    void constrain();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    using Box = juce::Rectangle<int>;
    using Control = Connection::Control;

    struct Dial final : juce::Slider {
        Dial();
        Control control = Connection::amount;
        const Theme* theme = nullptr;
        juce::Colour tint;
        double syncTempo = 0;
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;
    };

    void setupDial(Dial&, Control, int x);
    void beginEdit(Control);
    void preview(double value);
    void commit();
    void set(const juce::Identifier&, juce::var);
    void showAdvanced();
    void showAdd();
    void layoutEditor();
    void layoutList();
    void paintList(juce::Graphics&);
    void paintEditor(juce::Graphics&);
    void paintPlot(juce::Graphics&);
    void timerCallback() override;
    int rowAt(juce::Point<int>) const;

    Workspace& owner;
    const Theme& palette;
    Tree slot, draft;
    Control editing = Connection::amount;
    juce::ComponentDragger dragger;
    bool moving = false;
    bool bending = false;
    int filter = 0;
    int first = 0;
    int hovered = -1;
    static constexpr int page = 6;
    std::vector<Tree> links;
    std::array<Dial, 3> dials;
    std::array<juce::TextButton, 4> filters;
    juce::TextButton close { juce::String::fromUTF8("×") }, source, tap, advanced { "Advanced" }, remove, overview { "Connections" };
    juce::TextButton add { "+ Connection" }, previous { juce::String::fromUTF8("‹") }, next { juce::String::fromUTF8("›") };
    IconButton power { Icon::Power };
    Box plot { 16, 118, 396, 124 };
    std::array<ChannelLink::Reading, 100> history {};
    int cursor = 0;
};

}
