#include "UI/ParameterControl.h"

#include "UI/Palette.h"

namespace Daw {

using namespace juce;

namespace {

class Knob final : public Slider {
public:
    void paint(Graphics& g) override {
        const auto centre = getLocalBounds().toFloat().getCentre().translated(0.f, 2.f);
        const auto radius = jmin(26.f, 0.5f * jmin(getWidth(), getHeight()) - 3.f);
        const auto arc = getRotaryParameters();
        const auto angle = jmap((float) valueToProportionOfLength(getValue()), arc.startAngleRadians, arc.endAngleRadians);
        const auto outline = findColour(rotarySliderOutlineColourId);
        const auto accent = findColour(rotarySliderFillColourId);
        const auto ink = findColour(thumbColourId);
        const auto ring = [&](float end, Colour colour) {
            Path path;
            path.addCentredArc(centre.x, centre.y, radius, radius, 0.f, arc.startAngleRadians, end, true);
            g.setColour(colour);
            g.strokePath(path, PathStrokeType(3.f, PathStrokeType::curved, PathStrokeType::rounded));
        };
        ring(arc.endAngleRadians, outline);
        ring(angle, accent);
        const auto face = Rectangle<float>(2.f * radius, 2.f * radius).withCentre(centre).reduced(4.5f);
        g.setColour(findColour(backgroundColourId));
        g.fillEllipse(face);
        g.setColour(hasKeyboardFocus(false) || isMouseOverOrDragging() ? accent : outline);
        g.drawEllipse(face, 1.f);
        g.setColour(ink);
        g.drawLine({ centre.getPointOnCircumference(radius * 0.28f, angle),
                centre.getPointOnCircumference(radius - 8.f, angle) }, 2.5f);
    }

    void mouseDown(const MouseEvent& e) override {
        setMouseDragSensitivity(e.mods.isShiftDown() ? 3000 : 300);
        Slider::mouseDown(e);
    }
};

class Switch final : public TextButton {
public:
    void paintButton(Graphics& g, bool hover, bool down) override {
        const auto on = getToggleState();
        const auto ink = findColour(textColourOffId);
        const auto accent = findColour(buttonOnColourId);
        const auto track = Rectangle<float>(38.f, 20.f).withCentre(getLocalBounds().toFloat().getCentre());
        g.setColour(findColour(buttonColourId));
        g.fillRoundedRectangle(track, 10.f);
        g.setColour(hover || down || hasKeyboardFocus(false) ? ink : accent);
        g.drawRoundedRectangle(track, 10.f, 1.f);
        g.setColour(on ? accent : ink);
        g.fillEllipse(track.getX() + (on ? 21.f : 3.f), track.getY() + 3.f, 14.f, 14.f);
    }
};

bool normalized(float value) {
    return value >= 0.f && value <= 1.f;
}

String valueText(AudioProcessorParameter& parameter, float value) {
    const auto text = parameter.getText(value, 64).trim();
    const auto label = parameter.getLabel().trim();
    if (label.isNotEmpty() && text.endsWithIgnoreCase(label)) {
        const auto prefix = text.dropLastCharacters(label.length()).trimEnd();
        if (prefix.containsAnyOf("0123456789")) {
            return prefix;
        }
    }
    return text;
}

std::optional<float> number(const String& text) {
    const auto* start = text.toRawUTF8();
    char* end = nullptr;
    const float result = std::strtof(start, &end);
    if (start == end || *end || !std::isfinite(result)) {
        return {};
    }
    return result;
}

String readout(const String& text) {
    const auto value = number(text);
    if (!value || (text.length() <= 7 && !text.containsIgnoreCase("e"))) {
        return text;
    }
    const auto rounded = String(*value, 5).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
    return rounded == "-0" ? "0" : rounded;
}

std::optional<float> parseValue(AudioProcessorParameter& parameter, const String& text) {
    const auto entered = number(text);
    if (!entered) {
        return {};
    }
    const float parsed = parameter.getValueForText(text);
    if (normalized(parsed) && number(valueText(parameter, parsed)) == entered) {
        return parsed;
    }

    // JUCE's AU fallback formats in display units but parses the raw number.
    // Invert only a verified linear display scale.
    const auto low = number(valueText(parameter, 0.f));
    const auto mid = number(valueText(parameter, 0.5f));
    const auto high = number(valueText(parameter, 1.f));
    if (low && mid && high && *high != *low && approximatelyEqual(*mid, (*low + *high) * 0.5f)) {
        const float value = (*entered - *low) / (*high - *low);
        if (normalized(value) && approximatelyEqual(number(valueText(parameter, value)).value_or(NAN), *entered,
                absoluteTolerance(0.0001f))) {
            return value;
        }
    }
    return {};
}

}

ParameterControl::ParameterControl(AudioProcessorParameter& target, std::function<void()> edited) :
        parameter(target)
    ,   onEdit(std::move(edited)) {
    auto title = parameter.getName(80).trim();
    if (title.isEmpty()) {
        title = "Parameter " + String(parameter.getParameterIndex() + 1);
    }
    setName(title);
    addAndMakeVisible(name);
    name.setText(title, dontSendNotification);
    name.setJustificationType(Justification::centred);
    name.setFont(FontOptions(14.f));
    const auto steps = parameter.getNumSteps();
    if (parameter.isBoolean()) {
        toggle = std::make_unique<Switch>();
        toggle->setName(title);
        toggle->setClickingTogglesState(true);
        toggle->onClick = [this] { write(toggle->getToggleState() ? 1.f : 0.f); };
        addAndMakeVisible(*toggle);
    } else if (parameter.isDiscrete() && steps >= 2 && steps <= 128) {
        configureChoices(steps);
    } else {
        configureKnob();
        configureField();
    }
    refresh();
}

ParameterControl::~ParameterControl() {
    endGesture();
}

void ParameterControl::configureChoices(int steps) {
    choice = std::make_unique<ComboBox>(getName());
    for (int i = 0; i < steps; ++i) {
        const auto text = parameter.getText((float) i / (steps - 1), 64).trim();
        choice->addItem(text.isEmpty() ? String(i + 1) : text, i + 1);
    }
    choice->onChange = [this, steps] {
        write((float) choice->getSelectedItemIndex() / (steps - 1));
    };
    choice->setScrollWheelEnabled(false);
    addAndMakeVisible(*choice);
}

void ParameterControl::configureKnob() {
    knob = std::make_unique<Knob>();
    knob->setName(getName());
    knob->setSliderStyle(Slider::RotaryVerticalDrag);
    knob->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    const int steps = parameter.getNumSteps();
    const bool stepped = parameter.isDiscrete() && steps > 1 && steps < AudioProcessor::getDefaultNumParameterSteps();
    knob->setRange(0., 1., stepped ? 1. / (steps - 1) : 0.);
    knob->setScrollWheelEnabled(false);
    knob->setWantsKeyboardFocus(true);
    knob->setViewportIgnoreDragFlag(true);
    knob->setTooltip("Shift-drag for precision. Double-click to reset.");
    const auto initial = parameter.getDefaultValue();
    if (normalized(initial)) {
        knob->setDoubleClickReturnValue(true, initial);
    }
    knob->onDragStart = [this] {
        if (!dragging) {
            dragging = true;
            parameter.beginChangeGesture();
        }
    };
    knob->onDragEnd = [this] { endGesture(); };
    knob->onValueChange = [this] { write((float) knob->getValue()); };
    addAndMakeVisible(*knob);
}

void ParameterControl::configureField() {
    addAndMakeVisible(unit);
    unit.setText(parameter.getLabel().trim(), dontSendNotification);
    unit.setFont(FontOptions(14.f));
    addAndMakeVisible(field);
    field.setName(getName());
    field.setFont(FontOptions(15.f));
    field.setJustification(Justification::centred);
    field.setSelectAllWhenFocused(true);
    field.onFocusLost = [this] { commitText(); };
    field.onReturnKey = [this] { knob->grabKeyboardFocus(); };
    field.onEscapeKey = [this] {
        field.setText({}, false);
        knob->grabKeyboardFocus();
    };
}

void ParameterControl::setTheme(const Theme& theme) {
    if (toggle) {
        toggle->setColour(TextButton::buttonColourId, theme.insetBackground);
        toggle->setColour(TextButton::buttonOnColourId, theme.copper);
    }
    if (knob) {
        knob->setColour(Slider::backgroundColourId, theme.raisedSurface);
    }
    unit.setColour(Label::textColourId, theme.mutedText);
    field.setColour(TextEditor::outlineColourId, Colours::transparentBlack);
    field.applyFontToAllText(field.getFont());
}

void ParameterControl::commitText() {
    const auto text = field.getText().trim();
    if (normalized(displayed) && text != readout(valueText(parameter, displayed))) {
        if (const auto value = parseValue(parameter, text)) {
            write(*value);
        }
    }
    displayed = -1.f;
    refresh();
}

void ParameterControl::write(float value) {
    if (!normalized(value)) {
        return;
    }
    if (!dragging) {
        parameter.beginChangeGesture();
    }
    parameter.setValueNotifyingHost(value);
    if (onEdit) {
        onEdit();
    }
    if (!dragging) {
        parameter.endChangeGesture();
    }
    displayed = -1.f;
    refresh();
}

void ParameterControl::endGesture() {
    if (dragging) {
        dragging = false;
        parameter.endChangeGesture();
    }
}

void ParameterControl::refresh() {
    if (field.hasKeyboardFocus(true) || (dragging && displayed >= 0.f)) {
        return;
    }
    const auto value = parameter.getValue();
    if (!normalized(value)) {
        setEnabled(false);
        return;
    }
    const auto category = parameter.getCategory();
    const bool meter = category >= AudioProcessorParameter::inputMeter && category <= AudioProcessorParameter::otherMeter;
    setEnabled(!meter);
    if (value == displayed) {
        return;
    }
    displayed = value;
    if (toggle) {
        toggle->setToggleState(value >= 0.5f, dontSendNotification);
        toggle->setTooltip(parameter.getText(value, 64));
    } else if (choice) {
        choice->setSelectedItemIndex(roundToInt(value * (choice->getNumItems() - 1)), dontSendNotification);
    } else {
        knob->setValue(value, dontSendNotification);
        const auto text = valueText(parameter, value);
        field.setReadOnly(!number(text));
        field.setText(text.isEmpty() ? String(value, 3) : readout(text), false);
    }
}

void ParameterControl::resized() {
    auto bounds = getLocalBounds().reduced(4, 2);
    name.setBounds(bounds.removeFromTop(22));
    name.setTooltip(GlyphArrangement::getStringWidthInt(name.getFont(), getName()) > name.getWidth() - 10
            ? getName() : String());
    if (toggle) {
        toggle->setBounds(bounds.withSizeKeepingCentre(78, 28));
    } else if (choice) {
        choice->setBounds(bounds.withSizeKeepingCentre(jmin(bounds.getWidth(), 160), 26));
    } else {
        auto row = bounds.removeFromBottom(23);
        knob->setBounds(bounds);

        const auto label = unit.getText();
        const int width = label.isEmpty() ? 0 : jmin(46, GlyphArrangement::getStringWidthInt(unit.getFont(), label) + 10);
        const int fieldWidth = jmin(76, jmax(40, row.getWidth() - 2 * width));
        field.setBounds(row.withSizeKeepingCentre(fieldWidth, row.getHeight()));
        unit.setBounds(field.getRight(), row.getY(), width, row.getHeight());
    }
}

}
