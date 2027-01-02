#include "UI/ClipEditor.h"

namespace Daw {

using namespace juce;

NormalisableRange<double> ClipEditor::gainRange() {
    NormalisableRange<double> scale(-96., 12., .1);
    scale.setSkewForCentre(-12.);
    return scale;
}

ClipEditor::ClipEditor(Session& owner, AudioPreview& preview) :
        session(owner)
    ,   waveforms(preview) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    addAndMakeVisible(listen);
    listen.setTooltip("Preview trimmed clip");
    listen.onClick = [this] { audition(); };
    addAndMakeVisible(keys);
    addAndMakeVisible(knob);
    knob.setName("Clip gain");
    knob.setSliderStyle(Slider::RotaryVerticalDrag);
    knob.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    knob.setNormalisableRange(gainRange());
    knob.setMouseDragSensitivity(300);
    knob.setDoubleClickReturnValue(true, 0.);
    knob.setScrollWheelEnabled(false);
    knob.setWantsKeyboardFocus(true);
    knob.setTooltip("Double-click for unity gain");
    knob.onValueChange = [this] {
        level.setText(String(knob.getValue(), 1), false);
        if (isTimerRunning()) {
            session.audition.setClipGain((float) knob.getValue());
        }
        if (knob.getThumbBeingDragged() < 0) {
            setGain(knob.getValue());
        }
    };
    knob.onDragEnd = [this] { setGain(knob.getValue()); };
    for (auto* field : { &start, &end, &level }) {
        addAndMakeVisible(field);
        field->setFont(FontOptions(15.f));
        field->setJustification(Justification::centredRight);
        field->setIndents(0, 0);
        field->setBorder(BorderSize<int>(0, 4, 0, 4));
        field->setInputRestrictions(8, field == &level ? "-0123456789." : "0123456789");
        field->setSelectAllWhenFocused(true);
        field->onFocusLost = [this, field] { enter(*field); };
        field->onReturnKey = [this] { grabKeyboardFocus(); };
        field->onEscapeKey = [this] {
            refresh();
            grabKeyboardFocus();
        };
    }
}

ClipEditor::~ClipEditor() {
    stop();
}

void ClipEditor::visibilityChanged() {
    if (!isVisible()) {
        stop();
        drag = Part::None;
    }
}

void ClipEditor::bind(Tree target, const Theme& theme, Colour colour) {
    const bool changed = clip != target;
    if (changed) {
        stop();
        drag = Part::None;
        clip = target;
    }
    if (changed || palette.mesa != theme.mesa) {
        palette = theme;
        keys.setBlackNoteLengthProportion(Amaranth::VectorKeyPainter::accidentalLength(palette.rollKeys));
        listen.setColour(TextButton::buttonColourId, palette.rulerSurface);
        listen.setColour(TextButton::textColourOffId, palette.copper);
        for (auto* field : { &start, &end, &level }) {
            field->setColour(TextEditor::textColourId, palette.text);
            field->setColour(TextEditor::backgroundColourId, palette.insetBackground);
            field->setColour(TextEditor::outlineColourId, Colours::transparentBlack);
            field->setColour(TextEditor::focusedOutlineColourId, palette.copper);
            field->setColour(TextEditor::highlightColourId, palette.areaSelection);
            field->setColour(TextEditor::highlightedTextColourId, palette.text);
            field->setColour(CaretComponent::caretColourId, palette.text);
            field->applyFontToAllText(field->getFont());
        }
    }
    tint = colour;
    if (!clip.isValid()) {
        return;
    }
    samples = clip["sourceFrames"];
    rate = clip["sourceRate"];
    listen.setEnabled(AudioAsset::from(clip) != nullptr);
    if (changed || (drag == Part::None && knob.getThumbBeingDragged() < 0
            && !start.hasKeyboardFocus(true) && !end.hasKeyboardFocus(true) && !level.hasKeyboardFocus(true))) {
        refresh();
    }
}

void ClipEditor::refresh() {
    if (!clip.isValid()) {
        return;
    }
    const auto range = Range<int>::withStartAndLength(clip["offsetFrames"], clip["durationFrames"]);
    if (range != window) {
        stop();
    }
    window = range;
    root = clip["rootNote"];
    const double gain = clip["gain"];
    knob.setValue(gain, dontSendNotification);
    level.setText(String(gain, 1), false);
    if (isTimerRunning()) {
        session.audition.setClipGain((float) gain);
    }
    showRange();
}

void ClipEditor::showRange() {
    start.setText(String(window.getStart()), false);
    end.setText(String(window.getEnd()), false);
    repaint();
}

void ClipEditor::commit(const var& change) {
    change.getDynamicObject()->setProperty("type", "setAudioClip");
    change.getDynamicObject()->setProperty("clipId", clip["id"]);
    const auto response = session.dispatch(change);
    if (!(bool) response["ok"]) {
        notice(response["message"]);
    }
    refresh();
}

void ClipEditor::setGain(double value) {
    if (clip.isValid() && std::abs(value - (double) clip["gain"]) > 1.e-6) {
        commit(object({ { "gain", value } }));
    }
}

void ClipEditor::setRoot(int note) {
    if (note != root && isPositiveAndBelow(note, 128)) {
        commit(object({ { "rootNote", note } }));
        if (root == note) {
            notice("Root note saved. Playback pitch stays the same.");
        }
    }
}

void ClipEditor::setWindow(Range<int> range) {
    if (range.getStart() != (int) clip["offsetFrames"] || range.getLength() != (int) clip["durationFrames"]) {
        stop();
        commit(object({ { "offsetFrames", range.getStart() }, { "durationFrames", range.getLength() } }));
    }
}

void ClipEditor::enter(TextEditor& field) {
    if (!clip.isValid() || !isVisible()) {
        return;
    }
    const auto text = field.getText();
    if (&field == &level) {
        const auto value = JSON::fromString(text);
        if ((value.isInt() || value.isDouble()) && (double) value >= -96. && (double) value <= 12.) {
            if (text != String((double) clip["gain"], 1)) {
                setGain((double) value);
            }
        } else {
            notice("Enter a gain between -96 and 12 dB");
        }
    } else {
        const int value = text.getIntValue();
        if (text.isNotEmpty() && &field == &start && value < window.getEnd()) {
            setWindow({ value, window.getEnd() });
        } else if (text.isNotEmpty() && &field == &end && value > window.getStart() && value <= samples) {
            setWindow({ window.getStart(), value });
        } else {
            notice("Set start before end, between 0 and " + String(samples) + " smp");
        }
    }
    refresh();
}

void ClipEditor::audition() {
    if (isTimerRunning()) {
        stop();
        return;
    }
    const auto asset = AudioAsset::from(clip);
    if (!asset) {
        return;
    }
    const auto error = session.startDevice();
    if (error.isNotEmpty()) {
        notice(error);
        return;
    }
    const double hz = session.audio().sampleRate();
    const double ratio = hz / rate;
    const auto audio = asset->atRate(hz);
    if (!audio) {
        notice(AudioAsset::memoryError);
        return;
    }
    session.audition.start(audio, hz,
            { roundToInt(window.getStart() * ratio), roundToInt(window.getEnd() * ratio) }, (float) knob.getValue());
    listen.show(Icon::Stop);
    startTimerHz(50);
}

void ClipEditor::stop() {
    if (isTimerRunning()) {
        stopTimer();
        session.audition.stop();
        cursor = -1;
        listen.show(Icon::Play);
        repaint(wave);
    }
}

void ClipEditor::timerCallback() {
    const int pos = session.audition.position();
    if (pos < 0) {
        stop();
        return;
    }
    cursor = roundToInt(pos * rate / session.audio().sampleRate());
    repaint(wave);
}

int ClipEditor::xAt(int sample) const {
    return wave.getX() + roundToInt((double) sample * wave.getWidth() / samples);
}

ClipEditor::Part ClipEditor::hit(Point<int> point) const {
    if (!wave.expanded(10, 0).contains(point)) {
        return Part::None;
    }
    const int left = point.x - xAt(window.getStart());
    const int right = xAt(window.getEnd()) - point.x;
    if (std::abs(left) <= 10 && std::abs(right) <= 10) {
        if (point.y < wave.getY() + 28) {
            return Part::Start;
        }
        if (point.y >= wave.getBottom() - 28) {
            return Part::End;
        }
        return Part::Window;
    }
    if (std::abs(left) <= 10) {
        return Part::Start;
    }
    if (std::abs(right) <= 10) {
        return Part::End;
    }
    return left > 0 && right > 0 ? Part::Window : Part::None;
}

void ClipEditor::mouseMove(const MouseEvent& e) {
    const auto part = hit(e.getPosition());
    setMouseCursor(part == Part::None ? MouseCursor::NormalCursor
            : part == Part::Window ? MouseCursor::DraggingHandCursor : MouseCursor::LeftRightResizeCursor);
}

void ClipEditor::mouseDown(const MouseEvent& e) {
    drag = hit(e.getPosition());
    anchor = e.x;
    fine = e.mods.isAltDown();
    original = window;
    repaint(wave);
}

void ClipEditor::mouseDrag(const MouseEvent& e) {
    if (drag == Part::None) {
        return;
    }
    stop();
    if (fine != e.mods.isAltDown()) {
        fine = e.mods.isAltDown();
        anchor = e.x;
        original = window;
    }
    const int dx = jlimit(-wave.getWidth(), wave.getWidth(), e.x - anchor);
    const int delta = fine ? dx : roundToInt(dx * (double) samples / wave.getWidth());
    const int first = original.getStart();
    const int last = original.getEnd();
    if (drag == Part::Start) {
        window = { jlimit(0, last - 1, first + delta), last };
    } else if (drag == Part::End) {
        window = { first, jlimit(first + 1, samples, last + delta) };
    } else {
        window = original.movedToStartAt(jlimit(0, samples - original.getLength(), first + delta));
    }
    showRange();
}

void ClipEditor::mouseUp(const MouseEvent&) {
    if (drag != Part::None) {
        drag = Part::None;
        setWindow(window);
        repaint(wave);
    }
}

bool ClipEditor::keyPressed(const KeyPress& key) {
    if (drag != Part::None && key == KeyPress::escapeKey) {
        drag = Part::None;
        refresh();
        return true;
    }
    return false;
}

}
