#include "UI/Properties/PropertyControls.h"

#include "Midi/CanvasChromePalette.h"
#include "UI/Properties/CanvasChromeMetrics.h"
#include "UI/Properties/RotaryDial.h"
#include "UI/Properties/PropertyControlLookAndFeel.h"

#include <cmath>
#include <cstdlib>

namespace Amaranth::Properties {

using namespace juce;

namespace {

const Colour kText { 0xffe2e8ef };
const Colour kMutedText { 0xff8793a1 };
const Colour kInvalid { 0xffdf7272 };
const Colour kSelectedFill { 0xff2b415a };
const Colour kControlFill { 0xff151c24 };
const Colour kControlBorder { 0xff536171 };
constexpr double kFloatMappingRoundingTolerance = 0.000001;
constexpr int kMinimumUnitWidth = 14;
constexpr int kMaximumUnitWidth = 34;
constexpr int kUnitCharacterWidth = 7;
constexpr int kUnitGap = 3;

var boundsToVar(Rectangle<float> bounds) {
    auto* result = new DynamicObject();
    result->setProperty("x", bounds.getX());
    result->setProperty("y", bounds.getY());
    result->setProperty("width", bounds.getWidth());
    result->setProperty("height", bounds.getHeight());
    return result;
}

bool isArrowKey(const KeyPress& key) {
    return key.getKeyCode() == KeyPress::leftKey
            || key.getKeyCode() == KeyPress::rightKey
            || key.getKeyCode() == KeyPress::upKey
            || key.getKeyCode() == KeyPress::downKey;
}

bool increasesValue(const KeyPress& key) {
    return key.getKeyCode() == KeyPress::rightKey
            || key.getKeyCode() == KeyPress::upKey;
}

bool attachedUnit(const String& unit) {
    return unit == "%" || unit == "x" || unit == ":1"
            || unit == String::fromUTF8("\xc3\x97") || unit == String::fromUTF8("\xc2\xb0");
}

String combinedPropertyValueText(const PropertyValueText& text) {
    if (text.unit.isEmpty()) {
        return text.number;
    }
    return text.number + (attachedUnit(text.unit) ? "" : " ") + text.unit;
}

int propertyUnitWidth(const String& unit, int availableWidth) {
    if (unit.isEmpty()) {
        return 0;
    }
    return jmin(
            availableWidth / 2,
            jlimit(
                    kMinimumUnitWidth,
                    kMaximumUnitWidth,
                    unit.length() * kUnitCharacterWidth + kUnitGap));
}

}

bool operator==(const PropertyValueText& lhs, const PropertyValueText& rhs) {
    return lhs.number == rhs.number && lhs.unit == rhs.unit;
}

PropertyValueText splitPropertyValueText(const String& text) {
    const String trimmed = text.trim();
    const char* start = trimmed.toRawUTF8();
    char* end {};
    std::strtod(start, &end);
    if (end == start) {
        return { trimmed, {} };
    }

    return {
            String::fromUTF8(start, (int) (end - start)),
            String::fromUTF8(end).trim()
    };
}

int PropertySliderLayout::usableTrackWidth() const {
    return roundToInt(track.getWidth());
}

Rectangle<int> propertyRailContentBounds(Rectangle<int> railBounds) {
    railBounds.removeFromLeft(PropertyControlMetrics::railContentInset);
    railBounds.removeFromTop(PropertyControlMetrics::railContentInset);
    railBounds.removeFromBottom(PropertyControlMetrics::railContentInset);
    return railBounds;
}

PropertySliderLayout propertySliderLayout(
        Rectangle<int> bounds,
        bool showsValue,
        int requestedLabelWidth,
        int gap,
        int requestedValueWidth,
        bool forceCompact,
        int compactSliderTop) {
    PropertySliderLayout result;
    const int requiredWidth = requestedLabelWidth
            + gap
            + PropertyControlMetrics::minimumUsableTrackWidth
            + (showsValue ? gap + requestedValueWidth : 0)
            + roundToInt(PropertyControlMetrics::thumbWidth);
    result.compact = showsValue && (forceCompact || bounds.getWidth() < requiredWidth);

    if (result.compact) {
        const Rectangle<int> compactBounds = bounds;
        auto heading = bounds.removeFromTop(PropertyControlMetrics::compactLabelHeight);
        result.value = heading.removeFromRight(requestedValueWidth);
        heading.removeFromRight(gap);
        result.label = heading;
        result.slider = compactBounds
                .withY(compactBounds.getY() + compactSliderTop)
                .withHeight(PropertyControlMetrics::rowHeight);
    } else {
        result.label = bounds.removeFromLeft(requestedLabelWidth);
        bounds.removeFromLeft(gap);
        if (showsValue) {
            result.value = bounds.removeFromRight(requestedValueWidth);
            bounds.removeFromRight(gap);
        }
        result.slider = bounds.withSizeKeepingCentre(
                bounds.getWidth(),
                PropertyControlMetrics::rowHeight);
    }

    result.track = propertySliderTrackBounds(result.slider.toFloat());
    return result;
}

PropertyGroupLabelLayout propertyGroupLabelLayout(
        Rectangle<float> bounds,
        float requestedTextWidth) {
    constexpr float minimumRuleWidth = 1.f;
    const float maximumTextWidth = jmax(
            0.f,
            bounds.getWidth() - 2.f * (
                    PropertyControlMetrics::groupLabelTextGap + minimumRuleWidth));
    const float textWidth = jlimit(0.f, maximumTextWidth, requestedTextWidth);
    const Rectangle<float> text = bounds.withSizeKeepingCentre(
            textWidth,
            bounds.getHeight());
    const float ruleY = bounds.getCentreY() - 0.5f;

    return {
            text,
            {
                    bounds.getX(),
                    ruleY,
                    jmax(0.f, text.getX()
                            - PropertyControlMetrics::groupLabelTextGap
                            - bounds.getX()),
                    1.f
            },
            {
                    text.getRight() + PropertyControlMetrics::groupLabelTextGap,
                    ruleY,
                    jmax(0.f, bounds.getRight()
                            - text.getRight()
                            - PropertyControlMetrics::groupLabelTextGap),
                    1.f
            }
    };
}

Path propertySegmentPath(
        Rectangle<float> bounds,
        int segmentIndex,
        int segmentCount) {
    jassert(segmentCount > 0);
    jassert(isPositiveAndBelow(segmentIndex, segmentCount));
    const float segmentWidth = bounds.getWidth() / (float) segmentCount;
    const bool first = segmentIndex == 0;
    const bool last = segmentIndex + 1 == segmentCount;
    const Rectangle<float> segment {
            bounds.getX() + segmentWidth * (float) segmentIndex,
            bounds.getY(),
            segmentWidth,
            bounds.getHeight()
    };
    Path result;
    result.addRoundedRectangle(
            segment.getX(),
            segment.getY(),
            segment.getWidth(),
            segment.getHeight(),
            CanvasChromeMetrics::controlCornerRadius,
            CanvasChromeMetrics::controlCornerRadius,
            first,
            last,
            first,
            last);
    return result;
}

void paintPropertyGroupLabel(
        Graphics& graphics,
        Rectangle<float> bounds,
        const String& text) {
    const Font font { FontOptions(PropertyControlMetrics::groupLabelFontSize) };
    const PropertyGroupLabelLayout layout = propertyGroupLabelLayout(
            bounds,
            font.getStringWidthFloat(text));

    graphics.setColour(kMutedText.withAlpha(0.32f));
    graphics.fillRect(layout.leftRule);
    graphics.fillRect(layout.rightRule);
    graphics.setColour(kMutedText.withAlpha(0.82f));
    graphics.setFont(font);
    graphics.drawText(text, layout.text, Justification::centred);
}

void paintPropertySegmentedControl(
        Graphics& graphics,
        Rectangle<float> bounds,
        int segmentCount,
        int selectedSegment) {
    jassert(segmentCount > 1);
    graphics.setColour(kControlFill);
    graphics.fillRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius);

    if (selectedSegment >= 0 && selectedSegment < segmentCount) {
        graphics.setColour(kSelectedFill);
        graphics.fillPath(propertySegmentPath(bounds, selectedSegment, segmentCount));
    }

    graphics.setColour(kControlBorder.withAlpha(0.74f));
    for (int segment = 1; segment < segmentCount; ++segment) {
        const float x = bounds.getX()
                + bounds.getWidth() * (float) segment / (float) segmentCount;
        graphics.drawVerticalLine(
                roundToInt(x),
                bounds.getY(),
                bounds.getBottom());
    }
    graphics.setColour(kControlBorder.withAlpha(0.82f));
    graphics.drawRoundedRectangle(
            bounds,
            CanvasChromeMetrics::controlCornerRadius,
            CanvasChromeMetrics::restingBorderWidth);
}

PropertyGroupLabel::PropertyGroupLabel(String text) :
        labelText(std::move(text)) {
    setInterceptsMouseClicks(false, false);
    setAccessible(false);
}

void PropertyGroupLabel::setText(String text) {
    if (labelText == text) {
        return;
    }

    labelText = std::move(text);
    repaint();
}

void PropertyGroupLabel::paint(Graphics& graphics) {
    paintPropertyGroupLabel(graphics, getLocalBounds().toFloat(), labelText);
}

var propertyGroupLabelAutomationState(const PropertyGroupLabel& label) {
    auto* result = new DynamicObject();
    result->setProperty("label", label.getText());
    result->setProperty("bounds", boundsToVar(label.getBounds().toFloat()));
    return result;
}

void stylePropertyLabel(Label& label, const String& text) {
    label.setText(text, dontSendNotification);
    label.setColour(Label::textColourId, kMutedText);
    label.setFont(FontOptions(CanvasChromeMetrics::labelFontSize));
    label.setJustificationType(Justification::centredRight);
}

void stylePropertyButton(TextButton& button, const String& text) {
    button.setButtonText(text);
    button.setColour(TextButton::buttonColourId, Colour(0xff161d25));
    button.setColour(TextButton::buttonOnColourId, Colour(0xff252f3b));
    button.setColour(TextButton::textColourOffId, kText);
    button.setColour(TextButton::textColourOnId, kText);
}

String formatPropertyReal(double value) {
    if (!std::isfinite(value)) {
        return {};
    }
    if (value == std::round(value)) {
        return String(roundToInt(value));
    }

    const double magnitude = std::floor(std::log10(std::abs(value)));
    const int decimalPlaces = jlimit(0, 8, 1 - static_cast<int>(magnitude));
    const double roundingValue = value + std::copysign(
            jmax(1.0, std::abs(value)) * kFloatMappingRoundingTolerance,
            value);
    if (decimalPlaces == 0) {
        return String(roundToInt(roundingValue));
    }
    return String(roundingValue, decimalPlaces)
            .trimCharactersAtEnd("0")
            .trimCharactersAtEnd(".");
}

String formatPropertyPercentage(double value) {
    return formatPropertyReal(value * 100.0) + "%";
}

std::optional<double> parsePropertyNumber(String text, const String& suffix) {
    text = text.trim();
    if (suffix.isNotEmpty() && text.endsWithIgnoreCase(suffix)) {
        text = text.dropLastCharacters(suffix.length()).trimEnd();
    }
    if (text.isEmpty()) {
        return std::nullopt;
    }
    const char* start = text.toRawUTF8();
    char* end {};
    const double result = std::strtod(start, &end);
    if (end == start || *end != '\0' || !std::isfinite(result)) {
        return std::nullopt;
    }
    return result;
}

std::optional<double> parsePropertyPercentage(const String& text) {
    const auto percentage = parsePropertyNumber(text, "%");
    return percentage.has_value()
            ? std::optional<double>(*percentage / 100.0)
            : std::nullopt;
}

String formatPropertyFrequency(double frequency) {
    return frequency >= 1000.0
            ? formatPropertyReal(frequency / 1000.0) + " kHz"
            : String(roundToInt(frequency)) + " Hz";
}

std::optional<double> parsePropertyFrequency(
        String text,
        double minimum,
        double maximum) {
    text = text.trim();
    double multiplier = 1.0;
    if (text.endsWithIgnoreCase("kHz")) {
        text = text.dropLastCharacters(3).trimEnd();
        multiplier = 1000.0;
    } else if (text.endsWithIgnoreCase("Hz")) {
        text = text.dropLastCharacters(2).trimEnd();
    }
    const auto number = parsePropertyNumber(text);
    if (!number.has_value()) {
        return std::nullopt;
    }
    const double frequency = *number * multiplier;
    return frequency >= minimum && frequency <= maximum
            ? std::optional<double>(frequency)
            : std::nullopt;
}

var propertySliderRowAutomationState(const PropertySliderRow& row) {
    const PropertySliderLayout& layout = row.currentLayout();
    auto* result = new DynamicObject();
    result->setProperty("compact", layout.compact);
    result->setProperty("label", boundsToVar(layout.label.toFloat()));
    result->setProperty("slider", boundsToVar(layout.slider.toFloat()));
    result->setProperty("value", boundsToVar(layout.value.toFloat()));
    result->setProperty("track", boundsToVar(layout.track));
    result->setProperty("usableTrackWidth", layout.usableTrackWidth());
    result->setProperty("display", row.valueText());
    result->setProperty("numericDisplay", row.numericValueText());
    result->setProperty("unit", row.unitText());
    result->setProperty("numericValue", boundsToVar(row.value.getBounds().toFloat()));
    result->setProperty("unitBounds", boundsToVar(row.unit.getBounds().toFloat()));
    result->setProperty(
            "restingBackgroundTransparent",
            row.value.findColour(Label::backgroundColourId).isTransparent());
    result->setProperty(
            "restingOutlineTransparent",
            row.value.findColour(Label::outlineColourId).isTransparent());
    result->setProperty("valid", row.valueTextIsValid());
    return result;
}

PrecisionSlider::PrecisionSlider() {
    setSliderStyle(Slider::LinearHorizontal);
    setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    setRange(0.0, 1.0, 0.001);
    setLookAndFeel(&propertyControlLookAndFeel());
    setVelocityBasedMode(false);
    setVelocityModeParameters(
            0.18,
            1,
            0.0,
            true,
            ModifierKeys::shiftModifier);
    setWantsKeyboardFocus(true);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

PrecisionSlider::~PrecisionSlider() {
    setLookAndFeel(nullptr);
}

void PrecisionSlider::setKeyboardSteps(double ordinary, double fine) {
    jassert(ordinary > 0.0);
    jassert(fine > 0.0);
    ordinaryKeyboardStep = ordinary;
    fineKeyboardStep = fine;
}

void PrecisionSlider::setKeyboardStepper(KeyboardStepper stepper) {
    keyboardStepper = std::move(stepper);
}

void PrecisionSlider::setKeyboardTargetHandler(KeyboardTargetHandler handler) {
    keyboardTargetHandler = std::move(handler);
}

void PrecisionSlider::setKeyboardShortcutHandler(KeyboardShortcutHandler handler) {
    keyboardShortcutHandler = std::move(handler);
}

void PrecisionSlider::setValueSnapper(ValueSnapper snapper) {
    valueSnapper = std::move(snapper);
}

void PrecisionSlider::setLandmarks(std::vector<Landmark> nextLandmarks) {
    landmarks = std::move(nextLandmarks);
    repaint();
}

void PrecisionSlider::setTrackEndInset(float inset) {
    trackEndInset = jmax(PropertyControlMetrics::thumbWidth * 0.5f, inset);
    repaint();
}

void PrecisionSlider::setIndicatorHeight(float height) {
    indicatorHeight = height;
    repaint();
}

void PrecisionSlider::setMorphPresentation(Colour accent) {
    morphAccent = accent;
    repaint();
}

void PrecisionSlider::setValueFromKeyboard(double value) {
    applyKeyboardStep(value - getValue());
}

Rectangle<float> PrecisionSlider::visibleTrackBounds() const {
    const Rectangle<float> bounds = getLookAndFeel()
            .getSliderLayout(const_cast<PrecisionSlider&>(*this))
            .sliderBounds.toFloat();
    return bounds
            .withSizeKeepingCentre(
                    bounds.getWidth(),
                    PropertyControlMetrics::visibleTrackHeight);
}

void PrecisionSlider::setRelativeDragDistance(int pixels) {
    dragPixels = pixels;
    setSliderSnapsToMousePosition(false);
    setVelocityModeParameters(0.18, 1, 0., false);
}

void PrecisionSlider::mouseDown(const MouseEvent& event) {
    if (getSliderStyle() == Slider::RotaryVerticalDrag) {
        dialDrag = VerticalDialDrag(valueToProportionOfLength(getValue()), event.position.y);
    } else if (dragPixels > 0) {
        setMouseDragSensitivity(event.mods.isShiftDown() ? 10 * dragPixels : dragPixels);
    }
    if (keyboardTargetHandler != nullptr) {
        keyboardTargetHandler();
    }
    Slider::mouseDown(event);
}

void PrecisionSlider::mouseDrag(const MouseEvent& event) {
    if (getSliderStyle() == Slider::RotaryVerticalDrag && dragPixels > 0) {
        dialDrag.updateSlider(*this, event.position.y, event.mods.isShiftDown() ? 10 * dragPixels : dragPixels);
        return;
    }
    Slider::mouseDrag(event);
}

void PrecisionSlider::focusGained(FocusChangeType cause) {
    Slider::focusGained(cause);
    if (cause == focusChangedByTabKey && keyboardTargetHandler != nullptr) {
        keyboardTargetHandler();
    }
}

bool PrecisionSlider::keyPressed(const KeyPress& key) {
    if (keyboardShortcutHandler != nullptr && keyboardShortcutHandler(key)) {
        return true;
    }
    if (!isArrowKey(key)) {
        return Slider::keyPressed(key);
    }
    const ModifierKeys modifiers = key.getModifiers();
    if (modifiers.isAnyModifierKeyDown() && !modifiers.isShiftDown()) {
        return false;
    }

    const bool increase = increasesValue(key);
    const bool fine = modifiers.isShiftDown();
    if (keyboardStepper != nullptr) {
        const double nextValue = keyboardStepper(getValue(), increase, fine);
        applyKeyboardStep(nextValue - getValue());
    } else {
        const double magnitude = fine ? fineKeyboardStep : ordinaryKeyboardStep;
        applyKeyboardStep(increase ? magnitude : -magnitude);
    }
    return true;
}

double PrecisionSlider::snapValue(double attemptedValue, DragMode dragMode) {
    return valueSnapper != nullptr
            ? valueSnapper(attemptedValue, dragMode)
            : attemptedValue;
}

void PrecisionSlider::paint(Graphics& graphics) {
    if (getSliderStyle() == Slider::RotaryVerticalDrag) {
        namespace Chrome = Amaranth::CanvasChromePalette;
        const Colour accent = isColourSpecified(rotarySliderFillColourId)
                ? findColour(rotarySliderFillColourId) : Colour(0xffff945e);
        paintRotaryDial(graphics, *this, getDoubleClickReturnValue(), { Chrome::border, accent,
                Chrome::mutedText, Chrome::raisedSurface, Chrome::strongBorder, Chrome::text }, 0.76f);
        return;
    }
    if (morphAccent.has_value()) {
        const double range = getMaximum() - getMinimum();
        const double normalized = range > 0.0
                ? (getValue() - getMinimum()) / range
                : 0.0;
        paintMorphSlider(
                graphics,
                getLocalBounds().toFloat(),
                normalized,
                *morphAccent,
                isMouseOverOrDragging(),
                isEnabled());
    } else {
        Slider::paint(graphics);
    }
    if (landmarks.empty()) {
        return;
    }

    const Rectangle<float> track = visibleTrackBounds();
    graphics.setColour(Colour(0xff8793a1).withAlpha(0.72f));
    graphics.setFont(FontOptions(8.f));
    for (const auto& landmark : landmarks) {
        const float x = propertySliderValuePosition(
                *this,
                jlimit(getMinimum(), getMaximum(), landmark.value));
        graphics.fillRect(Rectangle<float>(
                PropertyControlMetrics::indicatorWidth,
                3.f).withCentre({ x, track.getY() - 1.5f }));
        const float labelWidth = 30.f;
        const float labelX = x - labelWidth * 0.5f;
        graphics.drawText(
                landmark.label,
                Rectangle<float>(
                        labelX,
                        0.f,
                        labelWidth,
                        jmax(0.f, track.getY() - 4.f)),
                Justification::centred);
    }
}

void PrecisionSlider::applyKeyboardStep(double amount) {
    const double nextValue = jlimit(getMinimum(), getMaximum(), getValue() + amount);
    if (approximatelyEqual(nextValue, getValue())) {
        return;
    }
    if (onDragStart) {
        onDragStart();
    }
    setValue(nextValue, sendNotificationSync);
    if (onDragEnd) {
        onDragEnd();
    }
}

PropertySliderRow::PropertySliderRow(Component& owner, const String& labelText) {
    stylePropertyLabel(label, labelText);
    slider.setTitle(labelText);
    value.setVisible(false);
    value.setEditable(true, true, false);
    value.setJustificationType(Justification::centredRight);
    value.setFont(FontOptions(CanvasChromeMetrics::labelFontSize));
    value.setBorderSize({});
    value.setColour(Label::textColourId, kText);
    value.setColour(Label::backgroundColourId, Colours::transparentBlack);
    value.setColour(Label::outlineColourId, Colours::transparentBlack);
    value.setColour(TextEditor::textColourId, kText);
    value.setColour(TextEditor::backgroundColourId, Colour(0xff11171e));
    value.setColour(TextEditor::outlineColourId, Colours::transparentBlack);
    value.setColour(
            TextEditor::focusedOutlineColourId,
            propertyControlFocusColour().withAlpha(0.72f));
    value.setColour(TextEditor::highlightColourId, Colour(0xff354659));
    value.setWantsKeyboardFocus(true);
    value.onEditorShow = [this] {
        if (TextEditor* editor = value.getCurrentTextEditor()) {
            editor->setJustification(valueJustification);
            if (slider.getSliderStyle() == Slider::RotaryVerticalDrag) {
                layoutValueComponents();
            }
            editor->applyFontToAllText(value.getFont());
            editor->setIndents(0, 0);
        }
    };

    value.onEditorHide = [this] {
        if (slider.getSliderStyle() == Slider::RotaryVerticalDrag) {
            layoutValueComponents();
        }
    };

    stylePropertyLabel(unit, {});
    unit.setJustificationType(Justification::centredLeft);
    unit.setBorderSize({});
    unit.setInterceptsMouseClicks(false, false);
    unit.setVisible(false);

    slider.addListener(this);
    value.onTextChange = [this] {
        commitValueText();
    };

    owner.addAndMakeVisible(label);
    owner.addAndMakeVisible(slider);
    owner.addChildComponent(value);
    owner.addChildComponent(unit);
}

PropertySliderRow::~PropertySliderRow() {
    slider.removeListener(this);
}

void PropertySliderRow::setBounds(
        Rectangle<int> bounds,
        int requestedLabelWidth,
        int gap,
        int requestedValueWidth) {
    if (slider.getSliderStyle() == Slider::RotaryVerticalDrag) {
        const auto caption = bounds.removeFromTop(PropertyControlMetrics::dialCaptionHeight);
        const auto readout = bounds.withSizeKeepingCentre(28, 16);
        layout = { true, caption, bounds, readout, {} };
        label.setBounds(layout.label);
        slider.setBounds(layout.slider);
        label.setJustificationType(Justification::centred);
        // The centre remains a drag target, including on the number.
        value.setInterceptsMouseClicks(false, true);
        unit.setJustificationType(Justification::centred);
        setValueJustification(Justification::centred);
        return;
    }
    layout = propertySliderLayout(
            bounds,
            value.isVisible(),
            requestedLabelWidth,
            gap,
            requestedValueWidth,
            forceCompactLayout,
            compactSliderTop);
    label.setBounds(layout.label);
    slider.setBounds(layout.slider);
    layout.track = slider.visibleTrackBounds().translated(
            (float) layout.slider.getX(),
            (float) layout.slider.getY());
    layoutValueComponents();
    label.setJustificationType(layout.compact
            ? Justification::centredLeft
            : Justification::centredRight);
}

void PropertySliderRow::layoutValueComponents() {
    Rectangle<int> valueBounds = layout.value;
    if (slider.getSliderStyle() == Slider::RotaryVerticalDrag) {
        if (value.isBeingEdited()) {
            value.setBounds(layout.slider.withSizeKeepingCentre(56, 20));
            unit.setBounds({});
        } else if (unit.getText() == "x" || unit.getText() == ":1") {
            // Keep multipliers and ratios on one line.
            const int suffix = roundToInt(std::ceil(unit.getFont().getStringWidthFloat(unit.getText())));
            const int number = roundToInt(std::ceil(value.getFont().getStringWidthFloat(value.getText())));
            const int width = jmin(number + suffix, valueBounds.getWidth());
            auto line = valueBounds.withSizeKeepingCentre(width, valueBounds.getHeight());
            unit.setBounds(line.removeFromRight(suffix));
            value.setBounds(line);
        } else {
            value.setBounds(valueBounds.translated(0, unit.getText().isEmpty() ? 0 : -4));
            unit.setBounds(layout.slider.withSizeKeepingCentre(22, 12).translated(0, 8));
        }
        return;
    }
    const int unitWidth = propertyUnitWidth(unit.getText(), valueBounds.getWidth());
    if (valueJustification == Justification::centredLeft) {
        value.setBounds(valueBounds);
        if (unitWidth > 0) {
            const int numberWidth = roundToInt(std::ceil(
                    value.getFont().getStringWidthFloat(value.getText())));
            const int unitX = jmin(
                    valueBounds.getRight() - unitWidth,
                    valueBounds.getX() + numberWidth + kUnitGap);
            unit.setBounds(unitX, valueBounds.getY(), unitWidth, valueBounds.getHeight());
        } else {
            unit.setBounds({});
        }
        return;
    }
    if (unitWidth > 0) {
        unit.setBounds(valueBounds.removeFromRight(unitWidth));
        valueBounds.removeFromRight(kUnitGap);
    } else {
        unit.setBounds({});
    }
    value.setBounds(valueBounds);
}

void PropertySliderRow::setCompactLayout(bool shouldUseCompactLayout, int sliderTop) {
    compactSliderTop = sliderTop;
    forceCompactLayout = shouldUseCompactLayout;
}

void PropertySliderRow::setValueJustification(Justification justification) {
    valueJustification = justification;
    value.setJustificationType(justification);
    layoutValueComponents();
}

void PropertySliderRow::configureValuePresentation(
        ValueFormatter nextFormatter,
        ValueParser nextParser,
        double defaultValue,
        double ordinaryStep,
        double fineStep,
        const String& help) {
    formatter = std::move(nextFormatter);
    parser = std::move(nextParser);
    slider.setKeyboardSteps(ordinaryStep, fineStep);
    slider.setDoubleClickReturnValue(true, defaultValue);
    slider.setDescription(help);
    slider.setTooltip(help);
    value.setTitle(label.getText() + " value");
    value.setDescription(help);
    value.setTooltip(help);
    value.setVisible(true);
    syncValueText();
}

void PropertySliderRow::refreshValueText() {
    invalidValueText = false;
    updateValueState();
    syncValueText();
}

void PropertySliderRow::sliderValueChanged(Slider* changedSlider) {
    if (changedSlider == &slider) {
        syncValueText();
    }
}

String PropertySliderRow::valueText() const {
    if (invalidValueText) {
        return value.getText();
    }
    return combinedPropertyValueText({ value.getText(), unit.getText() });
}

void PropertySliderRow::commitValueText() {
    if (syncingValueText || parser == nullptr) {
        return;
    }
    const PropertyValueText entered = splitPropertyValueText(value.getText());
    const String textForParsing = entered.unit.isEmpty() && unit.getText().isNotEmpty()
            ? combinedPropertyValueText({ entered.number, unit.getText() })
            : value.getText();
    const std::optional<double> parsed = parser(textForParsing);
    if (!parsed.has_value() || !std::isfinite(*parsed)
            || *parsed < slider.getMinimum() || *parsed > slider.getMaximum()) {
        invalidValueText = true;
        updateValueState();
        return;
    }

    invalidValueText = false;
    updateValueState();
    if (approximatelyEqual(*parsed, slider.getValue())) {
        syncValueText();
        return;
    }
    if (slider.onDragStart) {
        slider.onDragStart();
    }
    slider.setValue(*parsed, sendNotificationSync);
    if (slider.onDragEnd) {
        slider.onDragEnd();
    }
}

void PropertySliderRow::syncValueText() {
    if (formatter == nullptr || invalidValueText) {
        return;
    }
    const ScopedValueSetter<bool> guard(syncingValueText, true);
    const PropertyValueText formatted = splitPropertyValueText(
            formatter(slider.getValue()));
    value.setText(formatted.number, dontSendNotification);
    unit.setText(formatted.unit, dontSendNotification);
    unit.setVisible(formatted.unit.isNotEmpty());
    layoutValueComponents();
}

void PropertySliderRow::updateValueState() {
    value.setColour(
            Label::outlineColourId,
            invalidValueText ? kInvalid : Colours::transparentBlack);
    value.setColour(
            Label::textColourId,
            invalidValueText ? kInvalid : kText);
    value.repaint();
}

}
