#pragma once

#include <set>

#include "UI/HistoryTimeline.h"
#include "UI/Icons.h"
#include "UI/Palette.h"

namespace Daw {

class EditHistory final : public juce::Component, private juce::Timer {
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
    std::function<void()> heightChanged;
    std::function<void(Target, bool branch)> usePoint;
    void stopListening();
    bool listening() const { return headphones.getToggleState() && !loading && !isTimerRunning(); }
    bool listeningBefore() const { return hearBefore; }
    void resized() override;
    void paint(juce::Graphics&) override;
    void lookAndFeelChanged() override;
    bool keyPressed(const juce::KeyPress&) override;
    int preferredHeight() const;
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
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;

        int hit(Position) const;
        void setHover(int index);
        void drawPoint(juce::Graphics&, int index);
        void drawCount(juce::Graphics&, int index);
        void drawEdge(juce::Graphics&, int index);

        EditHistory& owner;
        int hover = -1;
        bool draggingA = false;
        bool dragged = false;
        bool acquired = false;
    };

    struct Node {
        Position at;
        int parent = -1;
        int path = 0;
        int column = -1;
        int extra = 0;
        bool collapsed = false;
    };

    struct Endpoint {
        int index = -1;
        juce::var score;
    };

    struct TimeAxis {
        void layout(const HistoryTimeline&, const std::vector<int>& visible, juce::Rectangle<int>);
        float position(juce::Time) const;
        void paint(juce::Graphics&, const Theme&, juce::Time now) const;
        void tether(juce::Graphics&, const Theme&, Position from, juce::Time) const;

        static constexpr int margin = 104;
        static constexpr int bin = 4;
        juce::Time first, last;
        juce::Rectangle<int> bounds;
        std::vector<int> counts;
    };

    void configureControls();
    void positionActions();
    void paintLanes(juce::Graphics&) const;
    juce::Colour laneColour(int lane) const;
    void reset(const juce::String& pinnedId);
    void paintSummary(juce::Graphics&, juce::Rectangle<int>, int index, bool first, juce::Time now) const;
    void listen(bool defer);
    void timerCallback() override;
    void layoutTree();
    void filter(bool checkpoints);
    bool hiddenScore(int index) const;
    int laneCount() const { return (int) rows.size(); }
    bool toggleRun(int index);
    bool pinnedInside(juce::Range<int>) const;
    void layoutColumns(bool checkpoints);
    void highlight();
    void reveal(int index);
    int neighbour(int index, int direction, bool first = false) const;
    int adjacentLane(int index, int direction) const;
    void choose(int index, bool first, bool scroll);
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
    std::vector<int> dated;
    int countWidth = 0;
    std::vector<int> highlighted;
    std::vector<std::vector<int>> rows;
    TimeAxis axis;
    TreeView tree { *this };
    juce::Viewport viewport;
    juce::TextButton all { "All edits" }, saved { "Checkpoints" };
    juce::TextButton priorScores { "Prior scores" };
    IconButton pin { Icon::Pin };
    IconButton previous { Icon::Earlier };
    IconButton next { Icon::Later };
    IconButton headphones { Icon::Headphones };
    IconButton branch { Icon::Branch };
    IconButton restore { Icon::RestorePoint };
    static constexpr int actionHeight = 24;
    static constexpr int header = 36;
    static constexpr int strip = 20;
    static constexpr int laneHeight = 28;
    static constexpr int inset = 32;
};

}
