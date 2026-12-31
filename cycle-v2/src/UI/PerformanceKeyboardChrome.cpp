#include "UI/PerformanceKeyboard.h"

#include <UI/HeadingFont.h>
#include <UI/Properties/RotaryDial.h>
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/LibraryIconRenderer.h"
#include "UI/NodePreviewRenderer.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

PerformanceKeyboardPanel::PatternButton::PatternButton(Action buttonAction) :
        action(buttonAction) {
    setTitle(action == Action::Note ? "Audition note" : "Audition pattern");
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void PerformanceKeyboardPanel::PatternButton::setSelected(bool selected) {
    selectedForAudition = selected;
    repaint();
}

void PerformanceKeyboardPanel::PatternButton::paintButton(
        Graphics& graphics, bool hovered, bool down) {
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    const bool active = getToggleState();
    if (active || hovered || down || hasKeyboardFocus(false)) {
        paintPanelOverlayButton(graphics, bounds, hovered, down, hasKeyboardFocus(false), active);
    }
    graphics.setColour(!isEnabled() ? CanvasChromePalette::border
            : selectedForAudition ? CanvasChromePalette::focus : CanvasChromePalette::mutedText);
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

int PerformanceKeyboardPanel::ControllerNode::columns() const {
    return jmin(4, 1 + (int) owner.extraWheels.size());
}

int PerformanceKeyboardPanel::ControllerNode::rows() const {
    return 1 + (int) owner.extraWheels.size() / columns();
}

Point<float> PerformanceKeyboardPanel::ControllerNode::worldSize() const {
    constexpr float cellWidth = 140.f;
    constexpr float cellHeight = 154.f;
    const float scroll = rows() > maxRows ? 10.f : 0.f;
    return { columns() * cellWidth + scroll,
            NodePreviewRenderer::headerHeight + jmin(rows(), maxRows) * cellHeight };
}

void PerformanceKeyboardPanel::ControllerNode::layout(Rectangle<int> bounds, float zoom) {
    const bool scaleChanged = dialScale != zoom;
    dialScale = zoom;
    if (scaleChanged && getWidth() == bounds.getWidth() && getHeight() == bounds.getHeight()) {
        resized();
    }
    setBounds(bounds);
}

void PerformanceKeyboardPanel::ControllerNode::resized() {
    const int count = 1 + (int) owner.extraWheels.size();
    const int across = columns();
    const auto bounds = getLocalBounds().withTrimmedTop(roundToInt(NodePreviewRenderer::headerHeight * dialScale))
            .reduced(1, 0);
    const int cellHeight = bounds.getHeight() / jmin(rows(), maxRows);
    const int height = rows() * cellHeight;
    owner.controllerViewport.setScrollBarThickness(jmax(1, roundToInt(8.f * dialScale)));
    owner.controllerViewport.setBounds(bounds);
    const int width = jmax(0, bounds.getWidth() - (height > bounds.getHeight()
            ? owner.controllerViewport.getScrollBarThickness() : 0));
    owner.controllerStrip.setSize(width, height);
    const int cell = width / across;

    Node gain;
    gain.kind = NodeKind::Gain;
    const auto size = naturalSizeForNode(gain);
    const auto preview = NodePreviewRenderer::boundsFor(gain,
            { size.width * dialScale, size.height * dialScale }, dialScale);
    const auto diameter = OutputMeterPresentation::layout(preview, dialScale).gainDial.getHeight();
    for (int i = 0; i < count; ++i) {
        auto& wheel = i == 0 ? owner.modWheel : *owner.extraWheels[(size_t) i - 1];
        wheel.layout({ i % across * cell, i / across * cellHeight, cell, cellHeight }, dialScale, diameter);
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
    const auto keys = row.removeFromLeft(jmin(keyWidth, jmax(minKeys, row.getWidth() - octaveWidth - 3)));
    keyboard.setBounds(keys.withTop(0));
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
    setVelocityBasedMode(false);
    setVelocityModeParameters(0.1, 1, 0.0, false);
    setWantsKeyboardFocus(true);
    setMouseCursor(MouseCursor::UpDownResizeCursor);
}

void PerformanceKeyboardPanel::ModWheel::mouseDown(const MouseEvent& event) {
    drag = VerticalDialDrag(valueToProportionOfLength(getValue()), event.position.y);
    Slider::mouseDown(event);
}

void PerformanceKeyboardPanel::ModWheel::mouseDrag(const MouseEvent& event) {
    if (isEnabled() && getThumbBeingDragged() == 0) {
        const double position = drag.update(event.position.y, event.mods.isShiftDown() ? 2540. : 32.);
        Slider::setValue(proportionOfLengthToValue(position), sendNotificationSync);
    }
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

void PerformanceKeyboardPanel::ModWheel::layout(Rectangle<int> bounds, float scale, float diameter) {
    labelHeight = jmax(0.f, (bounds.getHeight() - diameter) * 0.5f);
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
    graphics.setFont(Amaranth::headingFont(18.f * dialScale));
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
