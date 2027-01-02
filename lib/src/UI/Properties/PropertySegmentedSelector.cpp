#include "UI/Properties/PropertySegmentedSelector.h"

#include "UI/Properties/CanvasChromeMetrics.h"
#include "UI/Properties/PropertyControlLookAndFeel.h"
#include "UI/Properties/PropertyControls.h"

namespace Amaranth::Properties {

using namespace juce;

namespace {

const Colour kText { 0xffe2e8ef };
const Colour kHoverFill { 0xffdbe5ef };

}

class PropertySegmentedSelector::OptionButton final : public TextButton {
public:
    OptionButton(
            PropertySegmentedSelector& ownerToUse,
            int indexToUse,
            int countToUse,
            const PropertySegmentOption& option) :
            TextButton (option.label)
        ,   owner  (ownerToUse)
        ,   index  (indexToUse)
        ,   count  (countToUse)
        ,   ticks  (option.ticks) {
        if (option.svg != nullptr) {
            if (auto xml = parseXML(option.svg)) {
                icon = Drawable::createFromSVG(*xml);
            }
        }
        setComponentID(option.componentId);
        setTitle(option.label);
        setDescription(option.tooltip);
        setTooltip(option.tooltip);
        setMouseCursor(MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus(true);
    }

    String getTooltip() override {
        return owner.hoverMessageProvider
                ? owner.hoverMessageProvider(owner.optionDefinitions[(size_t) index].value)
                : TextButton::getTooltip();
    }

    void paintButton(Graphics& graphics, bool highlighted, bool down) override {
        const Rectangle<float> bounds = getLocalBounds().toFloat();
        const Rectangle<float> selectorBounds {
            (float) -getX(),
            (float) -getY(),
            (float) owner.getWidth(),
            (float) owner.getHeight()
        };
        if (!getToggleState() && (highlighted || down)) {
            graphics.setColour(kHoverFill.withAlpha(down ? 0.14f : 0.08f));
            graphics.fillPath(propertySegmentPath(
                    selectorBounds.reduced(0.75f), index, count));
        }
        const float opacity = getToggleState() ? 1.f : highlighted || down ? 0.86f : 0.66f;
        if (icon) {
            icon->drawWithin(graphics, bounds.reduced(4.5f), RectanglePlacement::centred, opacity);
        } else {
            const bool themed = owner.isColourSpecified(labelColourId);
            const auto ink = themed ? owner.findColour(labelColourId) : kText;
            graphics.setColour(ink.withAlpha(opacity));
            if (themed) {
                graphics.setFont(FontOptions(14.f).withStyle(getToggleState() ? "Bold" : "Regular"));
            } else {
                graphics.setFont(getToggleState() ? owner.selectedFont : owner.normalFont);
            }
            graphics.drawText(getButtonText(), getLocalBounds().withTrimmedBottom(ticks.empty() ? 0 : 4),
                    Justification::centred);
        }
        const float start = (getWidth() - (float) ticks.size() * 9.f + 3.f) * 0.5f;
        for (size_t tick = 0; tick < ticks.size(); ++tick) {
            graphics.setColour(ticks[tick].withAlpha(getToggleState() ? 1.f : 0.7f));
            graphics.fillRoundedRectangle(start + tick * 9.f, getHeight() - 5.f, 6.f, 2.f, 1.f);
        }

        if (hasKeyboardFocus(false)) {
            graphics.setColour(propertyControlFocusColour().withAlpha(0.82f));
            graphics.strokePath(
                    propertySegmentPath(selectorBounds.reduced(1.5f), index, count),
                    PathStrokeType(CanvasChromeMetrics::focusRingWidth));
        }
    }

    bool keyPressed(const KeyPress& key) override {
        if (key == KeyPress::leftKey) {
            owner.focus(index - 1);
            return true;
        }
        if (key == KeyPress::rightKey) {
            owner.focus(index + 1);
            return true;
        }
        if (key.getKeyCode() == KeyPress::spaceKey) {
            return false;
        }
        if (key == KeyPress::returnKey) {
            owner.select(index, sendNotificationSync);
            return true;
        }
        return Button::keyPressed(key);
    }

private:
    PropertySegmentedSelector& owner;
    int index {};
    int count {};
    std::vector<Colour> ticks;
    std::unique_ptr<Drawable> icon;
};

PropertySegmentedSelector::PropertySegmentedSelector(
        std::vector<PropertySegmentOption> options,
        std::optional<Font> font,
        Style selectorStyle) :
        optionDefinitions (std::move(options))
    ,   style             (selectorStyle) {
    jassert(optionDefinitions.size() > 1);
    if (font) {
        setFonts(*font, *font);
    }
    buttons.reserve(optionDefinitions.size());
    for (size_t index = 0; index < optionDefinitions.size(); ++index) {
        auto button = std::make_unique<OptionButton>(
                *this,
                (int) index,
                (int) optionDefinitions.size(),
                optionDefinitions[index]);
        button->onClick = [this, index] {
            select((int) index, sendNotificationSync);
        };
        addAndMakeVisible(*button);
        buttons.push_back(std::move(button));
    }
    select(0, dontSendNotification);
}

PropertySegmentedSelector::~PropertySegmentedSelector() = default;

void PropertySegmentedSelector::setFonts(Font normal, Font selected) {
    normalFont = std::move(normal);
    selectedFont = std::move(selected);
    repaint();
}

void PropertySegmentedSelector::setHoverMessageProvider(
        std::function<String(const String&)> provider) {
    hoverMessageProvider = std::move(provider);
}

void PropertySegmentedSelector::setSelectedValue(
        const String& nextValue,
        NotificationType notification) {
    for (size_t index = 0; index < optionDefinitions.size(); ++index) {
        if (optionDefinitions[index].value == nextValue) {
            select((int) index, notification);
            return;
        }
    }
}

int PropertySegmentedSelector::selectedIndex() const {
    for (size_t index = 0; index < optionDefinitions.size(); ++index) {
        if (optionDefinitions[index].value == value) {
            return (int) index;
        }
    }
    return -1;
}

Rectangle<float> PropertySegmentedSelector::optionBounds(int index) const {
    return isPositiveAndBelow(index, (int) buttons.size())
            ? buttons[(size_t) index]->getBounds().toFloat()
            : Rectangle<float>();
}

void PropertySegmentedSelector::paint(Graphics& graphics) {
    if (style == Style::Underlined) {
        const auto active = optionBounds(selectedIndex()).reduced(6.f, 0.f);
        graphics.setColour(Colour(0xff94b5d8));
        graphics.fillRoundedRectangle(active.withTop(active.getBottom() - 2.f), 1.f);
        return;
    }
    if (isColourSpecified(trackColourId)) {
        const auto area = getLocalBounds().toFloat();
        graphics.setColour(findColour(trackColourId));
        graphics.fillRoundedRectangle(area, area.getHeight() * .5f);
        const auto thumb = optionBounds(selectedIndex()).reduced(3.f);
        graphics.setColour(findColour(selectionColourId));
        graphics.fillRoundedRectangle(thumb, thumb.getHeight() * .5f);
        return;
    }
    paintPropertySegmentedControl(
            graphics,
            getLocalBounds().toFloat().reduced(0.75f),
            (int) buttons.size(),
            selectedIndex());
}

void PropertySegmentedSelector::resized() {
    int left = 0;
    for (size_t index = 0; index < buttons.size(); ++index) {
        const int right = roundToInt(
                (float) getWidth() * (float) (index + 1) / (float) buttons.size());
        buttons[index]->setBounds(left, 0, right - left, getHeight());
        left = right;
    }
}

void PropertySegmentedSelector::select(
        int index,
        NotificationType notification) {
    if (!isPositiveAndBelow(index, (int) optionDefinitions.size())) {
        return;
    }
    const String nextValue = optionDefinitions[(size_t) index].value;
    value = nextValue;
    for (size_t buttonIndex = 0; buttonIndex < buttons.size(); ++buttonIndex) {
        buttons[buttonIndex]->setToggleState(
                buttonIndex == (size_t) index,
                dontSendNotification);
    }
    repaint();
    if (notification != dontSendNotification && onChange) {
        onChange(value);
    }
}

void PropertySegmentedSelector::focus(int index) {
    const int target = jlimit(0, (int) buttons.size() - 1, index);
    buttons[(size_t) target]->grabKeyboardFocus();
}

}
