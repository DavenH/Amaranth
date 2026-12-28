#include "UI/DialogLookAndFeel.h"

#include "UI/ButtonPainting.h"

namespace Amaranth {
using namespace juce;

DialogLookAndFeel::DialogLookAndFeel(const DialogColours& palette) : colours(palette) {
    setColour(AlertWindow::backgroundColourId, colours.surface);
    setColour(AlertWindow::outlineColourId, colours.border);
    setColour(AlertWindow::textColourId, colours.text);
    setColour(TextEditor::backgroundColourId, colours.field);
    setColour(TextEditor::textColourId, colours.text);
    setColour(TextEditor::outlineColourId, colours.border);
    setColour(TextEditor::focusedOutlineColourId, colours.accent);
    setColour(TextEditor::highlightColourId, colours.selection);
    setColour(TextEditor::highlightedTextColourId, colours.text);
    setColour(CaretComponent::caretColourId, colours.text);
    setColour(ComboBox::backgroundColourId, colours.field);
    setColour(ComboBox::outlineColourId, colours.border);
    setColour(ComboBox::textColourId, colours.text);
    setColour(ComboBox::arrowColourId, colours.text);
    setColour(PopupMenu::backgroundColourId, colours.surface);
    setColour(PopupMenu::textColourId, colours.text);
    setColour(PopupMenu::highlightedBackgroundColourId, colours.selection);
    setColour(PopupMenu::highlightedTextColourId, colours.text);
    setColour(TextButton::textColourOffId, colours.text);
    setColour(TextButton::textColourOnId, colours.text);
}

int DialogLookAndFeel::getAlertWindowButtonHeight() {
    return colours.button ? 28 : LookAndFeel_V4::getAlertWindowButtonHeight();
}

void DialogLookAndFeel::drawButtonBackground(Graphics& graphics, Button& button,
        const Colour&, bool over, bool down) {
    const bool focused = button.isEnabled() && button.hasKeyboardFocus(true);
    if (!colours.button) {
        paintButtonBackground(graphics, button, over);
        if (focused) {
            graphics.setColour(down ? colours.selection.darker(0.18f) : colours.selection);
            graphics.fillRect(button.getLocalBounds().reduced(3));
        }
        return;
    }
    const auto idle = colours.button->interpolatedWith(colours.selection, over ? 0.5f : 0.f);
    const auto face = focused || down ? colours.selection : idle;
    const auto bounds = button.getLocalBounds().toFloat().reduced(1.f);
    graphics.setColour(face);
    graphics.fillRoundedRectangle(bounds, 4.f);
    graphics.setColour(focused ? colours.accent : colours.border);
    graphics.drawRoundedRectangle(bounds, 4.f, focused ? 1.5f : 1.f);
}

void DialogLookAndFeel::drawButtonText(Graphics& graphics, TextButton& button, bool over, bool down) {
    if (colours.button) {
        LookAndFeel_V4::drawButtonText(graphics, button, over, down);
    } else {
        paintButtonText(graphics, button);
    }
}

Font DialogLookAndFeel::getAlertWindowTitleFont() {
    return Font(FontOptions(18.f).withStyle("Bold"));
}

Font DialogLookAndFeel::getAlertWindowMessageFont() {
    return Font(FontOptions(colours.button ? 15.f : 13.f));
}

Font DialogLookAndFeel::getAlertWindowFont() {
    return Font(FontOptions(13.f));
}

void DialogLookAndFeel::drawAlertBox(Graphics& graphics, AlertWindow& alert,
        const Rectangle<int>& textArea, TextLayout& layout) {
    graphics.fillAll(alert.findColour(AlertWindow::backgroundColourId));
    graphics.setColour(alert.findColour(AlertWindow::outlineColourId));
    graphics.drawRect(alert.getLocalBounds(), 1);
    const auto bounds = colours.button ? alert.getLocalBounds().reduced(10, 16) : textArea;
    layout.draw(graphics, bounds.toFloat());
}

StyledAlertWindow::StyledAlertWindow(const String& title, const String& message,
        Component* associated, const DialogColours& colours) :
        AlertWindow(title, message, MessageBoxIconType::NoIcon, associated)
    ,   theme(colours)
    ,   compact(colours.button.has_value()) {
    setLookAndFeel(&theme);
}

void StyledAlertWindow::visibilityChanged() {
    AlertWindow::visibilityChanged();
    if (!compact || !isVisible() || getNumButtons() == 0) {
        return;
    }

    // JUCE has finished laying out the message and labels. Keep their wrapping
    // and field order, with a common inset and a compact action row.
    constexpr int inset = 16;
    constexpr int gap = 8;
    int bottom = 0;
    for (auto* child : getChildren()) {
        auto* field = dynamic_cast<TextEditor*>(child);
        if (!field && !dynamic_cast<ComboBox*>(child)) {
            continue;
        }
        child->setBounds(inset, child->getY() - 8, getWidth() - 2 * inset, 26);
        bottom = jmax(bottom, child->getBottom());
        if (field) {
            field->setIndents(7, 4);
        }
    }

    const int height = theme.getAlertWindowButtonHeight();
    const int y = bottom > 0 ? bottom + inset : getHeight() - height - 26;
    setBounds(getBounds().withSizeKeepingCentre(getWidth(), y + height + inset));
    int right = getWidth() - inset;
    for (int i = getNumButtons(); --i >= 0;) {
        auto* button = getButton(i);
        right -= button->getWidth();
        button->setTopLeftPosition(right, y);
        right -= gap;
    }
}

StyledAlertWindow::~StyledAlertWindow() {
    setLookAndFeel(nullptr);
}

}
