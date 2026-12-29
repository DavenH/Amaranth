#include "UI/WorkspaceSidebar.h"

#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/ReferenceAssetBrowser.h"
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
        case WorkspaceSidebarTab::Patterns:
            return "Patterns";
        case WorkspaceSidebarTab::Assets:
            return "Assets";
        case WorkspaceSidebarTab::Nodes:
            return "Nodes";
    }

    jassertfalse;
    return {};
}

WorkspaceSidebar::WorkspaceSidebar(ActionCallback browseCallback, ActionCallback tabCallback,
        ActionCallback collapseCallback, LibraryFavorites* favoriteStore) :
        onBrowse      (std::move(browseCallback))
    ,   onTabChanged  (std::move(tabCallback))
    ,   favorites     (favoriteStore) {
    setComponentID("workspace.sidebar");
    setLookAndFeel(&lookAndFeel);
    setWantsKeyboardFocus(true);

    styleTabButton(curves, LibraryIcon::Curves, "Curves");
    styleTabButton(presets, LibraryIcon::Presets, "Presets");
    styleTabButton(patterns, LibraryIcon::Patterns, "Patterns");
    styleTabButton(nodes, LibraryIcon::Nodes, "Nodes");
    styleTabButton(assets, LibraryIcon::Assets, "WAV references");
    curves.setComponentID("workspace.sidebar.curves");
    presets.setComponentID("workspace.sidebar.presets");
    patterns.setComponentID("workspace.sidebar.patterns");
    assets.setComponentID("workspace.sidebar.assets");
    nodes.setComponentID("workspace.sidebar.nodes");
    curves.onClick = [this] { setActiveTab(WorkspaceSidebarTab::Curves); };
    presets.onClick = [this] { setActiveTab(WorkspaceSidebarTab::Presets); };
    patterns.onClick = [this] { setActiveTab(WorkspaceSidebarTab::Patterns); };
    assets.onClick = [this] { setActiveTab(WorkspaceSidebarTab::Assets); };
    nodes.onClick = [this] { setActiveTab(WorkspaceSidebarTab::Nodes); };
    addAndMakeVisible(curves);
    addAndMakeVisible(presets);
    addAndMakeVisible(patterns);
    addAndMakeVisible(nodes);
    addAndMakeVisible(assets);

    nodeScroll.setComponentID("workspace.sidebar.nodeScroll");
    nodeScroll.setColour(juce::ScrollBar::thumbColourId, CanvasChromePalette::strongBorder);
    nodeScroll.addListener(this);
    addChildComponent(nodeScroll);

    collapse.setComponentID("workspace.sidebar.collapse");
    collapse.setTooltip("Collapse sidebar");
    collapse.setTitle(collapse.getTooltip());
    collapse.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    collapse.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    collapse.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    collapse.onClick = std::move(collapseCallback);
    addAndMakeVisible(collapse);
    updateVisibility();
}

WorkspaceSidebar::~WorkspaceSidebar() {
    nodeScroll.removeListener(this);
    setLookAndFeel(nullptr);
}

void WorkspaceSidebar::configurePatterns(
        PatternBrowser::SelectCallback select,
        PatternBrowser::EditCallback edit,
        PatternBrowser::CreateCallback create,
        PatternBrowser::RenameCallback rename,
        PatternBrowser::DeleteCallback remove) {
    patternBrowser = std::make_unique<PatternBrowser>(
            std::move(select), std::move(edit), std::move(create), favorites,
            std::move(rename), std::move(remove));
    patternBrowser->setPlaybackToggleCallback(onTogglePlayback);
    addChildComponent(*patternBrowser);
    resized();
    updateVisibility();
}

void WorkspaceSidebar::setPatterns(
        std::vector<PatternRecord> records,
        const juce::String& selectedId) {
    if (patternBrowser != nullptr) {
        patternBrowser->setRecords(std::move(records), selectedId);
    }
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

void WorkspaceSidebar::setPlaybackToggleCallback(ActionCallback callback) {
    onTogglePlayback = std::move(callback);
    if (patternBrowser != nullptr) {
        patternBrowser->setPlaybackToggleCallback(onTogglePlayback);
    }
}

std::vector<std::pair<juce::String, juce::Rectangle<float>>>
WorkspaceSidebar::pointerTargetsForAutomation() const {
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> targets {
            { "workspace.sidebar.curves", curves.getBounds().toFloat() },
            { "workspace.sidebar.presets", presets.getBounds().toFloat() },
            { "workspace.sidebar.patterns", patterns.getBounds().toFloat() },
            { "workspace.sidebar.nodes", nodes.getBounds().toFloat() },
            { "workspace.sidebar.assets", assets.getBounds().toFloat() }
    };
    if (minimized) {
        return targets;
    }
    targets.push_back({ collapse.getComponentID(), collapse.getBounds().toFloat() });
    if (tab == WorkspaceSidebarTab::Patterns && patternBrowser != nullptr) {
        for (const auto& [id, bounds] : patternBrowser->pointerTargetsForAutomation()) {
            targets.push_back({ id, bounds.translated(
                    (float) patternBrowser->getX(), (float) patternBrowser->getY()) });
        }
    }
    if (tab == WorkspaceSidebarTab::Assets && assetBrowser != nullptr) {
        for (const auto& [id, bounds] : assetBrowser->pointerTargetsForAutomation()) {
            targets.push_back({ id, bounds.translated(
                    (float) assetBrowser->getX(), (float) assetBrowser->getY()) });
        }
    }
    return targets;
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
    if (minimized) {
        return true;
    }
    if (tab == WorkspaceSidebarTab::Nodes && nodePaletteHitTest != nullptr
            && nodePaletteHitTest({ x, y })) {
        return false;
    }
    return tab != WorkspaceSidebarTab::Curves
            || juce::Rectangle<int>(0, 0, getWidth(), CanvasChromeMetrics::sidebarTabHeight).contains(x, y);
}

void WorkspaceSidebar::paint(juce::Graphics& graphics) {
    const auto bounds = getLocalBounds().toFloat();
    graphics.setColour(CanvasChromePalette::dockSurface);
    if (minimized) {
        graphics.fillRect(bounds);
        graphics.setColour(CanvasChromePalette::border);
        graphics.drawHorizontalLine(patterns.getBottom() + 8, 10.f, bounds.getRight() - 10.f);
        graphics.drawVerticalLine(getWidth() - 1, 0.f, bounds.getBottom());
        return;
    }
    const auto header = bounds.withHeight((float) CanvasChromeMetrics::sidebarTabHeight);
    graphics.fillRect(tab == WorkspaceSidebarTab::Curves || tab == WorkspaceSidebarTab::Nodes
            ? header : bounds);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(CanvasChromeMetrics::sidebarTabHeight, 0.f, bounds.getRight());
    graphics.drawVerticalLine(patterns.getRight() + 8, 10.f, 36.f);
    graphics.drawVerticalLine(getWidth() - 1, 0.f, header.getBottom());
    graphics.setColour(CanvasChromePalette::mutedText);
    WorkspaceDock::paintIcon(graphics, collapse.getBounds().toFloat(), WorkspaceDockIcon::ChevronLeft);
    graphics.setColour(CanvasChromePalette::navigationAccent);
    for (auto* button : { &curves, &patterns, &assets, &nodes }) {
        if (button->getToggleState()) {
            graphics.fillRoundedRectangle(
                    button->getBounds().toFloat().removeFromBottom(3.f).reduced(8.f, 0.f), 1.5f);
        }
    }
}

void WorkspaceSidebar::setCurveCount(size_t count) {
    if ((int64) curves.getProperties().getWithDefault("libraryCount", -1) == (int64) count) {
        return;
    }
    curves.getProperties().set("libraryCount", (int64) count);
    curves.setTooltip("Curves (" + String((int64) count) + " in this preset)");
    curves.setTitle(curves.getTooltip());
    curves.repaint();
}

void WorkspaceSidebar::resized() {
    auto bounds = getLocalBounds();
    if (minimized) {
        for (auto* button : { &assets, &presets, &patterns, &nodes, &curves }) {
            if (button == &nodes) {
                bounds.removeFromTop(16);
            }
            button->setBounds(bounds.removeFromTop(CanvasChromeMetrics::sidebarTabHeight));
        }
        return;
    }
    auto tabs = bounds.removeFromTop(CanvasChromeMetrics::sidebarTabHeight).reduced(8, 0);
    collapse.setBounds(tabs.removeFromRight(26));
    const int tabWidth = juce::jmax(0, (tabs.getWidth() - 16) / 5);
    assets.setBounds(tabs.removeFromLeft(tabWidth));
    presets.setBounds(tabs.removeFromLeft(tabWidth));
    patterns.setBounds(tabs.removeFromLeft(tabWidth));
    tabs.removeFromLeft(16);
    nodes.setBounds(tabs.removeFromLeft(tabWidth));
    curves.setBounds(tabs.removeFromLeft(tabWidth));
    nodeScroll.setBounds(bounds.withTrimmedLeft(juce::jmax(0, bounds.getWidth() - 12)));
    if (assetBrowser != nullptr) {
        assetBrowser->setBounds(bounds);
    }
    if (patternBrowser != nullptr) {
        patternBrowser->setBounds(bounds);
    }
}

void WorkspaceSidebar::updateVisibility() {
    collapse.setVisible(!minimized);
    curves.setToggleState(!minimized && tab == WorkspaceSidebarTab::Curves, juce::dontSendNotification);
    patterns.setToggleState(!minimized && tab == WorkspaceSidebarTab::Patterns, juce::dontSendNotification);
    nodes.setToggleState(!minimized && tab == WorkspaceSidebarTab::Nodes, juce::dontSendNotification);
    assets.setToggleState(!minimized && tab == WorkspaceSidebarTab::Assets, juce::dontSendNotification);
    nodeScroll.setVisible(nodes.getToggleState());
    if (assetBrowser != nullptr) {
        assetBrowser->setVisible(assets.getToggleState());
    }
    if (patternBrowser != nullptr) {
        patternBrowser->setVisible(patterns.getToggleState());
    }
    repaint();
}

void WorkspaceSidebar::configureAssets(ReferenceAssetBrowser& browser) {
    assetBrowser = &browser;
    addChildComponent(browser);
    resized();
    updateVisibility();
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
