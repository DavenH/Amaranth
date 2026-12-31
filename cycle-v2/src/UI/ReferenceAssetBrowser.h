#pragma once

#include <JuceHeader.h>

#include "Reference/ReferenceLibrary.h"
#include "UI/SidebarLibraryToolbar.h"
#include "UI/PresetBrowserSidebar.h"

namespace CycleV2 {

class WorkspaceAudioEngine;

class ReferenceAssetBrowser final : public juce::Component,
                                    private juce::Timer {
public:
    ReferenceAssetBrowser(ReferenceLibrary& library, WorkspaceAudioEngine& engine);
    ~ReferenceAssetBrowser() override;

    SidebarLibraryToolbar& header() { return toolbar; }
    void refresh();
    juce::var previewDiagnostics() const;
    std::function<void(const juce::String&)> onAdd;
    std::function<void()> onImport;
    std::function<void()> onShowTray;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>>
            pointerTargetsForAutomation() const;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    static juce::String dragDescription(const juce::String& id);
    static juce::String referenceIdFromDrag(const juce::var& description);

private:
    class List;
    void timerCallback() override;
    void audition(const juce::String& id);
    void addSelected();

    ReferenceLibrary& library;
    WorkspaceAudioEngine& engine;
    SidebarLibraryToolbar toolbar { "Search samples..." };
    PresetBrowserSidebar folders;
    juce::Viewport folderViewport;
    juce::Viewport viewport;
    std::unique_ptr<List> list;
    bool lastAuditioning {};
    juce::String lastAuditionPath;
};

}
