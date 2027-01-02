#pragma once

#include <JuceHeader.h>

#include <functional>
#include <optional>
#include <vector>

#include "VerticalDialDrag.h"

namespace Amaranth::Properties {

namespace PropertyControlMetrics {

constexpr int inlineGap = 8;
constexpr int labelWidth = 88;
constexpr int valueWidth = 60;
constexpr int rowHeight = 30;
constexpr int rowGap = 6;
constexpr int sectionGap = 16;
constexpr int compactRowHeight = 50;
constexpr int minimumUsableTrackWidth = 140;
constexpr int compactLabelHeight = 18;
constexpr int dialCaptionHeight = 16;
constexpr int compactSliderTop = 14;
constexpr int railContentInset = 12;
constexpr int groupLabelHeight = 18;
constexpr float groupLabelFontSize = 9.5f;
constexpr float groupLabelTextGap = 2.5f;
constexpr float visibleTrackHeight = 2.f;
constexpr float visibleRailHeight = 5.f;
constexpr float thumbWidth = 8.f;
constexpr float indicatorWidth = 1.5f;
constexpr float indicatorHeight = 17.f;
constexpr float morphRowHeight = 36.f;
constexpr float morphRowStride = 44.f;
constexpr float morphKeyboardFocusSlotWidth = 24.f;

}

namespace VertexPropertyMetrics {

constexpr float labelWidth = 60.f;
constexpr float guideWidth = 40.f;
constexpr float gainSize = 24.f;
constexpr float cellGap = 6.f;
constexpr float columnInset = 8.f;
constexpr float rowChromeWidth = labelWidth + guideWidth + gainSize + 3.f * cellGap;
constexpr float minimumColumnWidth = PropertyControlMetrics::minimumUsableTrackWidth
        + rowChromeWidth + 2.f * columnInset;
constexpr float maximumColumnWidth = minimumColumnWidth + 80.f;

}

struct PropertySliderLayout {
    bool compact {};
    juce::Rectangle<int> label;
    juce::Rectangle<int> slider;
    juce::Rectangle<int> value;
    juce::Rectangle<float> track;

    int usableTrackWidth() const;
};

struct PropertyGroupLabelLayout {
    juce::Rectangle<float> text;
    juce::Rectangle<float> leftRule;
    juce::Rectangle<float> rightRule;
};

class PropertySliderRow;

struct PropertyValueText {
    juce::String number;
    juce::String unit;
};

bool operator==(const PropertyValueText& lhs, const PropertyValueText& rhs);
PropertyValueText splitPropertyValueText(const juce::String& text);

juce::Rectangle<int> propertyRailContentBounds(juce::Rectangle<int> railBounds);
PropertySliderLayout propertySliderLayout(
        juce::Rectangle<int> bounds,
        bool showsValue,
        int labelWidth = PropertyControlMetrics::labelWidth,
        int gap = PropertyControlMetrics::inlineGap,
        int valueWidth = PropertyControlMetrics::valueWidth,
        bool forceCompact = false,
        int compactSliderTop = PropertyControlMetrics::compactSliderTop);
PropertyGroupLabelLayout propertyGroupLabelLayout(
        juce::Rectangle<float> bounds,
        float textWidth);
juce::Path propertySegmentPath(
        juce::Rectangle<float> bounds,
        int segmentIndex,
        int segmentCount);
void paintPropertyGroupLabel(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        const juce::String& text);
void paintPropertySegmentedControl(
        juce::Graphics& graphics,
        juce::Rectangle<float> bounds,
        int segmentCount,
        int selectedSegment);
void stylePropertyLabel(juce::Label& label, const juce::String& text);
void stylePropertyButton(juce::TextButton& button, const juce::String& text);
juce::String formatPropertyReal(double value);
std::optional<double> parsePropertyNumber(
        juce::String text,
        const juce::String& suffix = {});
juce::String formatPropertyPercentage(double value);
std::optional<double> parsePropertyPercentage(const juce::String& text);
juce::String formatPropertyFrequency(double frequency);
std::optional<double> parsePropertyFrequency(
        juce::String text,
        double minimum,
        double maximum);
juce::var propertySliderRowAutomationState(const PropertySliderRow& row);

class PropertyGroupLabel final : public juce::Component {
public:
    explicit PropertyGroupLabel(juce::String text);

    void setText(juce::String text);
    const juce::String& getText() const { return labelText; }
    void paint(juce::Graphics& graphics) override;

private:
    juce::String labelText;
};

juce::var propertyGroupLabelAutomationState(const PropertyGroupLabel& label);

class PrecisionSlider final : public juce::Slider {
public:
    using KeyboardStepper = std::function<double(double, bool, bool)>;
    using KeyboardTargetHandler = std::function<void()>;
    using KeyboardShortcutHandler = std::function<bool(const juce::KeyPress&)>;
    using ValueSnapper = std::function<double(double, DragMode)>;

    struct Landmark {
        double value {};
        juce::String label;
    };

    PrecisionSlider();
    ~PrecisionSlider() override;

    void setRelativeDragDistance(int pixels);
    void setKeyboardSteps(double ordinary, double fine);
    void setKeyboardStepper(KeyboardStepper stepper);
    void setKeyboardTargetHandler(KeyboardTargetHandler handler);
    void setKeyboardShortcutHandler(KeyboardShortcutHandler handler);
    void setValueSnapper(ValueSnapper snapper);
    void setLandmarks(std::vector<Landmark> landmarks);
    void setTrackEndInset(float inset);
    void setIndicatorHeight(float height);
    float getIndicatorHeight() const { return indicatorHeight; }
    void setMorphPresentation(juce::Colour accent);
    void setValueFromKeyboard(double value);
    float getTrackEndInset() const { return trackEndInset; }
    juce::Rectangle<float> visibleTrackBounds() const;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void focusGained(juce::Component::FocusChangeType cause) override;
    bool keyPressed(const juce::KeyPress& key) override;
    double snapValue(double attemptedValue, DragMode dragMode) override;
    void paint(juce::Graphics& graphics) override;

private:
    void applyKeyboardStep(double amount);

    int dragPixels {};
    VerticalDialDrag dialDrag;
    double ordinaryKeyboardStep { 0.01 };
    double fineKeyboardStep { 0.001 };
    KeyboardStepper keyboardStepper;
    KeyboardTargetHandler keyboardTargetHandler;
    KeyboardShortcutHandler keyboardShortcutHandler;
    ValueSnapper valueSnapper;
    std::vector<Landmark> landmarks;
    std::optional<juce::Colour> morphAccent;
    float indicatorHeight { PropertyControlMetrics::indicatorHeight };
    float trackEndInset { PropertyControlMetrics::thumbWidth * 0.5f };
};

class PropertySliderRow : private juce::Slider::Listener {
public:
    using ValueFormatter = std::function<juce::String(double)>;
    using ValueParser = std::function<std::optional<double>(const juce::String&)>;

    PropertySliderRow(juce::Component& owner, const juce::String& labelText);
    ~PropertySliderRow() override;

    void setBounds(
            juce::Rectangle<int> bounds,
            int labelWidth = PropertyControlMetrics::labelWidth,
            int gap = PropertyControlMetrics::inlineGap,
            int valueWidth = PropertyControlMetrics::valueWidth);
    void configureValuePresentation(
            ValueFormatter formatter,
            ValueParser parser,
            double defaultValue,
            double ordinaryKeyboardStep,
            double fineKeyboardStep,
            const juce::String& help);
    void setCompactLayout(bool shouldUseCompactLayout, int sliderTop = PropertyControlMetrics::compactSliderTop);
    void setValueJustification(juce::Justification justification);
    void refreshValueText();

    const PropertySliderLayout& currentLayout() const { return layout; }
    bool valueTextIsValid() const { return !invalidValueText; }
    juce::String valueText() const;
    juce::String numericValueText() const { return value.getText(); }
    juce::String unitText() const { return unit.getText(); }

    juce::Label label;
    PrecisionSlider slider;
    juce::Label value;
    juce::Label unit;

private:
    void sliderValueChanged(juce::Slider* changedSlider) override;
    void commitValueText();
    void syncValueText();
    void updateValueState();
    void layoutValueComponents();

    bool invalidValueText {};
    bool syncingValueText {};
    bool forceCompactLayout {};
    int compactSliderTop { PropertyControlMetrics::compactSliderTop };
    juce::Justification valueJustification { juce::Justification::centredRight };
    ValueFormatter formatter;
    ValueParser parser;
    PropertySliderLayout layout;
};

}
