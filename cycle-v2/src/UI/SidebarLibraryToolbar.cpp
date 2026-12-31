#include "UI/SidebarLibraryToolbar.h"

#include "UI/CanvasChromePalette.h"

namespace CycleV2 {

SidebarLibraryToolbar::SidebarLibraryToolbar(
        const juce::String& searchPlaceholder) :
        search(searchPlaceholder) {
    addAndMakeVisible(search);
    for (auto* button : { &import, &add, &tray }) {
        button->setColour(juce::TextButton::buttonColourId,
                CanvasChromePalette::restingControlSurface);
        button->setColour(juce::TextButton::buttonOnColourId, CanvasChromePalette::border);
        button->setColour(juce::TextButton::textColourOffId,
                CanvasChromePalette::text);
        addAndMakeVisible(*button);
    }
    import.setColour(juce::TextButton::buttonColourId,
            CanvasChromePalette::navigationAccent.withAlpha(0.18f));
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>>
SidebarLibraryToolbar::pointerTargetsForAutomation() const {
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> targets;
    for (const auto* component : { static_cast<const juce::Component*>(&search),
            static_cast<const juce::Component*>(&import),
            static_cast<const juce::Component*>(&add),
            static_cast<const juce::Component*>(&tray) }) {
        if (component->isVisible()) {
            targets.push_back({ component->getComponentID(),
                    component->getBounds().toFloat() });
        }
    }
    return targets;
}

void SidebarLibraryToolbar::paint(juce::Graphics& graphics) {
    const auto groupBounds = import.getBounds().getUnion(tray.getBounds());
    const auto group = groupBounds.expanded(2, 2).toFloat();
    graphics.setColour(CanvasChromePalette::raisedSurface);
    graphics.fillRoundedRectangle(group, 5.f);
    graphics.setColour(CanvasChromePalette::border.withAlpha(0.5f));
    graphics.drawRoundedRectangle(group.reduced(0.5f), 5.f, 1.f);
}

void SidebarLibraryToolbar::resized() {
    auto bounds = getLocalBounds().withTrimmedRight(6);
    for (auto* button : { &tray, &add, &import }) {
        button->setBounds(bounds.removeFromRight(32).withSizeKeepingCentre(32, 28));
        bounds.removeFromRight(8);
    }
    search.setBounds(bounds.withTrimmedRight(8));
}

}
