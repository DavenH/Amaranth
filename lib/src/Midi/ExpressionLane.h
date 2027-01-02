#pragma once

#include <set>
#include "Automation/CurveSegment.h"
#include "Midi/Sequence.h"

namespace Amaranth {

class PresetMidiEditor;

class ExpressionLane {
public:
    explicit ExpressionLane(PresetMidiEditor& owner) : editor(owner) {}

    void setTargets(std::map<int, juce::String>);
    float noteHeight(float available) const;
    void paint(juce::Graphics&) const;
    void reset(bool selectionChanged = false);
    void focus() { ownsKeys = true; }
    void previewPoints();
    void restoreView(const ExpressionLane&);
    int trackController() const;
    int focusedController() const { return trackActive ? trackController() : -1; }
    juce::Rectangle<float> bar() const;
    juce::Rectangle<float> plot() const;
    bool hover(juce::Point<float>);
    bool press(const juce::MouseEvent&);
    bool drag(const juce::MouseEvent&);
    bool release();
    bool wheel(const juce::MouseEvent&, const juce::MouseWheelDetails&);
    bool key(const juce::KeyPress&);

private:
    using Point = juce::Point<float>;
    using Area = juce::Rectangle<float>;
    using Knot = NoteCurve::Knot;
    enum View { Focus, Compare, OneNote, Isolate, All };
    enum Action { Idle, Resize, Box, Move, Bend };
    enum Button { Voice = -1, Add = -2, Visibility = -3, Link = -4, Edit = -5, Track = -6, More = -7, Expand = -8 };
    enum Command { Copy = 1, CopyCurve, CopyPoints, Paste, Remove, Clear };
    struct Tab {
        Area bounds;
        int id;
        juce::String label;

        Area arrow() const { return bounds.withLeft(bounds.getRight() - 22.f); }
    };
    struct Trace {
        int note = -1;
        int id = -1;
    };
    struct Hit {
        Trace trace;
        int point = -1;
        bool grip = false;
    };

    int primary() const;
    int current() const;
    std::set<int> destinations() const;
    NoteExpression& shape(int index) const;
    const NoteCurve* curve(Trace) const;
    NoteCurve& ensure(int index);
    juce::String name(int id) const;
    juce::String voiceName(int index) const;
    juce::Colour colour(int id) const;
    Area divider() const;
    void paintTrack(juce::Graphics&) const;
    Area span(int index) const;
    Point position(int index, const Knot&) const;
    std::vector<Tab> tabs() const;
    std::vector<Trace> traces() const;
    Hit hit(Point) const;
    void paintTrace(juce::Graphics&, Trace, bool active) const;
    void menu(const Tab&);
    bool canPaste() const;
    std::optional<size_t> pasteRegion() const;
    void select(int index, int id);
    void add(int id);
    static NoteCurve visible(NoteCurve, const NoteExpression&);
    static void replaceSpan(NoteCurve&, const std::vector<Knot>&, const NoteExpression&);
    void command(Command);
    void trackCommand(Command);
    std::vector<Knot> projected() const;
    void capture();
    void restore();
    void movePoints(float dt, float dy);
    void nudge(int horizontal, int vertical, bool fine);
    void linkChanges();
    void erasePoints();

    PresetMidiEditor& editor;
    std::map<int, juce::String> names;
    int target = -1;
    int track = -1;
    bool trackActive = false;
    bool ownsKeys = true;
    View view = Focus;
    bool linked = false;
    bool expanded = false;
    static constexpr float defaultFraction = 0.f;
    float fraction = defaultFraction;
    float initial = 0.f;
    float initialHeight = 0.f;
    Action action = Idle;
    Point origin, pointer { -1.f, -1.f };
    Point last, travel;
    Hit hovered;
    int pendingToggle = -1;
    int segment = -1;
    std::set<int> marks, previous;
    std::map<int, NoteCurve> originals;
    std::optional<NoteCurve> inserted;
    bool changed = false;
    bool preview = false;
};

}
