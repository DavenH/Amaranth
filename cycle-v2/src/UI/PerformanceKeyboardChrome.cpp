#include "UI/PerformanceKeyboard.h"

#include "CycleWordmark.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/ReferenceWaveformPreview.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

PerformanceKeyboardPanel::PatternButton::PatternButton(Action buttonAction) :
        action(buttonAction) {
    setTitle(action == Action::Play ? "Play MIDI pattern"
            : action == Action::Record ? "Record MIDI pattern" : "Edit MIDI pattern");
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void PerformanceKeyboardPanel::PatternButton::paintButton(
        Graphics& graphics, bool hovered, bool down) {
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    const bool active = getToggleState();
    paintPanelOverlayButton(graphics, bounds, hovered, down,
            hasKeyboardFocus(false), active);
    graphics.setColour(active && action == Action::Record
            ? Colour(0xffef6a6a) : CanvasChromePalette::text);
    const auto icon = bounds.withSizeKeepingCentre(14.f, 14.f);
    if (active && action != Action::Edit) {
        graphics.fillRoundedRectangle(icon.reduced(2.f), 1.f);
    } else if (action == Action::Play) {
        Path triangle;
        triangle.addTriangle(icon.getX() + 2.f, icon.getY(),
                icon.getRight(), icon.getCentreY(), icon.getX() + 2.f, icon.getBottom());
        graphics.fillPath(triangle);
    } else if (action == Action::Record) {
        graphics.drawEllipse(icon.reduced(1.f), 1.3f);
    } else {
        graphics.drawVerticalLine(roundToInt(icon.getX()), icon.getY(), icon.getBottom());
        for (int row = 0; row < 3; ++row) {
            const float y = icon.getY() + 1.f + row * 5.f;
            const float x = icon.getX() + 4.f + (row % 2) * 3.f;
            graphics.fillRoundedRectangle(x, y, row == 1 ? 6.f : 4.f, 2.f, 0.5f);
        }
    }
}

PerformanceKeyboardPanel::MidiToggle::MidiToggle() :
        Button("MIDI pattern and controllers")
    ,   wordmark(ImageCache::getFromMemory(cycleWordmark, sizeof(cycleWordmark))) {
    setName("PerformanceKeyboard.MidiControls");
    setTooltip("Show MIDI pattern and controllers");
    setClickingTogglesState(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void PerformanceKeyboardPanel::MidiToggle::paintButton(
        Graphics& graphics, bool highlighted, bool down) {
    const auto bounds = getLocalBounds().toFloat();
    const bool focused = hasKeyboardFocus(false);
    const bool active = highlighted || down || focused;
    if (!getToggleState()) {
        graphics.setImageResamplingQuality(Graphics::highResamplingQuality);
        graphics.drawImage(wordmark, bounds, RectanglePlacement::centred);
    }
    if (getToggleState() || active) {
        graphics.setColour(active ? CanvasChromePalette::text : CanvasChromePalette::mutedText);
        WorkspaceDock::paintIcon(graphics, bounds.withLeft(bounds.getRight() - 24.f),
                getToggleState() ? WorkspaceDockIcon::ChevronRight : WorkspaceDockIcon::ChevronLeft);
    }
    if (focused) {
        graphics.setColour(CanvasChromePalette::focus);
        graphics.drawRoundedRectangle(bounds.reduced(0.5f), CanvasChromeMetrics::controlCornerRadius,
                CanvasChromeMetrics::focusRingWidth);
    }
}

void PerformanceKeyboardPanel::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(getHeight() - 1, 0.f, (float) getWidth());
    if (midiControlsVisible()) {
        const auto actions = playBounds().getUnion(editBounds());
        graphics.setColour(CanvasChromePalette::mutedText);
        graphics.setFont(FontOptions(10.f));
        graphics.drawText("MIDI pattern", actions.withY(3.f).withHeight(12.f), Justification::centred);
    }
}

void PerformanceKeyboardPanel::resized() {
    constexpr int octaveSpace = 60;
    constexpr int preferredWidth = PerformanceKeyboard::whiteKeyCount * 24 + octaveSpace;
    constexpr int minimumWidth = PerformanceKeyboard::whiteKeyCount * 10 + octaveSpace;
    const int spare = jmax(0, getWidth() - minimumWidth);
    constexpr int minimumWaveSpace = 168;
    constexpr int minimumMidiSpace = 248;
    const int wing = jmin(spare / 2, jmax(minimumWaveSpace, (getWidth() - preferredWidth) / 2));
    const bool showMidi = midiControlsVisible();
    const int rightWidth = jmin(spare, jmax(showMidi ? minimumMidiSpace : wing,
            getWidth() - preferredWidth - wing));
    auto keys = getLocalBounds().reduced(0, 3);
    auto right = keys.removeFromRight(rightWidth);
    const auto left = keys.removeFromLeft(jmin(wing, spare - rightWidth));
    octaveDown.setBounds(keys.removeFromLeft(28));
    octaveUp.setBounds(keys.removeFromRight(28));
    keyboard.setBounds(keys.reduced(2, 0));

    // Keep a simple ratio to the density grid as the space beside the keys changes.
    int waveformWidth = 0;
    for (const int divisor : { 2, 3, 4, 6 }) {
        const int width = waveformHeatColumns / divisor;
        if (width <= left.getWidth() * 4 / 5) {
            waveformWidth = width;
            break;
        }
    }
    waveform.setVisible(waveformWidth > 0);
    waveform.setBounds(left.withSizeKeepingCentre(
            waveformWidth + 2 * ReferenceWaveformView::shadowMargin, left.getHeight()));

    playButton.setVisible(showMidi);
    recordButton.setVisible(showMidi);
    editButton.setVisible(showMidi);
    controllerViewport.setVisible(showMidi);
    if (showMidi) {
        layoutMidiControls(right);
    } else {
        midiToggle.setBounds(right.withSizeKeepingCentre(jlimit(0, 240, right.getWidth() - 8), getHeight()));
        controllerViewport.setBounds({});
    }
}

void PerformanceKeyboardPanel::layoutMidiControls(Rectangle<int> area) {
    constexpr int buttonSpace = 156;
    const int dialSpace = jlimit(1, 5, (area.getWidth() - buttonSpace) / 44) * 44;
    auto controls = area.withSizeKeepingCentre(buttonSpace + dialSpace, area.getHeight());
    controls.removeFromLeft(8);
    auto actions = controls.removeFromLeft(104);
    const int actionY = jmax(16, (getHeight() - 28) / 2 + 5);
    playButton.setBounds(actions.getX(), actionY, 28, 28);
    recordButton.setBounds(actions.getX() + 38, actionY, 28, 28);
    editButton.setBounds(actions.getX() + 76, actionY, 28, 28);
    controls.removeFromLeft(12);
    controllerViewport.setBounds(controls.removeFromLeft(dialSpace).withY(2).withHeight(getHeight() - 4));
    midiToggle.setBounds(controls.removeFromRight(24));
    const int dialCount = 1 + (int) extraWheels.size();
    controllerStrip.mappedSlots = dialCount;
    controllerStrip.setSize(jmax(dialSpace, dialCount * 44), jmax(0, controllerViewport.getHeight() - 3));
    controllerStrip.repaint();
    modWheel.setBounds(0, 0, 44, controllerStrip.getHeight());
    for (size_t index = 0; index < extraWheels.size(); ++index) {
        extraWheels[index]->setBounds((int) (index + 1) * 44, 0, 44, controllerStrip.getHeight());
    }
}

void PerformanceKeyboardPanel::ControllerStrip::paint(Graphics& graphics) {
    graphics.setColour(CanvasChromePalette::strongBorder.withMultipliedAlpha(0.5f));
    for (int slot = mappedSlots; slot < 5; ++slot) {
        const float x = (float) (slot * 44);
        graphics.drawEllipse(x + 9.f, 2.f, 26.f, 26.f, 1.5f);
        graphics.drawHorizontalLine(34, x + 19.f, x + 25.f);
    }
}

PerformanceKeyboardPanel::ModWheel::ModWheel(int controller) :
        controllerNumber(controller) {
    setName(controller == 1 ? "PerformanceKeyboard.ModWheel"
            : "PerformanceKeyboard.CC" + String(controller));
    setSliderStyle(Slider::RotaryVerticalDrag);
    setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    setRange(0, 127, 1);
    setMouseDragSensitivity(32);
    setVelocityBasedMode(false);
    setVelocityModeParameters(0.1, 1, 0.0, false);
    setWantsKeyboardFocus(true);
    setMouseCursor(MouseCursor::UpDownResizeCursor);
}

void PerformanceKeyboardPanel::ModWheel::mouseDown(const MouseEvent& event) {
    setMouseDragSensitivity(event.mods.isShiftDown() ? 2540 : 32);
    Slider::mouseDown(event);
}

void PerformanceKeyboardPanel::ModWheel::setValue(int nextValue, bool notify) {
    Slider::setValue(nextValue, notify ? sendNotificationSync : dontSendNotification);
}

void PerformanceKeyboardPanel::ModWheel::valueChanged() {
    repaint();
    if (onValueChanged) {
        onValueChanged(value());
    }
}

void PerformanceKeyboardPanel::ModWheel::startedDragging() {
    if (onGestureStarted) {
        onGestureStarted();
    }
}

void PerformanceKeyboardPanel::ModWheel::stoppedDragging() {
    if (onGestureEnded) {
        onGestureEnded();
    }
}

bool PerformanceKeyboardPanel::ModWheel::keyPressed(const KeyPress& key) {
    const int code = key.getKeyCode();
    if (code == KeyPress::homeKey || code == KeyPress::endKey) {
        setValue(code == KeyPress::homeKey ? 0 : 127, true);
        return true;
    }
    if (code == KeyPress::upKey || code == KeyPress::rightKey
            || code == KeyPress::downKey || code == KeyPress::leftKey) {
        setValue(value() + (code == KeyPress::upKey || code == KeyPress::rightKey ? 1 : -1), true);
        return true;
    }
    return false;
}

String PerformanceKeyboardPanel::ModWheel::getTooltip() {
    return (controllerNumber == 1 ? String("MOD") : "MIDI CC " + String(controllerNumber))
            + ": " + String(value()) + " / 127. Drag to adjust; Shift for fine control.";
}

void PerformanceKeyboardPanel::ModWheel::paint(Graphics& graphics) {
    constexpr float start = MathConstants<float>::pi * 1.25f;
    constexpr float end = MathConstants<float>::pi * 2.75f;
    const float angle = start + (end - start) * (float) getValue() / 127.f;
    const Rectangle<float> dial((getWidth() - 26.f) * 0.5f, 2.f, 26.f, 26.f);
    const auto centre = dial.getCentre();
    Path track;
    track.addCentredArc(centre.x, centre.y, 12.f, 12.f, 0.f, start, end, true);
    graphics.setColour(CanvasChromePalette::strongBorder);
    graphics.strokePath(track, PathStrokeType(2.4f, PathStrokeType::curved, PathStrokeType::rounded));
    Path fill;
    fill.addCentredArc(centre.x, centre.y, 12.f, 12.f, 0.f, start, angle, true);
    graphics.setColour(Colour(0xff34d3df));
    graphics.strokePath(fill, PathStrokeType(2.4f, PathStrokeType::curved, PathStrokeType::rounded));
    graphics.setColour(CanvasChromePalette::text);
    graphics.drawLine(Line<float>(centre.getPointOnCircumference(5.f, angle),
            centre.getPointOnCircumference(9.f, angle)), 1.4f);
    graphics.setFont(FontOptions(9.f));
    graphics.drawText(controllerNumber == 1 ? "MOD" : "CC " + String(controllerNumber),
            Rectangle<float>(0.f, 29.f, (float) getWidth(), 10.f), Justification::centred);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText(String(value()), Rectangle<float>(0.f, 39.f, (float) getWidth(), 10.f),
            Justification::centred);
    if (hasKeyboardFocus(false)) {
        graphics.setColour(CanvasChromePalette::focus);
        graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 3.f, 1.f);
    }
}

PerformanceKeyboardPanel::OctaveButton::OctaveButton(bool advancesOctave) :
        Button      (advancesOctave ? "Next keyboard octave" : "Previous keyboard octave")
    ,   advances    (advancesOctave) {
    setName(advances ? "PerformanceKeyboard.OctaveUp" : "PerformanceKeyboard.OctaveDown");
    setMouseCursor(MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
}

void PerformanceKeyboardPanel::OctaveButton::paintButton(
        Graphics& graphics,
        bool highlighted,
        bool down) {
    const Rectangle<float> bounds = getLocalBounds().toFloat().reduced(0.5f);
    const bool focused = hasKeyboardFocus(true);
    if (highlighted || down) {
        graphics.setColour(CanvasChromePalette::raisedSurface.withAlpha(down ? 0.9f : 0.5f));
        graphics.fillRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius);
    }
    if (focused) {
        graphics.setColour(CanvasChromePalette::focus);
        graphics.drawRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius,
                CanvasChromeMetrics::focusRingWidth);
    }
    graphics.setColour(highlighted || down || focused
            ? CanvasChromePalette::text : CanvasChromePalette::mutedText);
    WorkspaceDock::paintIcon(graphics, bounds,
            advances ? WorkspaceDockIcon::ChevronRight : WorkspaceDockIcon::ChevronLeft);
}


}
