#include "UI/WorkspaceSidebar.h"

#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

std::optional<WorkspaceSidebarTab> workspaceSidebarTabForShortcut(
        const juce::KeyPress& key) {
    if (key.getModifiers().isAnyModifierKeyDown()) {
        return std::nullopt;
    }
    const int keyCode = juce::CharacterFunctions::toLowerCase(key.getKeyCode());
    if (keyCode == 'c') {
        return WorkspaceSidebarTab::Curves;
    }
    if (keyCode == 'p') {
        return WorkspaceSidebarTab::Presets;
    }
    return std::nullopt;
}

juce::String workspaceSidebarTabName(WorkspaceSidebarTab tab) {
    switch (tab) {
        case WorkspaceSidebarTab::Curves:
            return "Curves";
        case WorkspaceSidebarTab::Presets:
            return "Presets";
        case WorkspaceSidebarTab::Nodes:
            return "Nodes";
    }

    jassertfalse;
    return {};
}

WorkspaceSidebar::WorkspaceSidebar(ActionCallback browseCallback, ActionCallback tabCallback,
        ActionCallback collapseCallback) :
        onBrowse      (std::move(browseCallback))
    ,   onCollapse    (std::move(collapseCallback))
    ,   onTabChanged  (std::move(tabCallback)) {
    setComponentID("workspace.sidebar");
    setLookAndFeel(&lookAndFeel);
    setWantsKeyboardFocus(true);

    styleTabButton(nodes, LibraryIcon::Nodes, "Nodes");
    styleTabButton(curves, LibraryIcon::Curves, "Curves");
    styleTabButton(presets, LibraryIcon::Presets, "Browse presets and samples");
    nodes.setComponentID("workspace.sidebar.nodes");
    curves.setComponentID("workspace.sidebar.curves");
    presets.setComponentID("workspace.sidebar.presets");
    const auto toggle = [this](WorkspaceSidebarTab next) {
        if (!minimized && tab == next) {
            onCollapse();
        } else {
            setActiveTab(next);
        }
    };
    nodes.onClick = [toggle] { toggle(WorkspaceSidebarTab::Nodes); };
    curves.onClick = [toggle] { toggle(WorkspaceSidebarTab::Curves); };
    presets.onClick = [this] { onBrowse(); };
    addAndMakeVisible(nodes);
    addAndMakeVisible(curves);
    addAndMakeVisible(presets);

    nodeScroll.setComponentID("workspace.sidebar.nodeScroll");
    nodeScroll.setColour(juce::ScrollBar::thumbColourId, CanvasChromePalette::strongBorder);
    nodeScroll.addListener(this);
    addChildComponent(nodeScroll);

    updateVisibility();
}

WorkspaceSidebar::~WorkspaceSidebar() {
    nodeScroll.removeListener(this);
    setLookAndFeel(nullptr);
}

void WorkspaceSidebar::setActiveTab(WorkspaceSidebarTab nextTab) {
    if (nextTab == WorkspaceSidebarTab::Presets) {
        onBrowse();
        return;
    }
    tab = nextTab;
    updateVisibility();
    onTabChanged();
}

void WorkspaceSidebar::setMinimized(bool shouldMinimize) {
    if (minimized == shouldMinimize) {
        return;
    }
    minimized = shouldMinimize;
    updateVisibility();
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>>
WorkspaceSidebar::pointerTargetsForAutomation() const {
    return {
        { nodes.getComponentID(), nodes.getBounds().toFloat() },
        { curves.getComponentID(), curves.getBounds().toFloat() },
        { presets.getComponentID(), presets.getBounds().toFloat() }
    };
}

void WorkspaceSidebar::setNodeScrollRange(float visibleHeight, float maximumOffset, float offset) {
    nodeScroll.setRangeLimits(0.0, visibleHeight + maximumOffset, juce::dontSendNotification);
    nodeScroll.setCurrentRange(offset, visibleHeight, juce::dontSendNotification);
}

void WorkspaceSidebar::scrollNodes(float deltaY) {
    nodeScroll.setCurrentRangeStart(nodeScroll.getCurrentRangeStart() - deltaY * 420.0,
            juce::sendNotificationSync);
}

void WorkspaceSidebar::scrollBarMoved(juce::ScrollBar*, double offset) {
    if (onNodeScroll) {
        onNodeScroll((float) offset);
    }
}

bool WorkspaceSidebar::hitTest(int x, int y) {
    if (y < CanvasUtilityDock::preferredKeyboardHeight) {
        return x < navigationWidth;
    }
    return !minimized && tab == WorkspaceSidebarTab::Nodes
            && (!nodePaletteHitTest || !nodePaletteHitTest({ x, y }));
}

void WorkspaceSidebar::paint(juce::Graphics& graphics) {
    const auto header = getLocalBounds().withSize(navigationWidth, (int) CanvasUtilityDock::preferredKeyboardHeight);
    graphics.setColour(CanvasChromePalette::dockSurface);
    graphics.fillRect(header);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(header.getBottom() - 1, 0.f, (float) header.getRight());
    graphics.drawVerticalLine(curves.getRight() + 3, 14.f, header.getBottom() - 14.f);
    if (!minimized) {
        const auto& active = tab == WorkspaceSidebarTab::Nodes ? nodes : curves;
        graphics.setColour(CanvasChromePalette::navigationAccent);
        graphics.fillRoundedRectangle(active.getBounds().toFloat().removeFromBottom(3.f).reduced(6.f, 0.f), 1.5f);
    }
}

void WorkspaceSidebar::setCurveCount(size_t count) {
    if ((juce::int64) curves.getProperties().getWithDefault("libraryCount", -1) == (juce::int64) count) {
        return;
    }
    curves.getProperties().set("libraryCount", (juce::int64) count);
    curves.setTooltip("Curves (" + juce::String((juce::int64) count) + " in this preset)");
    curves.setTitle(curves.getTooltip());
    curves.repaint();
}

void WorkspaceSidebar::resized() {
    auto area = getLocalBounds();
    auto header = area.removeFromTop((int) CanvasUtilityDock::preferredKeyboardHeight).withWidth(navigationWidth);
    header.removeFromLeft(6);
    nodes.setBounds(header.removeFromLeft(40));
    curves.setBounds(header.removeFromLeft(40));
    header.removeFromLeft(6);
    presets.setBounds(header);
    nodeScroll.setBounds(area.removeFromRight(12));
}

void WorkspaceSidebar::updateVisibility() {
    curves.setToggleState(!minimized && tab == WorkspaceSidebarTab::Curves, juce::dontSendNotification);
    nodes.setToggleState(!minimized && tab == WorkspaceSidebarTab::Nodes, juce::dontSendNotification);
    nodeScroll.setVisible(nodes.getToggleState());
    repaint();
}

void WorkspaceSidebar::styleTabButton(juce::TextButton& button,
        LibraryIcon icon, const juce::String& name) {
    LibraryIconRenderer::configure(button, icon, name);
    button.getProperties().set("sidebarTab", true);
    button.setClickingTogglesState(false);
    button.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    button.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    button.setColour(juce::TextButton::textColourOffId, CanvasChromePalette::mutedText);
}

}
