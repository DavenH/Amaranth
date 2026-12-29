#include "UI/ReferenceTrayBar.h"

#include "UI/CanvasChromePalette.h"
#include "UI/CanvasUtilityDock.h"
#include "UI/ReferenceAssetBrowser.h"
#include "UI/LibraryIconRenderer.h"

namespace CycleV2 {

ReferenceTrayBar::ReferenceTrayBar() {
    setLookAndFeel(&lookAndFeel);
    LibraryIconRenderer::configure(disclosure, LibraryIcon::Tray, "Expand or collapse Visual References");
    disclosure.getProperties().set("leadingIcon", true);
    LibraryIconRenderer::configure(browse, LibraryIcon::Assets, "Browse audio assets");
    LibraryIconRenderer::configure(import, LibraryIcon::Import, "Import audio...");
    disclosure.setComponentID("comparison.toggle");
    browse.setComponentID("comparison.assets");
    import.setComponentID("comparison.import");
    disclosure.setTooltip("Expand or collapse visual references and pinned Spies");
    browse.setTooltip("Browse audio assets to audition or add a wave reference");
    for (auto* button : { &disclosure, &browse, &import }) {
        button->setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        button->setColour(juce::TextButton::buttonOnColourId, CanvasChromePalette::border);
        button->setColour(juce::TextButton::textColourOffId, CanvasChromePalette::text);
        addAndMakeVisible(*button);
    }
    disclosure.onClick = [this] {
        if (onToggle) {
            onToggle();
        }
    };
    browse.onClick = [this] {
        if (onBrowse) {
            onBrowse();
        }
    };
    import.onClick = [this] {
        if (onImport) {
            onImport();
        }
    };
    setExpanded(false);
}

ReferenceTrayBar::~ReferenceTrayBar() {
    setLookAndFeel(nullptr);
}

void ReferenceTrayBar::setExpanded(bool value) {
    expanded = value;
    browse.setVisible(value);
    import.setVisible(value);
    disclosure.setToggleState(value, juce::dontSendNotification);
    repaint();
}

bool ReferenceTrayBar::isInterestedInDragSource(const SourceDetails& source) {
    return ReferenceAssetBrowser::referenceIdFromDrag(source.description).isNotEmpty();
}

void ReferenceTrayBar::itemDropped(const SourceDetails& source) {
    highlighted = false;
    repaint();
    const auto id = ReferenceAssetBrowser::referenceIdFromDrag(source.description);
    if (onDrop && id.isNotEmpty()) {
        onDrop(id);
    }
}

void ReferenceTrayBar::itemDragEnter(const SourceDetails&) {
    highlighted = true;
    repaint();
}

void ReferenceTrayBar::itemDragExit(const SourceDetails&) {
    highlighted = false;
    repaint();
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>>
ReferenceTrayBar::pointerTargetsForAutomation() const {
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> targets {
            { disclosure.getComponentID(), disclosure.getBounds().toFloat() },
            { "comparison.drop", getLocalBounds().toFloat() }
    };
    if (expanded) {
        targets.push_back({ browse.getComponentID(), browse.getBounds().toFloat() });
        targets.push_back({ import.getComponentID(), import.getBounds().toFloat() });
    }
    return targets;
}

void ReferenceTrayBar::paint(juce::Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    const int left = getWidth() - CanvasUtilityDock::referenceToggleWidth;
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawVerticalLine(left, 5.f, (float) getHeight() - 5.f);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(juce::FontOptions(12.f).withStyle("Bold"));
    graphics.drawText("Visual References", left + 44, 0, 116, getHeight(),
            juce::Justification::centredLeft);
    juce::Path chevron;
    const float y = (float) getHeight() * 0.5f;
    const float x = (float) getWidth() - 16.f;
    const float direction = expanded ? 2.f : -2.f;
    chevron.startNewSubPath(x - 4.f, y - direction);
    chevron.lineTo(x, y + direction);
    chevron.lineTo(x + 4.f, y - direction);
    graphics.strokePath(chevron, juce::PathStrokeType(1.5f));
    if (highlighted) {
        graphics.setColour(CanvasChromePalette::navigationAccent);
        graphics.drawRect(getLocalBounds(), 2);
    }
}

void ReferenceTrayBar::resized() {
    auto bounds = getLocalBounds();
    disclosure.setBounds(bounds.removeFromRight(CanvasUtilityDock::referenceToggleWidth).reduced(6, 2));
    bounds = bounds.reduced(0, 2);
    browse.setBounds(bounds.removeFromLeft(32));
    bounds.removeFromLeft(6);
    import.setBounds(bounds.removeFromLeft(32));
}

}
