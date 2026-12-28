#include "UI/ClipEditor.h"
#include "Midi/VectorKey.h"

namespace Daw {

using namespace juce;

static String pitchName(int note) {
    return MidiMessage::getMidiNoteName(note, true, true, 4);
}

ClipEditor::Keys::Keys(ClipEditor& parent) :
        KeyboardComponentBase(horizontalKeyboard)
    ,   editor(parent) {
    setName("Root note");
    setWantsKeyboardFocus(true);
    setAvailableRange(0, 127);
    setScrollButtonsVisible(false);
    setBlackNoteLengthProportion(0.61f);
    setBlackNoteWidthProportion(0.66f);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void ClipEditor::Keys::mouseMove(const MouseEvent& e) {
    const int note = getNoteAndVelocityAtPosition(e.position).note;
    if (note != hover) {
        hover = note;
        repaint();
    }
}

void ClipEditor::Keys::mouseExit(const MouseEvent&) {
    hover = -1;
    repaint();
}

void ClipEditor::Keys::mouseDown(const MouseEvent& e) {
    editor.setRoot(getNoteAndVelocityAtPosition(e.position).note);
}

bool ClipEditor::Keys::keyPressed(const KeyPress& key) {
    const int step = key.getModifiers().isShiftDown() ? 12 : 1;
    if (key.isKeyCode(KeyPress::leftKey) || key.isKeyCode(KeyPress::rightKey)) {
        editor.setRoot(editor.root + (key.isKeyCode(KeyPress::leftKey) ? -step : step));
        return true;
    }
    return false;
}

void ClipEditor::Keys::drawKeyboardBackground(Graphics& g, Rectangle<float> area) {
    g.setColour(editor.palette.divider);
    g.fillRect(area);
}

void ClipEditor::Keys::drawWhiteKey(int note, Graphics& g, Rectangle<float> area) {
    drawKey(note, g, area, false);
}

void ClipEditor::Keys::drawBlackKey(int note, Graphics& g, Rectangle<float> area) {
    drawKey(note, g, area, true);
}

void ClipEditor::Keys::drawKey(int note, Graphics& g, Rectangle<float> area, bool black) {
    const auto& p = editor.palette;
    const bool active = note == editor.root;
    const auto ivory = p.mesa ? Colour(0xfffff4dd) : Colour(0xffcfdae0);
    const auto dark = p.mesa ? Colour(0xff40352e) : Colour(0xff17212c);
    const Amaranth::VectorKeyPalette colours { ivory.darker(0.12f), ivory, dark.brighter(0.14f), dark,
            p.copper.brighter(0.24f), p.copper, p.periwinkle, p.periwinkle };
    Amaranth::paintVectorKey(g, area, colours, black, active, note == hover);
    if (active) {
        g.setColour(p.inkOn(p.copper));
        g.fillEllipse(area.getCentreX() - 2.f, area.getBottom() - 10.f, 4.f, 4.f);
    } else if (note % 12 == 0 && note != 0) {
        g.setColour(dark);
        if (area.getWidth() < 13.f) {
            g.fillEllipse(area.getCentreX() - 1.5f, area.getBottom() - 9.f, 3.f, 3.f);
        } else {
            g.setFont(FontOptions(10.f, Font::bold));
            g.drawText(pitchName(note), area.removeFromBottom(17.f), Justification::centred);
        }
    }
}

void ClipEditor::Gain::paint(Graphics& g) {
    const auto& p = editor.palette;
    const auto centre = getLocalBounds().toFloat().getCentre();
    const float radius = 0.5f * jmin(getWidth(), getHeight()) - 4.f;
    const float limit = MathConstants<float>::pi * 0.78f;
    auto angle = [&](double db) { return limit * (2.f * (float) valueToProportionOfLength(db) - 1.f); };
    const float position = angle(getValue());
    auto arc = [&](float a, float b, Colour colour) {
        Path path;
        path.addCentredArc(centre.x, centre.y, radius, radius, 0.f, a, b, true);
        g.setColour(colour);
        g.strokePath(path, PathStrokeType(3.f, PathStrokeType::curved, PathStrokeType::rounded));
    };
    arc(-limit, limit, p.border);
    arc(-limit, position, p.copper);
    g.setColour(p.mutedText);
    g.drawLine({ centre.getPointOnCircumference(radius - 2.f, angle(0.)),
            centre.getPointOnCircumference(radius + 3.f, angle(0.)) }, 1.5f);
    const auto dial = getLocalBounds().toFloat().reduced(8.f);
    g.setColour(p.raisedSurface);
    g.fillEllipse(dial);
    g.setColour(isMouseOverOrDragging() || hasKeyboardFocus(true) ? p.copper : p.strongBorder);
    g.drawEllipse(dial, 1.f);
    g.setColour(p.text);
    g.drawLine({ centre.getPointOnCircumference(4.f, position),
            centre.getPointOnCircumference(radius - 6.f, position) }, 2.5f);
}

void ClipEditor::resized() {
    auto body = getLocalBounds().reduced(14, 0);
    auto top = body.removeFromTop(42).reduced(0, 9);
    listen.setBounds(top.removeFromLeft(48).expanded(0, 3));
    top.removeFromRight(35);
    end.setBounds(top.removeFromRight(82));
    top.removeFromRight(89);
    start.setBounds(top.removeFromRight(82));
    top.removeFromRight(62);
    duration = top.removeFromRight(105);
    const int width = body.getWidth() - 236;
    const float unit = width / 75.f;
    const int height = 2 * jlimit(28, jmin(63, getHeight() / 6), roundToInt(2.5f * unit));
    auto bottom = body.removeFromBottom(height + 24).reduced(0, 12);
    keys.setKeyWidth(unit);
    keys.setBounds(bottom.removeFromRight(width));
    pitch = bottom.removeFromRight(82).withSizeKeepingCentre(82, 48);
    knob.setBounds(bottom.removeFromLeft(58).withSizeKeepingCentre(58, 58));
    bottom.removeFromLeft(4);
    gainTitle = bottom.withSizeKeepingCentre(bottom.getWidth(), 48).removeFromTop(24);
    level.setBounds(gainTitle.translated(0, 24).withWidth(55));
    wave = body;
}

void ClipEditor::paint(Graphics& g) {
    g.fillAll(palette.surface);
    g.setFont(FontOptions(16.f, Font::bold));
    g.setColour(palette.text);
    auto title = duration.withLeft(listen.getRight() + 8).withRight(duration.getX() - 10);
    g.drawText(clip["name"].toString(), title, Justification::centredLeft);
    g.setFont(FontOptions(14.f));
    g.setColour(palette.mutedText);
    g.drawText(String(window.getLength() / rate, 3) + " s", duration, Justification::centredRight);
    for (auto* field : { &start, &end }) {
        const auto box = field->getBounds();
        g.drawText(field->getName(), box.translated(-52, 0).withWidth(45), Justification::centredRight);
        g.drawText("smp", box.withX(box.getRight() + 5).withWidth(30), Justification::centredLeft);
    }
    g.drawText("Gain", gainTitle, Justification::centredLeft);
    g.drawText("dB", level.getBounds().withX(level.getRight() + 5).withWidth(25), Justification::centredLeft);
    g.drawText("Root note", pitch.withHeight(24), Justification::centred);
    g.setFont(FontOptions(16.f, Font::bold));
    g.setColour(palette.text);
    g.drawText(pitchName(root), pitch.withTrimmedTop(24), Justification::centred);
    paintSource(g);
}

void ClipEditor::paintSource(Graphics& g) {
    g.setColour(palette.canvasBackground);
    g.fillRect(wave);
    const auto asset = AudioAsset::from(clip);
    if (!asset) {
        g.setColour(palette.destructive);
        g.drawText("Missing or changed source  " + clip["audioPath"].toString(), wave, Justification::centred);
        return;
    }
    const int left = xAt(window.getStart());
    const int right = xAt(window.getEnd());
    const auto active = wave.withLeft(left).withWidth(jmax(1, right - left));
    g.setColour(tint.withAlpha(0.08f));
    g.fillRect(active);
    g.setColour(palette.border.withAlpha(0.5f));
    g.drawHorizontalLine(wave.getCentreY(), (float) wave.getX(), (float) wave.getRight());
    waveforms.paint(g, asset, wave, tint, 0., samples / (double) wave.getWidth(), 1.f);
    g.setColour(palette.canvasBackground.withAlpha(0.72f));
    g.fillRect(wave.withRight(left));
    g.fillRect(wave.withLeft(right));
    g.setColour(tint);
    g.drawRect(active);
    auto handle = [&](int x, int y, Part part) {
        const auto colour = drag == part || drag == Part::Window ? palette.text : tint;
        g.setColour(colour);
        g.fillRect(x - 1, wave.getY(), 2, wave.getHeight());
        g.fillRoundedRectangle((float) x - 8.f, (float) y, 16.f, 28.f, 3.f);
        g.setColour(palette.inkOn(colour));
        g.fillRect(x - 2, y + 7, 1, 14);
        g.fillRect(x + 1, y + 7, 1, 14);
    };
    handle(left, wave.getY(), Part::Start);
    handle(right, wave.getBottom() - 28, Part::End);
    if (cursor >= 0) {
        g.setColour(palette.text);
        g.fillRect(xAt(cursor), wave.getY(), 1, wave.getHeight());
    }
}

}
