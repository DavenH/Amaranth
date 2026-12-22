#include "UI/DialogLookAndFeel.h"

#include "UI/ButtonPainting.h"

namespace Amaranth {
using namespace juce;

DialogLookAndFeel::DialogLookAndFeel(Colour selection) : focus(selection) {
    setColour(AlertWindow::outlineColourId, CanvasChromePalette::border);
    setColour(TextEditor::backgroundColourId, CanvasChromePalette::insetBackground);
    setColour(TextEditor::textColourId, CanvasChromePalette::text);
    setColour(TextEditor::focusedOutlineColourId, CanvasChromePalette::patternAutomation);
    setColour(ComboBox::backgroundColourId, CanvasChromePalette::insetBackground);
    setColour(ComboBox::outlineColourId, CanvasChromePalette::border);
    setColour(ComboBox::textColourId, CanvasChromePalette::text);
    setColour(PopupMenu::highlightedBackgroundColourId, focus);
    setColour(AlertWindow::backgroundColourId, CanvasChromePalette::dockSurface);
    setColour(AlertWindow::textColourId, CanvasChromePalette::text);
}

void DialogLookAndFeel::drawButtonBackground(Graphics& graphics, Button& button,
        const Colour&, bool over, bool down) {
    paintButtonBackground(graphics, button, over);
    if (button.isEnabled() && button.hasKeyboardFocus(true)) {
        graphics.setColour(down ? focus.darker(0.18f) : focus);
        graphics.fillRect(button.getLocalBounds().reduced(3));
    }
}

void DialogLookAndFeel::drawButtonText(Graphics& graphics, TextButton& button, bool, bool) {
    paintButtonText(graphics, button);
}

Font DialogLookAndFeel::getAlertWindowTitleFont() {
    return Font(FontOptions(18.f).withStyle("Bold"));
}

Font DialogLookAndFeel::getAlertWindowMessageFont() {
    return Font(FontOptions(13.f));
}

Font DialogLookAndFeel::getAlertWindowFont() {
    return getAlertWindowMessageFont();
}

void DialogLookAndFeel::drawAlertBox(Graphics& graphics, AlertWindow& alert,
        const Rectangle<int>& textArea, TextLayout& layout) {
    graphics.fillAll(alert.findColour(AlertWindow::backgroundColourId));
    graphics.setColour(alert.findColour(AlertWindow::outlineColourId));
    graphics.drawRect(alert.getLocalBounds(), 1);
    layout.draw(graphics, textArea.toFloat());
}

StyledAlertWindow::StyledAlertWindow(const String& title, const String& message,
        Component* associated, Colour selection) :
        AlertWindow(title, message, MessageBoxIconType::NoIcon, associated)
    ,   theme(selection) {
    setLookAndFeel(&theme);
}

StyledAlertWindow::~StyledAlertWindow() {
    setLookAndFeel(nullptr);
}

}
