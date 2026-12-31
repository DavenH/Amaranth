#include "UI/PerformanceKeyboard.h"

#include <UI/HeadingFont.h>
#include <UI/Properties/RotaryDial.h>
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/LibraryIconRenderer.h"
#include "UI/NodeCanvasViewport.h"
#include "UI/NodePreviewRenderer.h"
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
    if (active || hovered || down || hasKeyboardFocus(false)) {
        paintPanelOverlayButton(graphics, bounds, hovered, down, hasKeyboardFocus(false), active);
    }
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
    if (active) {
        paintPanelOverlayButton(graphics, bounds, isMouseOver(), isPopupActive(),
                hasKeyboardFocus(true), isPopupActive());
    }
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
    // Follow the Gain preview at working zooms. Keep the floating controls usable at overview and detail zooms.
    const float zoom = jlimit(0.42f, 1.f, viewport.getZoom());
    if (dialScale != zoom) {
        dialScale = zoom;
        Node gain;
        gain.kind = NodeKind::Gain;
        const auto size = naturalSizeForNode(gain);
        const auto preview = NodePreviewRenderer::boundsFor(gain, { size.width * zoom, size.height * zoom }, zoom);
        const auto dial = OutputMeterPresentation::layout(preview, zoom).gainDial;
        cellHeight = roundToInt(dial.getHeight()) + 2 * ModWheel::labelHeight;
    }
    const int cellWidth = cellHeight - 2 * ModWheel::labelHeight + 12;
    const int scroll = rows() > maxRows ? owner.controllerViewport.getScrollBarThickness() : 0;
    const Point<int> size { columns() * cellWidth + 2 + scroll,
            headerHeight + 3 + jmin(rows(), maxRows) * cellHeight };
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
    graphics.fillRoundedRectangle(bounds.withHeight(headerHeight), 5.f);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawRoundedRectangle(bounds, 5.f, 1.f);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(14.f));
    graphics.drawText("MIDI", bounds.withHeight(headerHeight).withTrimmedLeft(6.f), Justification::centredLeft);
    graphics.setColour(CanvasChromePalette::mutedText);
    for (int i = 0; i < 3; ++i) {
        graphics.fillEllipse(bounds.getRight() - 15.f + i * 4.f, headerHeight * 0.5f - 1.f, 2.f, 2.f);
    }
}

void PerformanceKeyboardPanel::ControllerNode::resized() {
    const int count = 1 + (int) owner.extraWheels.size();
    const int across = columns();
    const int height = rows() * cellHeight;
    auto bounds = getLocalBounds().withTrimmedTop(headerHeight).withTrimmedBottom(3).reduced(1, 0);
    owner.controllerViewport.setBounds(bounds);
    const int width = bounds.getWidth() - (height > bounds.getHeight()
            ? owner.controllerViewport.getScrollBarThickness() : 0);
    owner.controllerStrip.setSize(jmax(0, width), height);
    const int cell = jmax(0, width / across);
    owner.modWheel.layout({ 0, 0, cell, cellHeight }, dialScale);
    for (int i = 1; i < count; ++i) {
        owner.extraWheels[(size_t) i - 1]->layout(
                { i % across * cell, i / across * cellHeight, cell, cellHeight }, dialScale);
    }
}

void PerformanceKeyboardPanel::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(getHeight() - 1, 0.f, (float) getWidth());
}

void PerformanceKeyboardPanel::resized() {
    const int width = getWidth();
    const bool narrow = width < 1000;
    const int inset = narrow ? 6 : 12;
    const int button = narrow ? 30 : 33;
    const int gap = narrow ? 1 : 3;
    const int transportWidth = 3 * button + 2 * gap;
    constexpr int minKeys = PerformanceKeyboard::whiteKeyCount * 10;
    constexpr int octaveWidth = 22;

    // Keep the keys centred in the window, including the space occupied by the preset.
    const int white = jlimit(10, 23, roundToInt(14.f + (width - 900) / 50.f));
    const int keyWidth = white * PerformanceKeyboard::whiteKeyCount;
    const int wing = (width - keyWidth) / 2;
    const int selectorLimit = wing - inset - transportWidth - 10;
    const int preferred = jlimit(187, 259, 187 + (width - 900) / 6);
    const int selectorWidth = width < 600 ? 0 : jmin(preferred, jmax(144, selectorLimit));
    selector = getLocalBounds().withWidth(selectorWidth);

    auto row = getLocalBounds().withSizeKeepingCentre(width, 44);
    auto transport = row.withX(selectorWidth + inset).withWidth(transportWidth)
            .withSizeKeepingCentre(transportWidth, 34);
    noteButton.setBounds(transport.removeFromLeft(button));
    transport.removeFromLeft(gap);
    playButton.setBounds(transport.removeFromLeft(button));
    transport.removeFromLeft(gap);
    picker.setBounds(transport);

    const int start = jmax(wing, transport.getRight() + 5);
    row.removeFromLeft(start);
    keyboard.setBounds(row.removeFromLeft(jmin(keyWidth, jmax(minKeys, row.getWidth() - octaveWidth - 3))));
    row.removeFromLeft(3);
    auto octaves = row.removeFromLeft(octaveWidth);
    octaveUp.setBounds(octaves.removeFromTop(22));
    octaveDown.setBounds(octaves);
    row.removeFromLeft(narrow ? 8 : 15);
    row.removeFromRight(12);
    waveform.setVisible(row.getWidth() >= 64);
    waveform.setBounds(row);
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

void PerformanceKeyboardPanel::ModWheel::layout(Rectangle<int> bounds, float scale) {
    dialScale = scale;
    setBounds(bounds);
}

void PerformanceKeyboardPanel::ModWheel::paint(Graphics& graphics) {
    const auto bounds = getLocalBounds().toFloat();
    Amaranth::Properties::paintRotaryDial(graphics,
            bounds.reduced(0.f, labelHeight), (float) getValue() / 127.f, 0.f,
            { CanvasChromePalette::strongBorder, CanvasChromePalette::focus, CanvasChromePalette::mutedText,
              CanvasChromePalette::raisedSurface, CanvasChromePalette::strongBorder, CanvasChromePalette::text },
            isMouseOverOrDragging() || hasKeyboardFocus(false), dialScale);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(13.5f));
    graphics.drawText(controllerNumber == 1 ? "MOD" : "CC " + String(controllerNumber),
            bounds.withY(0.f).withHeight(labelHeight), Justification::centred);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawText(String(value()), bounds.withHeight(labelHeight).withBottomY(bounds.getBottom()), Justification::centred);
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
    const auto centre = bounds.getCentre();
    graphics.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi, centre.x, centre.y));
    WorkspaceDock::paintIcon(graphics, bounds,
            advances ? WorkspaceDockIcon::ChevronRight : WorkspaceDockIcon::ChevronLeft);
}


}
