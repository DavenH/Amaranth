#include "KeyMap.h"

namespace Inlay {

using namespace juce;

String noteName(int note) {
    return MidiMessage::getMidiNoteName(note, true, true, 3);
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
    synth.audition.store({ Audition::Stop });
}

void KeyMap::handleNoteOn(MidiKeyboardState*, int, int note, float velocity) {
    const int strength = jlimit(1, 127, roundToInt(127 * velocity));
    held = note;
    synth.audition.store({ Audition::KeyOn, (uint8_t) note, (uint8_t) strength });
    if (const auto* zone = instrument.find(note, strength)) {
        select((int) (zone - instrument.zones.data()));
    }
}

void KeyMap::handleNoteOff(MidiKeyboardState*, int, int note, float) {
    if (note == held) {
        held = -1;
        synth.audition.store({ Audition::KeyOff });
    }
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
    const auto& zones = instrument.zones;
    const auto& zone = zones[index];
    const float left = edge(zone.low);
    int first = index;
    int last = index;
    while (first > 0 && zones[first - 1].root == zone.root) {
        --first;
    }
    while (last + 1 < (int) zones.size() && zones[last + 1].root == zone.root) {
        ++last;
    }
    const float height = (keys.getY() - 4.f) / (last - first + 1);
    return { left, height * (last - index), edge(zone.high + 1) - left, height };
}

void KeyMap::paint(Graphics& g) {
    g.fillAll(theme.canvasBackground);
    const auto& zones = instrument.zones;
    for (int i = 0; i < (int) zones.size(); ++i) {
        const auto& z = zones[i];
        auto box = boundsFor(i).reduced(.8f);
        if (!box.intersects(g.getClipBounds().toFloat()) || box.isEmpty()) {
            continue;
        }
        box = box.getIntersection(view.getViewArea().toFloat());
        if (box.isEmpty()) {
            continue;
        }
        const auto accent = z.review || !z.sample->audio.getNumSamples() ? theme.copper : i == selected ? theme.master : theme.tracks[(i + 1) % 6];
        g.setColour(theme.canvasBackground.interpolatedWith(accent, i == selected ? .35f : .16f));
        g.fillRoundedRectangle(box, 3.f);
        g.setColour(accent);
        if (i == selected) {
            g.drawRoundedRectangle(box.reduced(1.f), 3.f, 2.f);
        } else {
            g.fillRect(box.withHeight(2.f));
        }
        if (box.getWidth() >= 30.f && box.getHeight() > 20.f) {
            g.setColour(theme.text);
            g.setFont(theme.boldFont(15.f));
            g.drawText((z.review ? "! " : "") + noteName(z.root), box.removeFromTop(22.f), Justification::centred);
        }
        g.setColour(accent);
        const float x = keys.getRectangleForKey(z.root).getCentreX();
        const float y = box.getBottom();
        Path triangle;
        triangle.addTriangle(x - 4, y, x, y - 5, x + 4, y);
        g.fillPath(triangle);
        const auto plot = box.reduced(jmin(8.f, box.getWidth() * .12f), 8.f);
        if (!plot.isEmpty() && !z.sample->overview.getBounds().isEmpty()) {
            const auto transform = z.sample->overview.getTransformToScaleToFit(plot, false);
            g.strokePath(z.sample->overview, PathStrokeType(jmax(.8f, plot.getWidth() / 127.f)), transform);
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

void KeyMap::mouseMove(const MouseEvent& e) {
    setMouseCursor(boundary(e.position.x) < 0 ? MouseCursor::NormalCursor : MouseCursor::LeftRightResizeCursor);
}

void KeyMap::mouseDown(const MouseEvent& e) {
    dragging = boundary(e.position.x);
    if (dragging > 0) {
        original = instrument.zones[dragging].low;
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
    if (dragging > 0) {
        int note = 1;
        while (note < 127 && edge(note) + edge(note + 1) < 2.f * e.position.x) {
            ++note;
        }
        instrument.split(dragging, note);
        update(selected, false);
    }
}

void KeyMap::mouseUp(const MouseEvent&) {
    if (dragging > 0 && dragging < (int) instrument.zones.size() && original != instrument.zones[dragging].low) {
        changed();
    }
    dragging = -1;
}

}
