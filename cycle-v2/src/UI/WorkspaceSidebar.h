#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "App/LibraryFavorites.h"
#include "UI/PresetBrowserLookAndFeel.h"
#include "UI/PatternBrowser.h"
#include "UI/LibraryIconRenderer.h"

namespace CycleV2 {

class ReferenceAssetBrowser;

enum class WorkspaceSidebarTab {
    Curves,
    Presets,
    Patterns,
    Nodes,
    Assets
};

std::optional<WorkspaceSidebarTab> workspaceSidebarTabForShortcut(
        const juce::KeyPress& key);
juce::String workspaceSidebarTabName(WorkspaceSidebarTab tab);

class WorkspaceSidebar final :
        public juce::Component
    ,   private juce::ScrollBar::Listener {
public:
    using ActionCallback = std::function<void()>;

    WorkspaceSidebar(ActionCallback browseCallback, ActionCallback tabCallback,
            ActionCallback collapseCallback, LibraryFavorites* favorites);
    ~WorkspaceSidebar() override;

    void configureAssets(ReferenceAssetBrowser& browser);
    void setMinimized(bool minimized);
    void setActiveTab(WorkspaceSidebarTab tab);
    void configurePatterns(PatternBrowser::SelectCallback select,
            PatternBrowser::EditCallback edit, PatternBrowser::CreateCallback create,
            PatternBrowser::RenameCallback rename, PatternBrowser::DeleteCallback remove);
    void setPatterns(std::vector<PatternRecord> records,
            const juce::String& selectedId);
    WorkspaceSidebarTab activeTab() const { return tab; }
    void setPlaybackToggleCallback(ActionCallback callback);
    std::vector<std::pair<juce::String, juce::Rectangle<float>>>
            pointerTargetsForAutomation() const;

    void setNodeScrollRange(float visibleHeight, float maximumOffset, float offset);
    void scrollNodes(float deltaY);
    std::function<void(float)> onNodeScroll;
    std::function<bool(juce::Point<int>)> nodePaletteHitTest;

    bool hitTest(int x, int y) override;
    void paint(juce::Graphics& graphics) override;
    void setCurveCount(size_t count);
    void resized() override;

private:
    void scrollBarMoved(juce::ScrollBar*, double offset) override;
    void updateVisibility();
    void styleTabButton(juce::TextButton& button, LibraryIcon icon, const juce::String& name);

    ActionCallback onBrowse;
    ActionCallback onTogglePlayback;
    ActionCallback onTabChanged;
    LibraryFavorites* favorites {};
    PresetBrowserLookAndFeel lookAndFeel;
    juce::ScrollBar nodeScroll { true };
    juce::TextButton collapse;
    juce::TextButton curves { "CURVES" };
    juce::TextButton presets { "PRESETS" };
    juce::TextButton patterns { "PATTERNS" };
    juce::TextButton nodes { "NODES" };
    juce::TextButton assets { "ASSETS" };
    ReferenceAssetBrowser* assetBrowser {};
    std::unique_ptr<PatternBrowser> patternBrowser;
    WorkspaceSidebarTab tab { WorkspaceSidebarTab::Nodes };
    bool minimized {};
};

}
