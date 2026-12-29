#include "UI/PresetBrowserPage.h"

#include "UI/PresetMetadataEditor.h"
#include "UI/CanvasChromePalette.h"

namespace CycleV2 {

using namespace juce;

PresetBrowserPage::PresetBrowserPage(
        std::vector<File> directories,
        OpenCallback openCallback,
        std::function<void()> browseCallback,
        std::function<void()> closeCallback,
        std::function<void()> playbackToggleCallback,
        std::function<void(const File&, const StringArray&)> tagsChangedCallback,
        LibraryFavorites* favoriteStore) :
        onOpen   (std::move(openCallback))
    ,   onBrowse (std::move(browseCallback))
    ,   onClose  (std::move(closeCallback))
    ,   onTogglePlayback (std::move(playbackToggleCallback))
    ,   onTagsChanged (std::move(tagsChangedCallback))
    ,   favorites (favoriteStore)
    ,   grid     (thumbnails, favorites)
    ,   detail   (thumbnails) {
    setLookAndFeel(&browserLookAndFeel);
    setComponentID("presetBrowser");
    setWantsKeyboardFocus(true);

    title.setText("PRESET LIBRARY", dontSendNotification);
    title.setFont(FontOptions(19.f).withStyle("Bold"));
    title.setColour(Label::textColourId, CanvasChromePalette::text);
    addAndMakeVisible(title);
    subtitle.setText("Cycle 2", dontSendNotification);
    subtitle.setFont(FontOptions(11.f));
    subtitle.setColour(Label::textColourId, CanvasChromePalette::mutedText);
    addAndMakeVisible(subtitle);

    search.setComponentID("presetBrowser.search");
    search.setPlaybackToggleCallback([this] {
        if (onTogglePlayback) {
            onTogglePlayback();
        }
    });
    search.addListener(this);
    search.addKeyListener(this);
    addAndMakeVisible(search);
    favoritesOnly.setComponentID("presetBrowser.favoritesOnly");
    favoritesOnly.setClickingTogglesState(true);
    favoritesOnly.setTooltip("Show only favorite presets");
    favoritesOnly.onClick = [this] { applyFavoritesFilter(); };
    addChildComponent(favoritesOnly);
    favoritesOnly.setVisible(favorites != nullptr);

    sidebar.setComponentID("presetBrowser.sidebar");
    addAndMakeVisible(sidebar);
    grid.setComponentID("presetBrowser.grid");
    grid.setCallbacks(
            [this] { updateSelection(); },
            [this] { openSelected(); });
    grid.setFavoriteCallback([this](const File& file) { toggleFavorite(file); });
    viewport.setComponentID("presetBrowser.viewport");
    viewport.setViewedComponent(&grid, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setColour(ScrollBar::thumbColourId,
            CanvasChromePalette::strongBorder.withAlpha(0.65f));
    addAndMakeVisible(viewport);
    detail.setComponentID("presetBrowser.detail");
    addAndMakeVisible(detail);

    status.setComponentID("presetBrowser.status");
    status.setText("INDEXING PRESETS...", dontSendNotification);
    status.setFont(FontOptions(10.f).withStyle("Bold"));
    status.setColour(Label::textColourId, CanvasChromePalette::mutedText);
    addAndMakeVisible(status);
    saveCurrent.setComponentID("presetBrowser.saveCurrent");
    saveCurrent.setTooltip("Save the current workspace as a preset");
    saveCurrent.onClick = [this] {
        if (onSaveCurrent) {
            onSaveCurrent();
        }
    };
    addAndMakeVisible(saveCurrent);
    renamePreset.setComponentID("presetBrowser.rename");
    renamePreset.setEnabled(false);
    renamePreset.onClick = [this] { renameSelected(); };
    addAndMakeVisible(renamePreset);
    trash.setComponentID("presetBrowser.trash");
    trash.setEnabled(false);
    trash.onClick = [this] { trashSelected(); };
    addAndMakeVisible(trash);
    browse.setComponentID("presetBrowser.browse");
    browse.onClick = [this] { onBrowse(); };
    addAndMakeVisible(browse);
    open.setComponentID("presetBrowser.open");
    open.setEnabled(false);
    open.onClick = [this] { openSelected(); };
    addAndMakeVisible(open);
    editTags.setComponentID("presetBrowser.editTags");
    editTags.setEnabled(false);
    editTags.onClick = [this] { editSelectedTags(); };
    addAndMakeVisible(editTags);
    close.setComponentID("presetBrowser.close");
    close.onClick = [this] { onClose(); };
    addAndMakeVisible(close);

    auto styleSecondaryButton = [](TextButton& button) {
        button.setColour(TextButton::buttonColourId,
                CanvasChromePalette::restingControlSurface);
        button.setColour(TextButton::buttonOnColourId,
                CanvasChromePalette::strongBorder.withAlpha(0.72f));
        button.setColour(TextButton::textColourOffId,
                CanvasChromePalette::text.withAlpha(0.92f));
    };
    styleSecondaryButton(saveCurrent);
    styleSecondaryButton(renamePreset);
    styleSecondaryButton(trash);
    styleSecondaryButton(browse);
    styleSecondaryButton(close);
    styleSecondaryButton(editTags);
    styleSecondaryButton(favoritesOnly);
    favoritesOnly.setColour(TextButton::buttonOnColourId,
            CanvasChromePalette::navigationAccent.withAlpha(0.3f));
    open.setColour(TextButton::buttonColourId,
            CanvasChromePalette::navigationAccent);
    open.setColour(TextButton::buttonOnColourId,
            CanvasChromePalette::navigationAccent.brighter(0.16f));
    open.setColour(TextButton::textColourOffId,
            CanvasChromePalette::canvasBackground);
    open.setColour(TextButton::textColourOnId,
            CanvasChromePalette::canvasBackground);

    thumbnails.setReadyCallback([safeThis = SafePointer<PresetBrowserPage>(this)] {
        if (safeThis != nullptr) {
            safeThis->grid.repaint();
            safeThis->detail.repaint();
        }
    });

    index = std::make_unique<PresetLibraryIndex>(
            std::move(directories),
            [safeThis = SafePointer<PresetBrowserPage>(this)](
                    const auto& records, const auto& visibleIndices) {
                if (safeThis != nullptr) {
                    safeThis->receiveResults(records, visibleIndices);
                }
            });
    index->start();
}

PresetBrowserPage::~PresetBrowserPage() {
    thumbnails.setReadyCallback({});
    setLookAndFeel(nullptr);
}

void PresetBrowserPage::setCurrentPresetName(const String& name) {
    if (name.isNotEmpty()) {
        title.setText(name, dontSendNotification);
        title.setTooltip(name);
        subtitle.setText("PRESET LIBRARY", dontSendNotification);
    }
}

void PresetBrowserPage::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::canvasBackground);
    graphics.setColour(CanvasChromePalette::surface);
    graphics.fillRect(getLocalBounds().removeFromTop(74));
    graphics.setColour(CanvasChromePalette::border.withAlpha(0.75f));
    graphics.drawHorizontalLine(73, 0.f, (float) getWidth());
    graphics.drawHorizontalLine(getHeight() - 53, 0.f, (float) getWidth());
}

void PresetBrowserPage::resized() {
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop(74).reduced(20, 14);
    auto titleArea = header.removeFromLeft(220);
    title.setBounds(titleArea.removeFromTop(25));
    subtitle.setBounds(titleArea);
    if (favorites != nullptr) {
        favoritesOnly.setBounds(header.removeFromRight(110).withHeight(36));
    }
    search.setBounds(header.withSizeKeepingCentre(jmin(620, header.getWidth()), 36));

    auto footer = bounds.removeFromBottom(54).reduced(18, 9);
    close.setBounds(footer.removeFromRight(86));
    footer.removeFromRight(9);
    browse.setBounds(footer.removeFromRight(120));
    footer.removeFromRight(9);
    saveCurrent.setBounds(footer.removeFromRight(96));
    renamePreset.setBounds(footer.removeFromLeft(86));
    footer.removeFromLeft(9);
    trash.setBounds(footer.removeFromLeft(118));
    status.setBounds(footer.reduced(8, 0));

    // Keep two columns of cards at the plugin minimum width.
    sidebar.setBounds(bounds.removeFromLeft(bounds.getWidth() < 940 ? 144 : 174));
    const auto detailBounds = bounds.removeFromRight(258);
    detail.setBounds(detailBounds);
    auto detailActions = detailBounds.reduced(20).removeFromBottom(40);
    editTags.setBounds(detailActions.removeFromLeft(100));
    detailActions.removeFromLeft(8);
    open.setBounds(detailActions);
    viewport.setBounds(bounds);
    const int gridWidth = jmax(244, viewport.getMaximumVisibleWidth());
    grid.setSize(gridWidth, grid.contentHeightForWidth(gridWidth));
}

void PresetBrowserPage::visibilityChanged() {
    if (!isVisible()) {
        return;
    }
    Timer::callAfterDelay(0, [safeSearch = SafePointer<TextEditor>(&search)] {
        if (safeSearch != nullptr && safeSearch->isShowing()) {
            safeSearch->grabKeyboardFocus();
        }
    });
}

bool PresetBrowserPage::keyPressed(const KeyPress& key) {
    return keyPressed(key, this);
}

bool PresetBrowserPage::keyPressed(const KeyPress& key, Component* source) {
    if (source == &search && search.handlePlaybackSpace(key)) {
        return true;
    }
    if (key.getKeyCode() == KeyPress::spaceKey
            && !key.getModifiers().isCommandDown()
            && !key.getModifiers().isCtrlDown()
            && !key.getModifiers().isAltDown()
            && onTogglePlayback) {
        if (source == &search || search.hasKeyboardFocus(true)) {
            return false;
        }
        onTogglePlayback();
        return true;
    }
    if (key == KeyPress::escapeKey) {
        onClose();
        return true;
    }
    if (key == KeyPress::returnKey) {
        openSelected();
        return true;
    }
    if (key == KeyPress::leftKey) {
        grid.moveSelection(-1, 0);
        return true;
    }
    if (key == KeyPress::rightKey) {
        grid.moveSelection(1, 0);
        return true;
    }
    if (key == KeyPress::upKey) {
        grid.moveSelection(0, -1);
        return true;
    }
    if (key == KeyPress::downKey) {
        grid.moveSelection(0, 1);
        return true;
    }
    return false;
}

void PresetBrowserPage::textEditorTextChanged(TextEditor&) {
    status.setText("FILTERING...", dontSendNotification);
    index->setQuery(search.getText());
}

void PresetBrowserPage::textEditorReturnKeyPressed(TextEditor&) {
    openSelected();
}

void PresetBrowserPage::receiveResults(
        const std::vector<PresetLibraryRecord>& records,
        const std::vector<int>& visibleIndices) {
    library = records;
    searchResults = visibleIndices;
    sidebar.setRecords(library);
    applyFavoritesFilter();
}

void PresetBrowserPage::applyFavoritesFilter() {
    std::vector<int> visible;
    visible.reserve(searchResults.size());
    for (const int indexToCheck : searchResults) {
        if (!favoritesOnly.getToggleState()
                || (favorites != nullptr && favorites->isPresetFavorite(
                        library[(size_t) indexToCheck].file))) {
            visible.push_back(indexToCheck);
        }
    }
    grid.setResults(library, visible);
    const int width = jmax(244, viewport.getMaximumVisibleWidth());
    grid.setSize(width, grid.contentHeightForWidth(width));
    status.setText(String(visible.size()) + " OF " + String(library.size()) + " PRESETS",
            dontSendNotification);
    status.setColour(Label::textColourId, CanvasChromePalette::mutedText);
    if (!library.empty() && !library.front().metadataReady) {
        status.setText(String(library.size()) + " PRESETS  ·  LOADING DETAILS",
                dontSendNotification);
    }
    updateSelection();
}

void PresetBrowserPage::toggleFavorite(const File& file) {
    if (favorites == nullptr) {
        return;
    }
    favorites->togglePreset(file);
    applyFavoritesFilter();
}

void PresetBrowserPage::updateSelection() {
    const auto* record = grid.selectedRecord();
    detail.setRecord(record);
    open.setEnabled(record != nullptr);
    trash.setEnabled(record != nullptr);
    renamePreset.setEnabled(record != nullptr && record->metadataReady);
    editTags.setEnabled(record != nullptr && record->metadataReady);
}

void PresetBrowserPage::openSelected() {
    const auto* record = grid.selectedRecord();
    if (record == nullptr) {
        return;
    }
    if (onOpen(record->file)) {
        onClose();
        return;
    }
    status.setColour(Label::textColourId, CanvasChromePalette::destructive);
    status.setText("COULD NOT LOAD " + record->file.getFileNameWithoutExtension().toUpperCase(),
            dontSendNotification);
}

void PresetBrowserPage::renameSelected() {
    const auto* record = grid.selectedRecord();
    if (record == nullptr || !record->metadataReady) {
        return;
    }
    const auto file = record->file;
    PresetMetadataEditor::rename(*this, file, record->name,
            [safe = SafePointer<PresetBrowserPage>(this), file](const String& name) {
                if (safe == nullptr) {
                    return;
                }
                safe->index->refreshRecord(file);
                if (safe->onTitleChanged) {
                    safe->onTitleChanged(file, name);
                }
            });
}

void PresetBrowserPage::trashSelected() {
    const auto* record = grid.selectedRecord();
    if (record == nullptr) {
        return;
    }
    AlertWindow::showOkCancelBox(MessageBoxIconType::WarningIcon,
            "Move preset to Trash?",
            "\"" + record->name + "\" will be removed from the preset library.",
            "Move to Trash", "Cancel", getTopLevelComponent(),
            ModalCallbackFunction::create(
                    [safe = SafePointer<PresetBrowserPage>(this), file = record->file](int result) {
                        if (safe == nullptr || result == 0) {
                            return;
                        }
                        if (file.moveToTrash()) {
                            safe->index->start();
                            return;
                        }
                        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,
                                "Preset not deleted", "The selected preset could not be moved to Trash.");
                    }));
}

void PresetBrowserPage::editSelectedTags() {
    const auto* record = grid.selectedRecord();
    if (record == nullptr) {
        return;
    }
    const auto file = record->file;
    PresetMetadataEditor::editTags(*this, file, record->presentation.tags,
            [safeThis = SafePointer<PresetBrowserPage>(this), file](
                    const StringArray& tags) {
                if (safeThis == nullptr) {
                    return;
                }
                safeThis->index->refreshRecord(file);
                if (safeThis->onTagsChanged) {
                    safeThis->onTagsChanged(file, tags);
                }
            });
}

}
