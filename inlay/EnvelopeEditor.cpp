#include "EnvelopeEditor.h"

#include "Automation/CurveSegment.h"
#include "UI/GrainWash.h"

namespace Inlay {

using namespace juce;
namespace Curve = Amaranth::ControlCurve;

EnvelopeEditor::EnvelopeEditor(Processor& processor, const Amaranth::InstrumentTheme& palette) :
        synth(processor)
    ,   theme(palette) {
    setName("Amp envelope");
    const auto watch = [this](AudioParameterFloat* p) {
        observers.push_back(std::make_unique<ParameterAttachment>(*p, [this](float) { repaint(); }));
    };
    for (auto* p : { synth.attack, synth.decay, synth.sustain, synth.release }) {
        watch(p);
    }
    for (auto& shape : synth.curves) {
        watch(shape.x);
        watch(shape.y);
        watch(shape.sharpness);
    }
}

EnvelopeEditor::~EnvelopeEditor() {
    finish();
}

// Each timed stage starts at zero width. Reserve only the margins and
// the minimum distance between the two sustain handles.
float EnvelopeEditor::travel() const {
    return jmax(1.f, (getWidth() - 44.f) / 3.f);
}

std::array<EnvelopeEditor::Leg, 3> EnvelopeEditor::legs() const {
    const auto plot = getLocalBounds().toFloat().reduced(10.f);
    const auto width = [&](AudioProcessorParameter* p) { return travel() * p->getValue(); };
    const float level = plot.getBottom() - plot.getHeight() * synth.sustain->get() * .01f;
    const Point peak(plot.getX() + width(synth.attack), plot.getY());
    const Point hold(peak.x + width(synth.decay), level);
    const Point release(plot.getRight() - width(synth.release), level);
    return { Leg { plot.getBottomLeft(), peak, synth.curves[0].get() },
             Leg { peak, hold, synth.curves[1].get() },
             Leg { release, plot.getBottomRight(), synth.curves[2].get() } };
}

bool EnvelopeEditor::Leg::hasGrip() const {
    return start.x < end.x && start.y != end.y && start.getDistanceFrom(end) >= 24.f;
}

void EnvelopeEditor::paint(Graphics& g) {
    const auto plot = getLocalBounds().toFloat();
    {
        Graphics::ScopedSaveState save(g);
        Path paper;
        paper.addRoundedRectangle(plot, 4.f);
        g.reduceClipRegion(paper);
        g.fillAll(theme.canvasBackground);
        Amaranth::paintPigmentWash(g, plot, .45f);
    }
    g.setColour(theme.border.withAlpha(.55f));
    for (int i = 1; i < 4; ++i) {
        g.drawHorizontalLine(roundToInt(10.f + (plot.getHeight() - 20.f) * i / 4.f), 10.f, plot.getRight() - 10.f);
    }
    const auto segments = legs();
    Path path;
    path.startNewSubPath(segments[0].start);
    for (const auto& leg : segments) {
        path.lineTo(leg.start);
        Curve::append(path, leg.end, leg.bend);
    }
    g.setColour(theme.master);
    g.strokePath(path, PathStrokeType(1.8f, PathStrokeType::curved));
    path.closeSubPath();
    g.setGradientFill(ColourGradient(theme.master.withAlpha(.19f), 0, 10,
            theme.master.withAlpha(.02f), 0, plot.getBottom(), false));
    g.fillPath(path);

    const auto focus = active.index >= 0 ? active : hover;
    for (int i = 0; i < 3; ++i) {
        const auto& leg = segments[i];
        const auto marker = [&](Point point, bool vertex) {
            const bool lit = focus == Target { i, vertex };
            const float size = lit ? 10.f : 8.f;
            const auto box = Rectangle<float>(size, size).withCentre(point);
            g.setColour(vertex ? theme.master : theme.canvasBackground);
            g.fillEllipse(box);
            g.setColour(lit ? theme.text : vertex ? theme.canvasBackground : theme.master);
            g.drawEllipse(box, 1.6f);
        };
        marker(i == 2 ? leg.start : leg.end, true);
        if (leg.hasGrip()) {
            marker(Curve::grip(leg.start, leg.end, leg.bend), false);
        }
    }
}

EnvelopeEditor::Target EnvelopeEditor::hit(Point p) const {
    const auto segments = legs();
    for (int i = 0; i < 3; ++i) {
        const auto& leg = segments[i];
        if (p.getDistanceFrom(i == 2 ? leg.start : leg.end) <= 8.f) {
            return { i, true };
        }
    }
    for (int i = 0; i < 3; ++i) {
        const auto& leg = segments[i];
        // Steep short attacks can have a usable grip even when the
        // horizontal span is smaller than Strata's normal grip width.
        if ((leg.hasGrip() && p.getDistanceFrom(Curve::grip(leg.start, leg.end, leg.bend)) <= 8.f)
                || Curve::hitSegment(leg.start, leg.end, leg.bend, p) != Curve::Hit::None) {
            return { i, false };
        }
    }
    return {};
}

void EnvelopeEditor::mouseMove(const MouseEvent& e) {
    const auto next = hit(e.position);
    if (!(hover == next)) {
        hover = next;
        setMouseCursor(hover.index < 0 ? MouseCursor::NormalCursor
                : hover.vertex && hover.index == 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::DraggingHandCursor);
        repaint();
    }
}

void EnvelopeEditor::mouseExit(const MouseEvent&) {
    hover = {};
    setMouseCursor(MouseCursor::NormalCursor);
    repaint();
}

void EnvelopeEditor::mouseDown(const MouseEvent& e) {
    active = hit(e.position);
    const int i = active.index;
    if (i < 0) {
        return;
    }
    original = legs()[i];
    bent = false;
    if (active.vertex) {
        editing = { i == 0 ? synth.attack : i == 1 ? synth.decay : synth.release, i ? synth.sustain : nullptr };
    } else {
        editing = { synth.curves[i].x, synth.curves[i].y };
    }
    for (int j = 0; j < 2; ++j) {
        if (auto* p = editing[j]) {
            initial[j] = p->getValue();
            p->beginChangeGesture();
        }
    }
    repaint();
}

void EnvelopeEditor::mouseDrag(const MouseEvent& e) {
    if (active.index < 0) {
        return;
    }
    const auto delta = e.position - e.mouseDownPosition;
    if (active.vertex) {
        const float dx = active.index == 2 ? -delta.x : delta.x;
        editing[0]->setValueNotifyingHost(jlimit(0.f, 1.f, initial[0] + dx / travel()));
        if (editing[1]) {
            editing[1]->setValueNotifyingHost(jlimit(0.f, 1.f, initial[1] - delta.y / (getHeight() - 20.f)));
        }
    } else {
        auto bend = synth.curves[active.index].get();
        const auto span = (original.end - original.start).toDouble();
        bent = Curve::dragSegment(bend, original.bend, span, delta, bent);
        if (bent) {
            editing[0]->setValueNotifyingHost((float) bend.elbow.x);
            editing[1]->setValueNotifyingHost((float) bend.elbow.y);
        }
    }
}

void EnvelopeEditor::finish() {
    for (auto*& p : editing) {
        if (p) {
            p->endChangeGesture();
            p = nullptr;
        }
    }
    active = {};
}

void EnvelopeEditor::mouseUp(const MouseEvent& e) {
    finish();
    mouseMove(e);
    repaint();
}

void EnvelopeEditor::mouseDoubleClick(const MouseEvent& e) {
    const auto target = hit(e.position);
    if (target.index >= 0 && !target.vertex) {
        auto& shape = synth.curves[target.index];
        finish();
        for (AudioProcessorParameter* p : { shape.x, shape.y, shape.sharpness }) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }
}

void EnvelopeEditor::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    const auto target = active.index >= 0 ? active : hit(e.position);
    if (target.index < 0 || target.vertex || !Curve::sharpnessWheel(e, wheel)) {
        return;
    }
    const auto& shape = synth.curves[target.index];
    const auto bend = Curve::scrollBend(shape.get(), wheel.deltaY);
    shape.sharpness->beginChangeGesture();
    shape.sharpness->setValueNotifyingHost((float) bend.sharpness);
    shape.sharpness->endChangeGesture();
}

}
