#include "KeyMap.h"

namespace Inlay {

using namespace juce;

String noteName(int note) {
    return MidiMessage::getMidiNoteName(note, true, true, 3);
}

String centText(int cents) {
    return String(cents) + (std::abs(cents) == 1 ? " cent" : " cents");
}

KeyMap::KeyMap(Processor& processor, Instrument& data, const Amaranth::InstrumentTheme& palette) :
        synth(processor)
    ,   instrument(data)
    ,   theme(palette)
    ,   keys(state, KeyboardComponentBase::horizontalKeyboard, theme.rollKeys) {
    state.addListener(this);
    keys.setAvailableRange(0, 127);
    keys.setScrollButtonsVisible(false);
    keys.setWantsKeyboardFocus(false);
    keys.clearKeyMappings();
    addAndMakeVisible(keys);
    view.setViewedComponent(this, false);
    view.setScrollBarsShown(false, true);
    view.setScrollBarThickness(12);
}

KeyMap::~KeyMap() {
    state.removeListener(this);
    view.setViewedComponent(nullptr, false);
    synth.playback.enqueue({ Audition::Stop });
}

void KeyMap::handleNoteOn(MidiKeyboardState*, int, int note, float velocity) {
    const int strength = jlimit(1, 127, roundToInt(127 * velocity));
    synth.playback.enqueue({ Audition::KeyOn, (uint8_t) note, (uint8_t) strength });
}

void KeyMap::handleNoteOff(MidiKeyboardState*, int, int note, float) {
    synth.playback.enqueue({ Audition::KeyOff, (uint8_t) note });
}

void KeyMap::resized() {
    keys.setBounds(getLocalBounds().removeFromBottom(86));
    keys.setKeyWidth(getWidth() / 75.f);
}

void KeyMap::layout(Rectangle<int> area) {
    const float centre = getWidth() ? (view.getViewPositionX() + view.getWidth() * .5f) / getWidth() : .5f;
    view.setBounds(area);
    place(centre, view.getWidth() / 2);
}

void KeyMap::zoom(float factor, int anchor) {
    if (view.getWidth() <= 0) {
        return;
    }
    const int note = instrument.zones.empty() ? 60 : instrument.zones[selected].root;
    const auto key = Amaranth::VectorKeyPainter::stripPosition(note, 1.f);
    const float centre = anchor < 0 ? (key.getStart() + key.getEnd()) / 150.f
                                   : anchor / (float) jmax(1, getWidth());
    const int screen = anchor < 0 ? view.getWidth() / 2 : anchor - view.getViewPositionX();
    magnification = jlimit(1.f, 6.f, factor == 0.f ? 1.f : factor * magnification);
    place(centre, screen);
    zoomChanged(magnification > 1.f, magnification < 6.f);
}

void KeyMap::place(float centre, int screen) {
    setSize(roundToInt(view.getWidth() * magnification), view.getHeight() - 13);
    view.setViewPosition(roundToInt(centre * getWidth()) - screen, 0);
}

void KeyMap::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (std::abs(wheel.deltaX) > std::abs(wheel.deltaY) || e.mods.isShiftDown()) {
        Component::mouseWheelMove(e, wheel);
    } else {
        zoom(std::exp2(wheel.deltaY), e.x);
    }
}

void KeyMap::showNote(int note) {
    if (!instrument.zones.empty()) {
        keys.setHighlightedNote(note < 0 ? instrument.zones[selected].root : note);
    }
}

void KeyMap::update(int index, bool reveal) {
    selected = index;
    keys.setPalette(theme.rollKeys);
    view.getHorizontalScrollBar().setColour(ScrollBar::thumbColourId, theme.strongBorder);
    if (!instrument.zones.empty()) {
        const auto& zone = instrument.zones[index];
        keys.setMidiRange({ zone.low, zone.high + 1 });
        keys.setHighlightedNote(zone.root);
        if (reveal) {
            zoom(zone.low == zone.high ? 5.5f / magnification : 1.f);
        }
    } else {
        keys.setHighlightedNote(-1);
        keys.setMidiRange({});
    }
    repaint();
}

float KeyMap::edge(int note) const {
    if (note <= 0 || note >= 128) {
        return note <= 0 ? 0.f : (float) getWidth();
    }
    return .5f * (keys.getRectangleForKey(note - 1).getCentreX() + keys.getRectangleForKey(note).getCentreX());
}

Rectangle<float> KeyMap::boundsFor(int index) const {
    const auto& zone = instrument.zones[index];
    const float left = edge(zone.low);
    const float unit = velocityHeight() / 127.f;
    return { left, unit * (128 - zone.velocities.getEnd()), edge(zone.high + 1) - left,
            unit * zone.velocities.getLength() };
}

void KeyMap::paint(Graphics& g) {
    g.fillAll(theme.canvasBackground);
    g.setColour(theme.border);
    for (int i = 1; i < 4; ++i) {
        g.drawHorizontalLine(roundToInt(velocityHeight() * i / 4.f), 0.f, (float) getWidth());
    }
    const auto& zones = instrument.zones;
    for (int i = 0; i < (int) zones.size(); ++i) {
        const auto& z = zones[i];
        auto box = boundsFor(i);
        box = box.reduced(.8f, jmin(.8f, box.getHeight() * .1f));
        if (!box.intersects(g.getClipBounds().toFloat()) || box.isEmpty()) {
            continue;
        }
        box = box.getIntersection(view.getViewArea().toFloat());
        if (box.isEmpty()) {
            continue;
        }
        const auto accent = z.review || !z.sample->frames ? theme.copper : i == selected ? theme.master : theme.tracks[(i + 1) % 6];
        g.setColour(theme.canvasBackground.interpolatedWith(accent, i == selected ? .35f : .16f));
        g.fillRoundedRectangle(box, 3.f);
        g.setColour(accent);
        if (box.getHeight() < 5.f) {
            g.fillRect(box);
            continue;
        } else if (i == selected) {
            g.drawRoundedRectangle(box.reduced(1.f), 3.f, 2.f);
        } else {
            g.fillRect(box.withHeight(2.f));
        }
        const auto markerY = box.getBottom();
        if (box.getWidth() >= 30.f && box.getHeight() > 20.f) {
            g.setColour(theme.text);
            g.setFont(theme.boldFont(15.f));
            g.drawText((z.review ? "! " : "") + noteName(z.root), box.removeFromTop(22.f), Justification::centred);
        }
        g.setColour(accent);
        const float x = keys.getRectangleForKey(z.root).getCentreX();
        const float y = markerY;
        Path triangle;
        triangle.addTriangle(x - 4, y, x, y - 5, x + 4, y);
        g.fillPath(triangle);
        const auto plot = box.reduced(jmin(8.f, box.getWidth() * .12f), jmin(8.f, box.getHeight() * .18f));
        if (!plot.isEmpty() && z.sample->overview.isValid()) {
            g.drawImage(z.sample->overview, plot, RectanglePlacement::stretchToFit, true);
        }
    }
}

int KeyMap::boundary(float x) const {
    const auto& zones = instrument.zones;
    for (int i = 1; i < (int) zones.size(); ++i) {
        if (zones[i].root > zones[i - 1].root + 1 && std::abs(edge(zones[i].low) - x) <= 5.f) {
            return i;
        }
    }
    return -1;
}

int KeyMap::velocityBoundary(Point<float> point, bool& lower) const {
    int target = -1;
    float distance = 4.f;
    for (int i = 0; i < (int) instrument.zones.size(); ++i) {
        const auto box = boundsFor(i);
        if (point.x < box.getX() || point.x >= box.getRight()) {
            continue;
        }
        for (bool bottom : { false, true }) {
            const float gap = std::abs(point.y - (bottom ? box.getBottom() : box.getY()));
            if (gap <= distance && (gap < distance || i == selected)) {
                target = i;
                distance = gap;
                lower = bottom;
            }
        }
    }
    return target;
}

void KeyMap::mouseMove(const MouseEvent& e) {
    bool lower {};
    setMouseCursor(boundary(e.position.x) >= 0 ? MouseCursor::LeftRightResizeCursor
            : velocityBoundary(e.position, lower) >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
}

void KeyMap::mouseDown(const MouseEvent& e) {
    dragging = boundary(e.position.x);
    velocityDrag = dragging < 0;
    if (velocityDrag) {
        dragging = velocityBoundary(e.position, lowerEdge);
    }
    if (dragging >= 0) {
        const auto& zone = instrument.zones[dragging];
        original = velocityDrag ? zone.velocityEdge(lowerEdge) : zone.low;
        if (velocityDrag && selected != dragging) {
            select(dragging);
        }
        return;
    }
    for (int i = 0; i < (int) instrument.zones.size(); ++i) {
        if (boundsFor(i).contains(e.position)) {
            select(i);
            return;
        }
    }
}

void KeyMap::mouseDrag(const MouseEvent& e) {
    if (!isPositiveAndBelow(dragging, (int) instrument.zones.size())) {
        return;
    }
    if (velocityDrag) {
        const int delta = roundToInt(e.getDistanceFromDragStartY() * 127.f / velocityHeight());
        instrument.setVelocity(dragging, lowerEdge, original - delta);
        velocityMoved();
        repaint();
    } else {
        int note = 1;
        while (note < 127 && edge(note) + edge(note + 1) < 2.f * e.position.x) {
            ++note;
        }
        instrument.split(dragging, note);
        update(selected, false);
    }
}

void KeyMap::mouseUp(const MouseEvent&) {
    if (isPositiveAndBelow(dragging, (int) instrument.zones.size())) {
        const auto& zone = instrument.zones[dragging];
        const int value = velocityDrag ? zone.velocityEdge(lowerEdge) : zone.low;
        if (original != value) {
            changed();
        }
    }
    dragging = -1;
}

}
