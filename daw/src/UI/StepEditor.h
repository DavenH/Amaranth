#pragma once

#include "Project/Kit.h"
#include "UI/Palette.h"

namespace Daw {

class StepEditor final :
        public juce::Component
    ,   private juce::Timer {
public:
    StepEditor(const Theme& theme, const juce::Image& grain);

    void bind(Tree selected);
    void setPosition(double beat, bool playing);
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    static void paintPreview(juce::Graphics&, const Theme&, const Phrase&, juce::Rectangle<int>);

    std::function<void(juce::var)> send;
    std::function<void()> duplicate;

private:
    using Area = juce::Rectangle<int>;
    enum class Drag { None, Tap, Paint, Adjust, Velocity, Swing, Humanize };
    struct Cell {
        int index = -1;
        int velocity = 0;
    };
    void timerCallback() override;
    void loadPage(int index);
    void commit();
    void setVelocity(int x, int y);
    void adjustTiming(const juce::MouseEvent&);
    void audition();
    int column(int x) const;
    Area strip(int col) const;
    Area lane(int row) const;
    Area pad(int row, int col) const;
    Area mix(int row, bool solo) const;
    bool available(int col) const;
    void paintHeader(juce::Graphics&);
    void paintLane(juce::Graphics&, int row);
    void paintVelocity(juce::Graphics&);

    const Theme& palette;
    const juce::Image& texture;
    Tree clip;
    juce::var source;
    juce::String previewTrack;
    double offset = 0.;
    double length = 0.;
    int page = 0;
    int pages = 1;
    int cursor = -1;
    int swing = 50;
    int humanize = 0;
    int selected = 3;
    int step = 0;
    int initial = 0;
    Drag drag = Drag::None;
    std::array<std::array<Cell, Kit::columns>, Kit::size> cells {};
    Area grid;
    Area velocity;
    Area ruler;
    Area header;
    Area roll;
    Area copy;
    Area unique;
    Area previous;
    Area next;
    Area slider;
    Area variation;
    Area reroll;
    juce::Point<int> hover { -1, -1 };
};

}
