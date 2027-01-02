#pragma once

#include <optional>
#include <vector>

#include <Automation/CurveSegment.h>
#include <Curve/Mesh/SimpleIcpt.h>
#include <Curve/Mesh/RailBends.h>

class Panel;
class PanelRenderer;

namespace CycleV2 {

class TrimeshRailEditor {
public:
    bool hover(Panel& panel, const std::vector<SimpleIcpt>& pairs, int axis, juce::Point<float> pointer);
    bool begin(Panel& panel, const std::vector<SimpleIcpt>& pairs, int axis, const juce::MouseEvent& event);
    bool move(const juce::MouseEvent& event);
    bool scroll(float delta);
    bool finish(bool cancel);
    bool active() const { return captured; }
    void draw(PanelRenderer& renderer) const;
    void clear();

private:
    struct Segment {
        VertCube* cube {};
        juce::Point<float> a, b;
        int axis {};
        float value(float x) const;
        const RailBend& bend() const;
    };

    bool apply(const Amaranth::ControlBend& bend);
    std::optional<Segment> target;
    std::vector<Segment> neighbours;
    RailBend original;
    Amaranth::ControlCurve::BendGesture gesture;
    juce::Point<float> origin;
    bool captured {};
    bool reset {};
    bool phaseOnly {};
};

}
