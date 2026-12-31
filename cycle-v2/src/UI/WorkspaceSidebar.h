#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "UI/PresetBrowserLookAndFeel.h"
#include "UI/LibraryIconRenderer.h"

namespace CycleV2 {

enum class WorkspaceSidebarTab {
    Curves,
    Presets,
    Nodes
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
            ActionCallback collapseCallback, juce::Component* auditionControls = nullptr);
    ~WorkspaceSidebar() override;

    void setMinimized(bool minimized);
    void setActiveTab(WorkspaceSidebarTab tab);
    WorkspaceSidebarTab activeTab() const { return tab; }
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
    ActionCallback onCollapse;
    ActionCallback onTabChanged;
    juce::Component::SafePointer<juce::Component> audition;
    PresetBrowserLookAndFeel lookAndFeel;
    juce::ScrollBar nodeScroll { true };
    juce::TextButton curves { "CURVES" };
    juce::TextButton presets { "PRESETS" };
    juce::TextButton nodes { "NODES" };
    WorkspaceSidebarTab tab { WorkspaceSidebarTab::Nodes };
    bool minimized {};
};

}
