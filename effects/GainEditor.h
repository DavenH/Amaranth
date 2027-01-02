#pragma once

#include <Midi/CanvasChromePalette.h>

#include "EditorFonts.h"
#include "Processor.h"
#include "TailEnvelope.h"

namespace Effects {

namespace Curve = Amaranth::ControlCurve;

class GainEditor : public Component {
protected:
    explicit GainEditor(Processor& processor) : effect(processor) {}

    virtual TailEnvelope shape() const = 0;
    virtual void replace(TailEnvelope next) = 0;
    virtual Rectangle<float> plotArea() const = 0;
    virtual String gainTitle() const = 0;
    virtual String timeLabel(double time) const = 0;
    virtual bool canInsertAfter(const TailPoint&) const { return true; }
    virtual float minimumTop() const { return 0; }
    virtual float pointSize() const { return 3; }
    virtual RangedAudioParameter* anchor(const TailPoint&) const { return nullptr; }

    Processor& effect;

    struct Scale {
        Rectangle<float> area;
        float low;
        float high;

        Point<float> position(const TailEnvelope& shape, const TailPoint& point) const {
            return { area.getX() + (float) point.time * area.getWidth(),
                    jmap(shape.ordinate(point.db), low, high, area.getBottom(), area.getY()) };
        }

        float level(const TailEnvelope& shape, float y) const {
            const float value = jmap(y, area.getBottom(), area.getY(), low, high);
            return shape.decibels(jlimit(low, high, value));
        }
    };

    struct Target {
        int index = -1;
        Curve::Hit segment = Curve::Hit::None;

        bool point() const { return index >= 0 && segment == Curve::Hit::None; }
    };

    void drawGain(Graphics& g, const TailEnvelope& current, const Scale& axes) const {
        drawScales({ g, axes.area, axes.area }, current, axes);
        const auto label = axes.area.toNearestInt().reduced(8, 5).removeFromTop(18);
        g.setFont(Fonts::readout());
        g.setColour(Amaranth::CanvasChromePalette::canvasBackground);
        g.drawText(readout(current), label.translated(0, 1), Justification::centredRight);
        g.setColour(Amaranth::CanvasChromePalette::text);
        g.drawText(readout(current), label, Justification::centredRight);
        drawCurve(g, current, axes);
    }

    void mouseMove(const MouseEvent& e) override {
        const auto current = shape();
        hot = hit(current, scale(current), e.position);
        setMouseCursor(hot.index >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
        repaint();
    }

    void mouseExit(const MouseEvent&) override {
        hot = {};
        repaint();
    }

    void mouseDown(const MouseEvent& e) override {
        initial = shape();
        mapping = scale(initial);
        origin = e.position;
        hot = hit(initial, mapping, origin);
        if (e.mods.isPopupMenu() || (hot.segment == Curve::Hit::Grip && Curve::resetGrip(e))) {
            removeOrReset();
            return;
        }
        if (hot.index < 0 && !insertPoint()) {
            return;
        }
        active = hot;
        if (!active.point()) {
            const auto& point = initial.points[active.index];
            const auto span = mapping.position(initial, initial.points[active.index + 1]) - mapping.position(initial, point);
            gesture = { point.bend, span.toDouble() };
        }
        if (active.point()) {
            parameter = anchor(initial.points[active.index]);
            if (parameter) {
                parameter->beginChangeGesture();
            }
        }
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        if (active.index < 0) {
            return;
        }
        const auto delta = (e.position - origin) * (e.mods.isShiftDown() ? 0.1f : 1.f);
        auto next = initial;
        auto& p = next.points[active.index];
        const auto start = mapping.position(initial, p);
        if (active.point()) {
            p.db = mapping.level(next, start.y + delta.y);
            if (parameter) {
                parameter->setValueNotifyingHost(parameter->convertTo0to1(p.db));
                if (p.anchor != 1) {
                    repaint();
                    return;
                }
            }
            moveTime(next, delta.x);
        } else {
            p.bend = initial.points[active.index].bend;
            if (!gesture.move(p.bend, e.position - origin, e.mods.isShiftDown())) {
                return;
            }
        }
        replace(std::move(next));
        repaint();
    }

    void mouseUp(const MouseEvent&) override { endDrag(); }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        auto next = shape();
        const auto target = active.index >= 0 ? active : hit(next, scale(next), e.position);
        if (target.index >= (int) next.points.size() || target.segment != Curve::Hit::Grip
                || !Curve::sharpnessWheel(e, wheel)) {
            return;
        }
        auto& bend = next.points[target.index].bend;
        bend = gesture.scroll(bend, wheel.deltaY);
        if (active.index >= 0) {
            initial.points[active.index].bend = bend;
        }
        commit(next);
    }

    Scale scale(const TailEnvelope& current) const {
        if (active.index >= 0) {
            return mapping;
        }
        float top = minimumTop();
        for (auto& p : current.points) {
            top = jmax(top, p.db);
        }
        return { plotArea(), current.ordinate(-48),
                current.ordinate(6.f * std::ceil(roundToInt(top * 10) / 60.f)) };
    }

    String readout(const TailEnvelope& current) const {
        const Target target = active.index >= 0 ? active : hot;
        if (target.index < 0 || target.index >= (int) current.points.size()) {
            return gainTitle();
        }
        const auto& p = current.points[target.index];
        if (!target.point()) {
            return "Sharpness   " + String(roundToInt(100 * p.bend.sharpness)) + "%";
        }
        return timeLabel(p.time) + "     " + String(p.db, 1) + " dB";
    }

    void drawScales(const Plot& graph, const TailEnvelope& current, const Scale& axes) const {
        const auto a = axes.area;
        for (int i = 0; i <= 4; ++i) {
            const float level = current.decibels(jmap(i * 0.25f, axes.low, axes.high));
            graph.label(String(roundToInt(level)), a.getX() * 0.5f, a.getBottom() - i * a.getHeight() / 4);
        }
    }

    void drawCurve(Graphics& g, const TailEnvelope& current, const Scale& axes) const {
        const auto& points = current.points;
        Path line;
        line.startNewSubPath(axes.position(current, points.front()));
        for (size_t i = 1; i < points.size(); ++i) {
            Curve::append(line, axes.position(current, points[i]), points[i - 1].bend);
        }
        g.setColour(Colours::black.withAlpha(0.58f));
        g.strokePath(line, PathStrokeType(3.6f));
        g.setColour(Colour(0xffffdfa8));
        g.strokePath(line, PathStrokeType(1.6f));
        for (size_t i = 0; i < points.size(); ++i) {
            const auto p = axes.position(current, points[i]);
            const bool hover = hot.index == (int) i;
            const bool highlighted = hover && hot.point();
            Plot::intercept(g, p, highlighted ? Colours::white : Colour(0xffffaa64), pointSize() + (highlighted ? 1.f : 0.f));
            if (i + 1 < points.size()) {
                const auto end = axes.position(current, points[i + 1]);
                if (Curve::hasGrip(p, end)) {
                    const auto grip = Curve::grip(p, end, points[i].bend);
                    Curve::paintGrip(g, grip, Amaranth::CanvasChromePalette::text,
                            Amaranth::CanvasChromePalette::canvasBackground, hover && !hot.point());
                }
            }
        }
    }

    Target hit(const TailEnvelope& current, const Scale& axes, Point<float> pos) const {
        const auto& points = current.points;
        for (int i = 0; i < (int) points.size(); ++i) {
            if (axes.position(current, points[i]).getDistanceFrom(pos) <= 8) {
                return { i };
            }
        }
        for (int i = 0; i + 1 < (int) points.size(); ++i) {
            const auto part = Curve::hitSegment(axes.position(current, points[i]),
                    axes.position(current, points[i + 1]), points[i].bend, pos);
            if (part != Curve::Hit::None) {
                return { i, part };
            }
        }
        return {};
    }

    bool insertPoint() {
        auto& points = initial.points;
        if (!mapping.area.contains(origin) || points.size() >= 128) {
            return false;
        }
        const double time = (origin.x - mapping.area.getX()) / mapping.area.getWidth();
        auto after = std::find_if(points.begin(), points.end(), [time](const auto& p) { return p.time > time; });
        const double gap = 8 / mapping.area.getWidth();
        if (after == points.end() || after == points.begin() || after->time - time < gap || time - (after - 1)->time < gap) {
            return false;
        }
        if (!canInsertAfter(*(after - 1))) {
            return false;
        }
        hot = { (int) (after - points.begin()) };
        points.insert(after, TailPoint { time, mapping.level(initial, origin.y) });
        replace(initial);
        return true;
    }

    void moveTime(TailEnvelope& next, float dx) const {
        const int i = active.index;
        if (i <= 0 || i + 1 >= (int) next.points.size()) {
            return;
        }
        const double gap = 8 / mapping.area.getWidth();
        const double lo = next.points[i - 1].time + gap;
        const double hi = next.points[i + 1].time - gap;
        if (lo <= hi) {
            next.points[i].time = jlimit(lo, hi, next.points[i].time + dx / mapping.area.getWidth());
        }
    }

    void removeOrReset() {
        if (hot.index < 0) {
            return;
        }
        auto& point = initial.points[hot.index];
        if (!hot.point()) {
            point.bend = {};
        } else if (auto* param = anchor(point)) {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->getDefaultValue());
            param->endChangeGesture();
        } else if (point.anchor >= 0) {
            point.db = 0;
        } else {
            initial.points.erase(initial.points.begin() + hot.index);
        }
        hot = {};
        commit(initial);
    }

    void endDrag() {
        if (parameter) {
            parameter->endChangeGesture();
            parameter = nullptr;
        }
        if (active.index >= 0) {
            active = {};
            effect.modelChanged();
            repaint();
        }
    }

    void commit(const TailEnvelope& next) {
        replace(next);
        effect.modelChanged();
        repaint();
    }

private:
    TailEnvelope initial;
    Scale mapping {};
    Point<float> origin;
    Curve::BendGesture gesture;
    Target active;
    Target hot;
    RangedAudioParameter* parameter {};
};

}
