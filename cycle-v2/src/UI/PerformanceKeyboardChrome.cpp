#include "UI/PerformanceKeyboard.h"

#include <UI/HeadingFont.h>
#include <UI/Properties/RotaryDial.h>
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/LibraryIconRenderer.h"
#include "UI/NodeCanvasViewport.h"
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
            bounds.withSizeKeepingCentre(24.f, 24.f).translated(-3.f, 0.f), active);
    graphics.setColour(active ? CanvasChromePalette::text : CanvasChromePalette::mutedText);
    const auto tip = bounds.getCentre().translated(11.f, 2.f);
    Path arrow;
    arrow.addTriangle(tip, tip.translated(-3.f, -4.f), tip.translated(3.f, -4.f));
    graphics.fillPath(arrow);
}

void PerformanceKeyboardPanel::layoutControllers(const NodeCanvasViewport& viewport,
        Rectangle<int> area, Rectangle<float> editor) {
    controls.layout(viewport, area);
    controls.setVisible(!area.isEmpty() && editor.isEmpty());
}

int PerformanceKeyboardPanel::ControllerNode::columns() const {
    return jmin(4, 1 + (int) owner.extraWheels.size());
}

int PerformanceKeyboardPanel::ControllerNode::rows() const {
    return 1 + (int) owner.extraWheels.size() / columns();
}

void PerformanceKeyboardPanel::ControllerNode::layout(const NodeCanvasViewport& viewport, Rectangle<int> area) {
    canvas = &viewport;
    const Point<int> size { columns() * 46 + 2, 21 + jmin(rows(), maxRows) * cellHeight };
    if (!anchor || (!moved && (area != available || size != getLocalBounds().getBottomRight()))) {
        const auto start = owner.controllerPosition ? owner.controllerPosition(area, size)
                : Point<int>(area.getX(), area.getBottom() - size.y);
        anchor = viewport.toWorld(start.toFloat());
        moved = false;
    }
    available = area;
    const auto position = viewport.toScreen(*anchor).roundToInt();
    setBounds(Rectangle<int>(position.x, position.y, size.x, size.y).constrainedWithin(area));
}

void PerformanceKeyboardPanel::ControllerNode::mouseDown(const MouseEvent&) {
    dragOrigin = getPosition();
}

void PerformanceKeyboardPanel::ControllerNode::mouseDrag(const MouseEvent& event) {
    if (canvas == nullptr || !event.mouseWasDraggedSinceMouseDown()) {
        return;
    }
    const auto position = dragOrigin + event.getOffsetFromDragStart();
    setBounds(getBounds().withPosition(position).constrainedWithin(available));
    anchor = canvas->toWorld(getPosition().toFloat());
    moved = true;
}

void PerformanceKeyboardPanel::ControllerNode::paint(Graphics& graphics) {
    auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    graphics.setColour(CanvasChromePalette::surface);
    graphics.fillRoundedRectangle(bounds, 5.f);
    graphics.setColour(CanvasChromePalette::raisedSurface);
    graphics.fillRoundedRectangle(bounds.withHeight(17.f), 5.f);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawRoundedRectangle(bounds, 5.f, 1.f);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(10.5f));
    graphics.drawText("MIDI", bounds.withHeight(17.f).withTrimmedLeft(5.f), Justification::centredLeft);
    graphics.setColour(CanvasChromePalette::mutedText);
    for (int i = 0; i < 3; ++i) {
        graphics.fillEllipse(bounds.getRight() - 15.f + i * 4.f, 8.f, 2.f, 2.f);
    }
}

void PerformanceKeyboardPanel::ControllerNode::resized() {
    const int count = 1 + (int) owner.extraWheels.size();
    const int across = columns();
    const int height = rows() * cellHeight;
    auto bounds = getLocalBounds().withTrimmedTop(18).withTrimmedBottom(3).reduced(1, 0);
    owner.controllerViewport.setBounds(bounds);
    const int width = bounds.getWidth() - (height > bounds.getHeight()
            ? owner.controllerViewport.getScrollBarThickness() : 0);
    owner.controllerStrip.setSize(jmax(0, width), height);
    const int cell = jmax(0, width / across);
    owner.modWheel.setBounds(0, 0, cell, cellHeight);
    for (int i = 1; i < count; ++i) {
        owner.extraWheels[(size_t) i - 1]->setBounds(i % across * cell, i / across * cellHeight, cell, cellHeight);
    }
}

void PerformanceKeyboardPanel::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(getHeight() - 1, 0.f, (float) getWidth());
}

void PerformanceKeyboardPanel::resized() {
    constexpr int playWidth = 112;
    constexpr int octaveWidth = 56;
    constexpr int keyMinimum = PerformanceKeyboard::whiteKeyCount * 10;
    constexpr int keyMaximum = PerformanceKeyboard::whiteKeyCount * 24;
    const int spare = jmax(0, getWidth() - playWidth - octaveWidth - keyMinimum);
    auto row = getLocalBounds().reduced(0, 3);
    constexpr int waveInset = 6;
    const int waveWidth = jmin(spare, getWidth() / 6, 160 + 2 * waveInset);
    const auto preview = row.removeFromRight(waveWidth >= 64 + 2 * waveInset ? waveWidth : 0);
    waveform.setVisible(!preview.isEmpty());
    waveform.setBounds(preview.reduced(waveInset, 0));

    // Centre the play buttons, keys and octave pair together between the patch and preview.
    const int freeWidth = row.getWidth() - playWidth - octaveWidth;
    const int gap = jlimit(0, 6, (freeWidth - keyMinimum) / 8);
    const int margin = jmax(3 * gap, (freeWidth - keyMaximum) / 2 - gap);
    row.reduce(margin, 0);
    auto transport = row.removeFromLeft(playWidth).withSizeKeepingCentre(104, 34);
    noteButton.setBounds(transport.removeFromLeft(32));
    transport.removeFromLeft(4);
    playButton.setBounds(transport.removeFromLeft(32));
    transport.removeFromLeft(4);
    picker.setBounds(transport);
    octaveUp.setBounds(row.removeFromRight(28));
    octaveDown.setBounds(row.removeFromRight(28));
    keyboard.setBounds(row.reduced(gap, 0));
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
            bounds.withSizeKeepingCentre(34.f, 34.f), (float) getValue() / 127.f, 0.f,
            { CanvasChromePalette::strongBorder, CanvasChromePalette::focus, CanvasChromePalette::mutedText,
              CanvasChromePalette::raisedSurface, CanvasChromePalette::strongBorder, CanvasChromePalette::text },
            isMouseOverOrDragging() || hasKeyboardFocus(false));
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(10.f));
    graphics.drawText(controllerNumber == 1 ? "MOD" : "CC " + String(controllerNumber),
            bounds.withY(0.f).withHeight(13.f), Justification::centred);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText(String(value()), bounds.withHeight(13.f).withBottomY(bounds.getBottom()), Justification::centred);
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
