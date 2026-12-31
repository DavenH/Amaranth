#pragma once

#include <JuceHeader.h>

#include <vector>

#include "UI/LibrarySearchField.h"

namespace CycleV2 {

class SidebarLibraryToolbar final : public juce::Component {
public:
    explicit SidebarLibraryToolbar(const juce::String& searchPlaceholder);

    LibrarySearchField& searchField() { return search; }
    juce::TextButton& importButton() { return import; }
    juce::TextButton& addButton() { return add; }
    juce::TextButton& trayButton() { return tray; }

    std::vector<std::pair<juce::String, juce::Rectangle<float>>>
            pointerTargetsForAutomation() const;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    LibrarySearchField search;
    juce::TextButton import { "Import" };
    juce::TextButton add { "Add" };
    juce::TextButton tray { "Tray" };
};

}
