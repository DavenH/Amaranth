#pragma once

#include <set>

#include "UI/HistoryTimeline.h"
#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {

class EditHistory final : public juce::Component {
public:
    using Reader = std::function<juce::var(juce::var)>;
    using Selection = std::function<void(const juce::var&, const juce::var&)>;

    using Audition = std::function<void(const juce::var&, std::function<void(juce::String)>)>;

    struct Target {
        const HistoryTimeline::Point& point;
        const juce::var& score;
        bool first;
        bool current;
    };

    EditHistory(const Theme&, HistoryTimeline, Reader, Selection, Audition = {});
    ~EditHistory() override;
    void refresh(HistoryTimeline);
    juce::String forkDescription() const;
    Target target(bool first) const;
    void selectSide(bool first);
    std::function<void(bool)> markerMoved;
    void bindTravel(juce::Button& undo, juce::Button& redo);
    juce::Rectangle<int> details() const;
    juce::PopupMenu actions();
    std::function<void()> retrieveNotes;
    std::function<void()> auditionChanged;
    bool auditionEnabled() const { return headphones.getToggleState(); }
    void paintSubject(juce::Graphics&, const juce::String&) const;
    std::function<void(Target, bool branch)> usePoint;
    void stopListening();
    bool listening() const { return headphones.getToggleState() && !loading; }
    bool listeningBefore() const { return hearBefore; }
    void resized() override;
    void paint(juce::Graphics&) override;
    void lookAndFeelChanged() override;
    bool keyPressed(const juce::KeyPress&) override;
    juce::Rectangle<int> hoverBounds() const;

private:
    using Position = juce::Point<int>;
    struct TreeView final : juce::Component, juce::TooltipClient, private juce::Timer {
        explicit TreeView(EditHistory&);

        void moved() override;
        void timerCallback() override;
        juce::String getTooltip() override;
        void paint(juce::Graphics&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;

        float laneX(int lane) const;
        juce::Colour laneColour(int lane) const;
        int hit(Position) const;
        void setHover(int index);
        void drawRow(juce::Graphics&, int index, juce::Time);
        void drawEdge(juce::Graphics&, int index);
        juce::Rectangle<int> rowBounds(int index) const;
        juce::Rectangle<int> disclosure(int index) const;

        EditHistory& owner;
        int hover = -1;
        Position pointer;
    };

    struct Action final : juce::TextButton {
        Action(const Theme&, juce::String name, Icon);
        void paintButton(juce::Graphics&, bool over, bool down) override;
        juce::String getTooltip() override;
        void describe(const juce::String& name, const juce::String& detail);

        const Theme& palette;
        Icon icon;
        juce::String detail;
    };

    struct Filter final : juce::TextButton {
        Filter(const Theme&, const juce::String&);
        void paintButton(juce::Graphics&, bool over, bool down) override;
        const Theme& palette;
    };

    struct Node {
        int row = -1;
        int parent = -1;
        int lane = 0;
        int next = -1;
        int alternative = -1;
        bool collapsed = false;
    };

    struct Endpoint {
        int index = -1;
        juce::var score;
    };

    void configureControls();
    void positionActions();
    void updateLinks();
    void reset(const juce::String& selection);
    void listen();
    void updateCurrent();
    void layoutTree();
    void filter();
    bool hiddenScore(int index) const;
    bool toggleRun(int index);
    void reveal(int index);
    void choose(int index, bool trackCurrent = false);
    void compare(int a, int b);
    void load(Endpoint&, int index);

    const Theme& palette;
    HistoryTimeline model;
    Reader read;
    Selection selected;
    Audition audition;
    bool hearBefore = false;
    int requested = -1;
    bool loading = false;
    Endpoint before, after;
    std::vector<Node> nodes;
    std::set<juce::String> expanded;
    std::vector<int> visible;
    bool follow = true;
    std::vector<std::vector<int>> rails;
    int railWidth = 0;
    float laneSpacing = 16.f;
    int redoIndex = -1;
    int otherIndex = -1;
    int previousIndex = -1;
    int alternativeIndex = -1;
    TreeView tree { *this };
    juce::Viewport viewport;
    Filter all { palette, "All paths" }, main { palette, "Current path" }, saved { palette, "Checkpoints" };
    juce::ToggleButton priorScores { "Prior scores" };
    Action headphones { palette, "Audition", Icon::Headphones };
    juce::TextButton more { "More actions" };
    juce::TextButton restore { "Return here" };
    Action jump { palette, "Go to current", Icon::History };
    Action undo { palette, "Undo", Icon::Undo };
    Action redo { palette, "Redo", Icon::Redo };
    Action other { palette, "Other choice", Icon::Later };
    Action previous { palette, "Previous edit", Icon::Earlier };
    static constexpr int header = 38;
    static constexpr int columnsHeight = 24;
    static constexpr int footer = 36;
    static constexpr int rowHeight = 32;
};

}
