#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace Amaranth::Properties {

struct PropertySegmentOption {
    juce::String label;
    juce::String value;
    juce::String componentId;
    juce::String tooltip;
    std::vector<juce::Colour> ticks;
    const char* svg = nullptr;
};

class PropertySegmentedSelector final : public juce::Component {
public:
    enum class Style { Segmented, Underlined };

    explicit PropertySegmentedSelector(
            std::vector<PropertySegmentOption> options,
            std::optional<juce::Font> labelFont = std::nullopt,
            Style style = Style::Segmented);
    ~PropertySegmentedSelector() override;

    void setSelectedValue(
            const juce::String& value,
            juce::NotificationType notification = juce::dontSendNotification);
    const juce::String& selectedValue() const { return value; }
    int selectedIndex() const;
    juce::Rectangle<float> optionBounds(int index) const;
    void setHoverMessageProvider(std::function<juce::String(const juce::String&)> provider);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(const juce::String&)> onChange;

private:
    class OptionButton;

    void select(int index, juce::NotificationType notification);
    void focus(int index);

    std::vector<PropertySegmentOption> optionDefinitions;
    std::optional<juce::Font> labelFont;
    Style style;
    std::vector<std::unique_ptr<OptionButton>> buttons;
    juce::String value;
    std::function<juce::String(const juce::String&)> hoverMessageProvider;
};

}
