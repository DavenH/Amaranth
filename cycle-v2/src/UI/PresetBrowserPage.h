#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <vector>

#include "App/LibraryFavorites.h"
#include "UI/PresetBrowserComponents.h"
#include "UI/PresetBrowserSidebar.h"
#include "UI/PresetPackMenu.h"
#include "UI/PresetBrowserLookAndFeel.h"
#include "UI/PresetThumbnailCache.h"
#include "UI/LibrarySearchField.h"

namespace CycleV2 {

class ReferenceAssetBrowser;

class PresetBrowserPage final : public juce::Component,
                                public juce::DragAndDropContainer,
                                private juce::TextEditor::Listener,
                                private juce::KeyListener {
public:
    using OpenCallback = std::function<bool(const juce::File&)>;

    PresetBrowserPage(
            std::vector<juce::File> directories,
            OpenCallback openCallback,
            std::function<void()> browseCallback,
            std::function<void()> closeCallback,
            std::function<void()> playbackToggleCallback,
            std::function<void(const juce::File&, const juce::StringArray&)>
                    tagsChangedCallback,
            LibraryFavorites* favorites = nullptr,
            juce::PropertySet* settings = nullptr);
    ~PresetBrowserPage() override;

    std::function<void(const std::vector<PresetPackChange>&)> onPackChanges;
    std::function<void()> onSaveCurrent;
    std::function<void(const juce::File&, const juce::String&)> onTitleChanged;
    void showCloseButton();
    void dismiss() { onClose(); }
    void showSamples(ReferenceAssetBrowser& browser, bool initial);
    std::function<void()> onPattern;

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    bool keyPressed(const juce::KeyPress& key, juce::Component*) override;
    void textEditorTextChanged(juce::TextEditor&) override;
    void textEditorReturnKeyPressed(juce::TextEditor&) override;
    void receiveResults(
            const std::vector<PresetLibraryRecord>& records,
            const std::vector<int>& visibleIndices);
    void configurePacks();
    void selectSamples(bool enabled);
    void finishPackEdit(const juce::Result& result);
    void packSaved(const PresetPacks::Edit& edit);
    void resizeGrid();
    void updateSelection();
    void openSelected();
    void showActions();
    void renameSelected();
    void trashSelected();
    void toggleSelectedTag(const juce::String& tag);
    void applyFilters();
    void toggleFavorite(const juce::File& file);

    OpenCallback onOpen;
    std::function<void()> onBrowse;
    std::function<void()> onClose;
    std::function<void()> onTogglePlayback;
    std::function<void(const juce::File&, const juce::StringArray&)> onTagsChanged;
    LibraryFavorites* favorites {};
    PresetBrowserLookAndFeel browserLookAndFeel;
    PresetThumbnailCache thumbnails;
    juce::TextButton presetsTab { "Presets" };
    juce::TextButton samplesTab { "Samples" };
    juce::Component::SafePointer<ReferenceAssetBrowser> samples;
    LibrarySearchField search { "Search presets, authors, packs, or tags" };
    juce::TextButton favoritesOnly { "Favorites" };
    juce::Viewport filterViewport;
    PresetBrowserSidebar sidebar;
    juce::Viewport viewport;
    PresetCardGrid grid;
    juce::TooltipWindow tooltips { this };
    juce::Label status;
    juce::TextButton actions { "Actions" };
    juce::TextButton close { "Close" };
    juce::TextButton browse { "Open file..." };
    std::unique_ptr<PresetLibraryIndex> index;
    std::vector<PresetLibraryRecord> library;
    std::vector<int> searchResults;
    PresetPacks packs;
    PresetPackMenu packMenu;
    juce::TextButton undoPack { "Undo" };
};

}
