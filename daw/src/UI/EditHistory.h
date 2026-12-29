#pragma once

#include "UI/HistoryTimeline.h"
#include "UI/Palette.h"

namespace Daw {

class EditHistory final : public juce::Component {
public:
    using Reader = std::function<juce::var(juce::var)>;
    using Selection = std::function<void(const juce::var&, const juce::var&)>;

    EditHistory(const Theme&, HistoryTimeline, Reader, Selection);
    void resized() override;
    void paint(juce::Graphics&) override;
    void lookAndFeelChanged() override;
    bool keyPressed(const juce::KeyPress&) override;
    int preferredHeight() const;

private:
    using Position = juce::Point<int>;
    struct TreeView final : juce::Component, juce::SettableTooltipClient {
        explicit TreeView(EditHistory&);

        void paint(juce::Graphics&) override;
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;

        int hit(Position) const;
        juce::Rectangle<int> labelBounds(int index) const;
        void drawPoint(juce::Graphics&, int index);
        void drawEdge(juce::Graphics&, int index);
        void drawLabel(juce::Graphics&, int index);

        EditHistory& owner;
        int hover = -1;
        bool draggingA = false;
        bool acquired = false;
    };

    struct Node {
        Position at;
        int parent = -1;
        int path = 0;
        int column = -1;
    };

    struct Endpoint {
        int index = -1;
        juce::var score;
    };

    void configureControls();
    void layoutTree();
    void filter(bool checkpoints);
    void highlight();
    void reveal(int index);
    int neighbour(int index, int direction) const;
    int adjacentLane(int index, int direction) const;
    void choose(int index, bool first, bool scroll);
    void compare(int a, int b);
    void load(Endpoint&, int index);
    juce::String description(int index) const;

    const Theme& palette;
    const HistoryTimeline model;
    Reader read;
    Selection selected;
    Endpoint before, after;
    std::vector<Node> nodes;
    std::vector<int> visible;
    std::vector<int> highlighted;
    std::vector<std::vector<int>> rows;
    TreeView tree { *this };
    juce::Viewport viewport;
    juce::TextButton all { "All edits" }, saved { "Checkpoints" }, pin { "Unpin" };
    juce::TextButton previous { "<" }, next { ">" };
    static constexpr int header = 36;
};

}
