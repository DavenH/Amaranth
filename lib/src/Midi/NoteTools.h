#pragma once

#include <JuceHeader.h>

#include <map>
#include <optional>

#include "Midi/Sequence.h"

namespace Amaranth {

class PresetMidiEditor;

class NoteTools {
public:
    explicit NoteTools(PresetMidiEditor& owner) : editor(owner) {}

    int height() const;
    void paint(juce::Graphics&) const;
    bool press(const juce::MouseEvent&);
    bool drag(juce::Point<float>);
    bool release();
    bool key(const juce::KeyPress&);
    void resetGroup();
    bool hover(juce::Point<float>);
    void previewAt(double seconds);
    void updateChords();
    float velocityX(size_t index) const;
    void hidePreview();

    static bool contains(const NoteExpression&, juce::Rectangle<float>, juce::Point<float>);
    static juce::Rectangle<float> extent(const NoteExpression&, juce::Rectangle<float>);

private:
    using Point = juce::Point<float>;
    using Area = juce::Rectangle<float>;
    enum Mode { Draw, Select, Bend, Slide, Brush };
    enum Action { Idle, All, Velocity, Length, Phrase, Curve, Glide, Paint, Factor, Radius };
    struct Item {
        Area bounds;
        juce::String label;
        int tool = -1;
        Action action = Idle;
        float ratio = 0.f;
    };
    struct Original {
        int velocity;
        double start, duration;
    };

    std::vector<Item> toolbar() const;
    void paintToolbar(juce::Graphics&) const;
    void paintExpression(juce::Graphics&, int index) const;
    Area group() const;
    Area grip() const;
    void beginGroup(Action, float ratio);
    void transform(float factor);
    void stroke(Point);
    bool editPitch(Point, int, bool remove);
    void shapePitch(Point);
    void cancel();
    void choose(Mode);

    PresetMidiEditor& editor;
    Mode mode = Draw;
    Action action = Idle;
    Point origin, last;
    std::optional<Point> pointer;
    std::optional<double> preview;
    std::map<int, Original> originals;
    std::map<int, int> velocities;
    std::vector<int> voices;
    double anchor = 0.;
    double span = 0.;
    float initial = 1.f;
    float scale = 1.f;
    float length = 1.f;
    float velocity = 1.f;
    int factor = 140;
    int radius = 60;
    int range = 2;
    int active = -1;
    int vertex = -1;
    Point initialPoint;
    NoteExpression original;
    bool changed = false;
    bool removing = false;
};

}
