#include "UI/PerformanceKeyboard.h"

#include <UI/Properties/RotaryDial.h>
#include "CycleWordmark.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/ReferenceWaveformPreview.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

PerformanceKeyboardPanel::PatternButton::PatternButton(Action buttonAction) :
        action(buttonAction) {
    setTitle(action == Action::Note ? "Audition note" : "Audition pattern");
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void PerformanceKeyboardPanel::PatternButton::paintButton(
        Graphics& graphics, bool hovered, bool down) {
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    const bool active = getToggleState();
    paintPanelOverlayButton(graphics, bounds, hovered, down,
            hasKeyboardFocus(false), active);
    graphics.setColour(isEnabled() ? CanvasChromePalette::text : CanvasChromePalette::strongBorder);
    const bool pattern = action == Action::Pattern;
    const auto icon = bounds.withSizeKeepingCentre(14.f, 14.f).translated(pattern ? -4.f : 0.f, 0.f);
    if (active) {
        graphics.fillRoundedRectangle(icon.reduced(1.f), 1.f);
    } else {
        Path triangle;
        triangle.addTriangle(icon.getX() + 2.f, icon.getY(),
                icon.getRight(), icon.getCentreY(), icon.getX() + 2.f, icon.getBottom());
        graphics.fillPath(triangle);
    }
    if (pattern) {
        for (int i = 0; i < 3; ++i) {
            graphics.fillRoundedRectangle(icon.getRight() + (i == 1 ? 4.f : 1.f),
                    icon.getY() - 3.f + i * 3.f, 5.f, 1.7f, 0.4f);
        }
    }
}

void PerformanceKeyboardPanel::AuditionRail::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawVerticalLine(0, 0.f, (float) getHeight());
    graphics.drawHorizontalLine(100, 10.f, (float) getWidth() - 10.f);
    graphics.setFont(FontOptions(11.f).withStyle("Bold"));
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText("AUDITION", 0, 6, getWidth(), 17, Justification::centred);
    graphics.drawText("MIDI CC", 0, 107, getWidth(), 17, Justification::centred);
}

void PerformanceKeyboardPanel::AuditionRail::resized() {
    auto row = getLocalBounds().reduced(8, 0).withY(26).withHeight(32);
    owner.noteButton.setBounds(row.removeFromLeft(row.getWidth() / 2).withTrimmedRight(2));
    owner.playButton.setBounds(row.withTrimmedLeft(2));
    owner.picker.setBounds(8, 64, jmax(0, getWidth() - 16), 28);
    owner.controllerViewport.setBounds(getLocalBounds().withTrimmedTop(129));
    const int count = 1 + (int) owner.extraWheels.size();
    const int width = jmax(0, (getWidth() - 6) / 2);
    owner.controllerStrip.setSize(width * 2, ((count + 1) / 2) * 76);
    owner.modWheel.setBounds(0, 0, width, 76);
    for (int index = 1; index < count; ++index) {
        owner.extraWheels[(size_t) index - 1]->setBounds(index % 2 * width, index / 2 * 76, width, 76);
    }
}

void PerformanceKeyboardPanel::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(getHeight() - 1, 0.f, (float) getWidth());
    const auto area = getLocalBounds().withTrimmedLeft(octaveUp.getRight()).reduced(8, 0);
    if (wordmark.isNull()) {
        wordmark = ImageCache::getFromMemory(cycleWordmark, sizeof(cycleWordmark));
    }
    graphics.setImageResamplingQuality(Graphics::highResamplingQuality);
    graphics.drawImage(wordmark, area.toFloat(), RectanglePlacement::centred);
}

void PerformanceKeyboardPanel::resized() {
    constexpr int octaveSpace = 60;
    constexpr int preferredWidth = PerformanceKeyboard::whiteKeyCount * 24 + octaveSpace;
    constexpr int minimumWidth = PerformanceKeyboard::whiteKeyCount * 10 + octaveSpace;
    const int spare = jmax(0, getWidth() - minimumWidth);
    constexpr int minimumWaveSpace = 168;
    const int wing = jmin(spare / 2, jmax(minimumWaveSpace, (getWidth() - preferredWidth) / 2));
    auto keys = getLocalBounds().reduced(0, 3);
    keys.removeFromRight(jmax(wing, getWidth() - preferredWidth - wing));
    const auto left = keys.removeFromLeft(wing);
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
    const auto bounds = getLocalBounds().toFloat();
    Amaranth::Properties::paintRotaryDial(graphics,
            bounds.withSizeKeepingCentre(44.f, 44.f).withY(1.f), (float) getValue() / 127.f, 0.f,
            { CanvasChromePalette::strongBorder, CanvasChromePalette::focus, CanvasChromePalette::mutedText,
              CanvasChromePalette::raisedSurface, CanvasChromePalette::strongBorder, CanvasChromePalette::text },
            isMouseOverOrDragging() || hasKeyboardFocus(false));
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(FontOptions(11.f));
    graphics.drawText(controllerNumber == 1 ? "MOD" : "CC " + String(controllerNumber),
            bounds.withY(45.f).withHeight(13.f), Justification::centred);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText(String(value()), bounds.withY(58.f).withHeight(13.f), Justification::centred);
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
