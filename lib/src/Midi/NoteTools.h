#pragma once

#include <JuceHeader.h>

#include <map>
#include <optional>

#include "Automation/CurveSegment.h"
#include "Midi/Sequence.h"
#include "Midi/ExpressionLane.h"

namespace Amaranth {

class PresetMidiEditor;

class NoteTools {
public:
    explicit NoteTools(PresetMidiEditor& owner) : lane(owner), editor(owner) {}

    ExpressionLane lane;
    bool expressionMode() const { return mode == Expression; }
    bool pitchMode() const { return mode == Pitch; }
    double pitchDetail = 0.;

    int height() const;
    void paint(juce::Graphics&) const;
    bool press(const juce::MouseEvent&);
    bool drag(const juce::MouseEvent&);
    bool wheel(const juce::MouseEvent&, const juce::MouseWheelDetails&);
    bool release();
    bool key(const juce::KeyPress&);
    void resetGroup();
    void restore(const NoteTools& prior);
    bool hover(juce::Point<float>);
    void previewAt(double seconds);
    void updateChords();
    float velocityX(size_t index) const;
    void hidePreview();

    static bool contains(const NoteExpression&, juce::Rectangle<float>, juce::Point<float>);
    static juce::Range<float> pitchOffsets(const NoteCurve&);
    static juce::Path pitchRibbon(const NoteCurve&, juce::Rectangle<float> row);
    static juce::Rectangle<float> extent(const NoteExpression&, juce::Rectangle<float>);

private:
    using Point = juce::Point<float>;
    using Area = juce::Rectangle<float>;
    enum Mode { Draw, Select, Pitch, Brush, Expression };
    enum Action { Idle, BendRange, All, Velocity, Length, Phrase, Curve, Segment, Paint, Factor, Radius };
    struct Item {
        Area bounds;
        juce::String label;
        int tool = -1;
        Action action = Idle;
        float value = 0.f;

        bool needsSelection() const { return action == Velocity || action == Length || action == Phrase; }
        juce::String tooltip() const;
    };
    struct Original {
        int velocity;
        double start, duration;
    };

    struct PitchHit {
        int index = -1;
        int vertex = -1;
        ControlCurve::Hit segment = ControlCurve::Hit::None;

        bool isHandle() const { return vertex >= 0 && segment != ControlCurve::Hit::Curve; }
    };

    std::vector<Item> toolbar(Area* remaining = nullptr) const;
    void paintToolbar(juce::Graphics&, PitchHit) const;
    void paintPitchStatus(juce::Graphics&, Area, PitchHit) const;
    PitchHit pitchHit(Point p) const;
    static Point position(const NoteExpression&, Area, const NoteExpression::Knot&);
    void paintExpression(juce::Graphics&, const PresetMidiNote&, Area, bool selected, bool ghost) const;
    void paintPitchControls(juce::Graphics&, PitchHit) const;
    Area group() const;
    Area grip() const;
    void beginGroup(Action, float ratio);
    void transform(float factor);
    void stroke(Point);
    void editPitch(const juce::MouseEvent&, PitchHit);
    void shapePitch(Point, bool snap);
    void insertPoint();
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
    float scaleTravel = 0.f;
    float scale = 1.f;
    float length = 1.f;
    float velocity = 1.f;
    int factor = 140;
    int radius = 60;
    int range = 2;
    int active = -1;
    int vertex = -1;
    Point initialPoint;
    juce::Point<double> segmentSpan;
    double originalDuration = 0.;
    bool splitOnClick = false;
    bool shaped = false;
    NoteCurve original;
    bool changed = false;
    bool removing = false;
};

}
