#include "UI/PerformanceKeyboard.h"

#include <UI/Properties/RotaryDial.h>
#include "CycleWordmark.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/LibraryIconRenderer.h"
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

String PerformanceKeyboardPanel::PatternPicker::getTooltip() {
    const auto current = getText().isEmpty() ? getTextWhenNothingSelected() : getText();
    return "Choose audition pattern (" + current + ")";
}

void PerformanceKeyboardPanel::PatternPicker::paint(Graphics& graphics) {
    const bool active = isPopupActive() || hasKeyboardFocus(true) || isMouseOver();
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    paintPanelOverlayButton(graphics, bounds, isMouseOver(), isPopupActive(),
            hasKeyboardFocus(true), isPopupActive());
    LibraryIconRenderer::paint(graphics, LibraryIcon::Patterns,
            bounds.withSizeKeepingCentre(24.f, 24.f).translated(-4.f, 0.f), active);
    graphics.setColour(active ? CanvasChromePalette::text : CanvasChromePalette::mutedText);
    const auto tip = bounds.getCentre().translated(12.f, 2.f);
    Path arrow;
    arrow.addTriangle(tip, tip.translated(-3.f, -4.f), tip.translated(3.f, -4.f));
    graphics.fillPath(arrow);
}

void PerformanceKeyboardPanel::AuditionRail::paint(Graphics& graphics) {
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(owner.noteButton.getY() - 9, 10.f, (float) getWidth() - 10.f);
}

void PerformanceKeyboardPanel::AuditionRail::resized() {
    auto bounds = getLocalBounds().withTrimmedBottom(8);
    auto buttons = bounds.reduced(6, 0);
    owner.picker.setBounds(buttons.removeFromBottom(32));
    buttons.removeFromBottom(4);
    owner.playButton.setBounds(buttons.removeFromBottom(32));
    buttons.removeFromBottom(4);
    owner.noteButton.setBounds(buttons.removeFromBottom(32));

    constexpr int rowHeight = 76;
    const int height = (1 + (int) owner.extraWheels.size()) * rowHeight;
    bounds.setBottom(jmax(0, buttons.getBottom() - 18));
    owner.controllerViewport.setBounds(bounds.removeFromBottom(height));
    const int width = getWidth() - (height > owner.controllerViewport.getHeight()
            ? owner.controllerViewport.getScrollBarThickness() : 0);
    owner.controllerStrip.setSize(jmax(0, width), height);
    auto rows = owner.controllerStrip.getLocalBounds();
    owner.modWheel.setBounds(rows.removeFromTop(rowHeight));
    for (auto& wheel : owner.extraWheels) {
        wheel->setBounds(rows.removeFromTop(rowHeight));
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

    waveform.setVisible(left.getWidth() >= 64);
    waveform.setBounds(left.reduced(6, 0));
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
            bounds.withSizeKeepingCentre(44.f, 44.f), (float) getValue() / 127.f, 0.f,
            { CanvasChromePalette::strongBorder, CanvasChromePalette::focus, CanvasChromePalette::mutedText,
              CanvasChromePalette::raisedSurface, CanvasChromePalette::strongBorder, CanvasChromePalette::text },
            isMouseOverOrDragging() || hasKeyboardFocus(false));
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(FontOptions(11.f));
    graphics.drawText(controllerNumber == 1 ? "MOD" : "CC " + String(controllerNumber),
            bounds.withY(2.f).withHeight(13.f), Justification::centred);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText(String(value()), bounds.withHeight(13.f).withBottomY(bounds.getBottom() - 2.f), Justification::centred);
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
