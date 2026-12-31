#include "UI/PresetBrowserPage.h"

#include "UI/PresetMetadataEditor.h"
#include "UI/ReferenceAssetBrowser.h"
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
        LibraryFavorites* favoriteStore,
        PropertySet* settings) :
        onOpen   (std::move(openCallback))
    ,   onBrowse (std::move(browseCallback))
    ,   onClose  (std::move(closeCallback))
    ,   onTogglePlayback (std::move(playbackToggleCallback))
    ,   onTagsChanged (std::move(tagsChangedCallback))
    ,   favorites (favoriteStore)
    ,   grid     (thumbnails, favorites)
    ,   packs    (library, settings)
    ,   packMenu (packs) {
    setLookAndFeel(&browserLookAndFeel);
    setComponentID("presetBrowser");
    setWantsKeyboardFocus(true);

    presetsTab.setComponentID("presetBrowser.presets");
    samplesTab.setComponentID("presetBrowser.samples");
    for (auto* tab : { &presetsTab, &samplesTab }) {
        tab->setColour(TextButton::buttonColourId, CanvasChromePalette::surface);
        tab->setColour(TextButton::buttonOnColourId, CanvasChromePalette::strongBorder);
        tab->setColour(TextButton::textColourOffId, CanvasChromePalette::mutedText);
        tab->setColour(TextButton::textColourOnId, CanvasChromePalette::text);
        addAndMakeVisible(tab);
    }
    presetsTab.onClick = [this] { selectSamples(false); };
    samplesTab.onClick = [this] { selectSamples(true); };
    presetsTab.setToggleState(true, dontSendNotification);
    samplesTab.setEnabled(false);
    search.setColour(TextEditor::backgroundColourId, CanvasChromePalette::raisedSurface);
    search.setColour(TextEditor::outlineColourId, CanvasChromePalette::strongBorder);
    search.setColour(TextEditor::focusedOutlineColourId, CanvasChromePalette::focus);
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
    favoritesOnly.onClick = [this] { applyFilters(); };
    addChildComponent(favoritesOnly);
    favoritesOnly.setVisible(favorites != nullptr);

    sidebar.setComponentID("presetBrowser.sidebar");
    sidebar.onFilter = [this] { applyFilters(); };
    sidebar.onEdit = [this](const String& tag) { toggleSelectedTag(tag); };
    filterViewport.setComponentID("presetBrowser.filters");
    filterViewport.setViewedComponent(&sidebar, false);
    filterViewport.setScrollBarsShown(true, false);
    filterViewport.setScrollBarThickness(8);
    addAndMakeVisible(filterViewport);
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

    status.setComponentID("presetBrowser.status");
    status.setText("INDEXING PRESETS...", dontSendNotification);
    status.setJustificationType(Justification::centredRight);
    status.setFont(FontOptions(11.f).withStyle("Bold"));
    status.setColour(Label::textColourId, CanvasChromePalette::mutedText);
    addAndMakeVisible(status);
    browse.setComponentID("presetBrowser.browse");
    browse.onClick = [this] { onBrowse(); };
    actions.setComponentID("presetBrowser.actions");
    actions.setTooltip("Save the workspace, rename a preset or move it to Trash");
    actions.onClick = [this] { showActions(); };
    for (auto* button : { &browse, &actions, &close }) {
        button->getProperties().set("quietAction", true);
        button->setColour(TextButton::buttonColourId, CanvasChromePalette::raisedSurface);
        button->setColour(TextButton::buttonOnColourId, CanvasChromePalette::border);
        button->setColour(TextButton::textColourOffId, CanvasChromePalette::text);
    }
    addAndMakeVisible(browse);
    addAndMakeVisible(actions);
    favoritesOnly.setColour(TextButton::buttonColourId, CanvasChromePalette::raisedSurface);
    favoritesOnly.setColour(TextButton::textColourOffId, CanvasChromePalette::text);
    favoritesOnly.setColour(TextButton::textColourOnId, CanvasChromePalette::focus);
    favoritesOnly.setColour(TextButton::buttonOnColourId,
            CanvasChromePalette::focus.withAlpha(0.24f));

    configurePacks();
    thumbnails.setReadyCallback([safeThis = SafePointer<PresetBrowserPage>(this)] {
        if (safeThis != nullptr) {
            safeThis->grid.repaint();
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
    if (samples != nullptr && samples->getParentComponent() == this) {
        samples->header().searchField().setPlaybackToggleCallback({});
        removeChildComponent(&samples->header());
        samples->setVisible(false);
        removeChildComponent(samples);
    }
    thumbnails.setReadyCallback({});
    setLookAndFeel(nullptr);
}

void PresetBrowserPage::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::canvasBackground);
    graphics.setColour(CanvasChromePalette::surface);
    graphics.fillRect(getLocalBounds().removeFromTop(56));
    graphics.setColour(CanvasChromePalette::insetBackground);
    graphics.fillRect(filterViewport.getBounds().withTop(56));
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(55, 0.f, (float) getWidth());
    graphics.drawVerticalLine(filterViewport.getRight(), 56.f, (float) getHeight());
}

void PresetBrowserPage::showSamples(ReferenceAssetBrowser& browser, bool initial) {
    samples = &browser;
    addChildComponent(browser);
    addChildComponent(browser.header());
    browser.header().searchField().setPlaybackToggleCallback(onTogglePlayback);
    samplesTab.setEnabled(true);
    selectSamples(initial);
}

void PresetBrowserPage::selectSamples(bool enabled) {
    if (packs.busy() || packMenu.isVisible()) {
        return;
    }
    samplesTab.setToggleState(enabled, dontSendNotification);
    presetsTab.setToggleState(!enabled, dontSendNotification);
    for (Component* control : std::initializer_list<Component*> {
            &viewport, &filterViewport, &search, &status, &actions, &browse }) {
        control->setVisible(!enabled);
    }
    favoritesOnly.setVisible(!enabled && favorites != nullptr);
    undoPack.setVisible(!enabled && packs.canUndo());
    resized();
    if (samples != nullptr) {
        samples->setVisible(enabled);
        samples->header().setVisible(enabled);
    }
    if (isShowing() && !enabled) {
        search.grabKeyboardFocus();
    }
    repaint();
}

void PresetBrowserPage::resized() {
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop(56).reduced(14, 10);
    presetsTab.setBounds(header.removeFromLeft(82));
    samplesTab.setBounds(header.removeFromLeft(86));
    header.removeFromLeft(12);
    if (samples != nullptr) {
        samples->setBounds(bounds);
    }
    if (close.isVisible() && close.getParentComponent() == this) {
        close.setBounds(header.removeFromRight(60));
    }
    if (samples != nullptr) {
        samples->header().setBounds(header);
    }
    actions.setBounds(header.removeFromRight(72));
    browse.setBounds(header.removeFromRight(84));
    undoPack.setBounds(header.removeFromRight(undoPack.isVisible() ? 60 : 0).reduced(2, 3));
    status.setBounds(header.removeFromRight(getWidth() < 850 ? 0 : 152).reduced(6, 0));
    packMenu.setBounds(getLocalBounds());
    search.setBounds(header);

    auto filters = bounds.removeFromLeft(194);
    if (favorites != nullptr) {
        favoritesOnly.setBounds(filters.removeFromTop(46).reduced(12, 8));
    }
    filterViewport.setBounds(filters);
    sidebar.setSize(filters.getWidth() - filterViewport.getScrollBarThickness(), sidebar.getHeight());
    viewport.setBounds(bounds);
    resizeGrid();
}

void PresetBrowserPage::resizeGrid() {
    const int gridWidth = jmax(244, viewport.getWidth() - viewport.getScrollBarThickness());
    grid.setSize(gridWidth, jmax(viewport.getHeight(), grid.contentHeightForWidth(gridWidth)));
}

void PresetBrowserPage::configurePacks() {
    addChildComponent(packMenu);
    undoPack.setComponentID("presetBrowser.undoPack");
    undoPack.setColour(TextButton::buttonColourId, CanvasChromePalette::raisedSurface);
    undoPack.setColour(TextButton::buttonOnColourId, CanvasChromePalette::border);
    undoPack.setColour(TextButton::textColourOffId, CanvasChromePalette::focus);
    undoPack.onClick = [this] { finishPackEdit(packs.undo()); };
    addChildComponent(undoPack);

    grid.onChoosePack = [this](Rectangle<int> target) {
        if (const auto* record = grid.selectedRecord()) {
            packMenu.choose(*record, getLocalArea(&grid, target));
        }
    };
    sidebar.onManage = [this](const String& path, Rectangle<int> target) {
        packMenu.manage(path, sidebar.currentPack(), getLocalArea(&sidebar, target));
    };
    sidebar.onDrop = [this](const File& file, const String& path) {
        finishPackEdit(packs.assign(file, path));
    };
    packMenu.onSubmit = [this](const Result& result) { finishPackEdit(result); };
    packs.onSaved = [this](const PresetPacks::Edit& edit) { packSaved(edit); };
    packs.onError = [this](const String& error) { finishPackEdit(Result::fail(error)); };
}

void PresetBrowserPage::finishPackEdit(const Result& result) {
    packMenu.dismiss();
    setEnabled(!packs.busy());
    if (result.failed()) {
        applyFilters();
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,
                "Unable to update packs", result.getErrorMessage(), "OK", this);
    } else if (packs.busy()) {
        status.setText("UPDATING PACKS...", dontSendNotification);
    }
}

void PresetBrowserPage::packSaved(const PresetPacks::Edit& edit) {
    setEnabled(true);
    sidebar.remapPack(edit.from, edit.to);
    if (edit.changes.empty()) {
        sidebar.setRecords(library, packs.paths());
        applyFilters();
    } else {
        index->applyPackChanges(edit.changes);
        if (onPackChanges) {
            onPackChanges(edit.changes);
        }
    }
    undoPack.setVisible(!samplesTab.getToggleState() && packs.canUndo());
    undoPack.setTooltip(edit.message);
    resized();
    status.setText(edit.message, dontSendNotification);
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
    if (packMenu.isVisible()) {
        return packMenu.keyPressed(key);
    }
    if (packs.busy()) {
        return true;
    }
    if (key.getKeyCode() == KeyPress::spaceKey && key.getModifiers().isCommandDown() && onPattern) {
        onPattern();
        return true;
    }
    if (samplesTab.getToggleState()) {
        if (key == KeyPress::spaceKey && onTogglePlayback) {
            onTogglePlayback();
            return true;
        }
        if (key == KeyPress::escapeKey) {
            onClose();
            return true;
        }
        return false;
    }
    if (source != &search && key == KeyPress('z', ModifierKeys::commandModifier, 0) && packs.canUndo()) {
        finishPackEdit(packs.undo());
        return true;
    }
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
    if (key == KeyPress::F2Key) {
        renameSelected();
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
    sidebar.setRecords(library, packs.paths());
    applyFilters();
}

void PresetBrowserPage::applyFilters() {
    std::vector<int> visible;
    visible.reserve(searchResults.size());
    for (const int indexToCheck : searchResults) {
        const auto& record = library[(size_t) indexToCheck];
        if (sidebar.matches(record) && (!favoritesOnly.getToggleState()
                || (favorites != nullptr && favorites->isPresetFavorite(record.file)))) {
            visible.push_back(indexToCheck);
        }
    }
    grid.setResults(library, visible);
    resizeGrid();
    updateSelection();
    status.setText(String(visible.size()) + " OF " + String(library.size()) + " PRESETS",
            dontSendNotification);
    status.setColour(Label::textColourId, CanvasChromePalette::mutedText);
    if (!library.empty() && !library.front().metadataReady) {
        status.setText(String(library.size()) + " PRESETS  -  LOADING DETAILS",
                dontSendNotification);
    }
}

void PresetBrowserPage::toggleFavorite(const File& file) {
    if (favorites == nullptr) {
        return;
    }
    favorites->togglePreset(file);
    if (favoritesOnly.getToggleState()) {
        applyFilters();
    } else {
        grid.repaint();
    }
}

void PresetBrowserPage::updateSelection() {
    const auto* record = grid.selectedRecord();
    sidebar.setSelection(record);
    if (record == nullptr) {
        return;
    }
    const auto area = viewport.getViewArea();
    const auto selected = grid.selectedBounds();
    if (selected.getY() < area.getY()) {
        viewport.setViewPosition(0, selected.getY());
    } else if (selected.getBottom() > area.getBottom()) {
        viewport.setViewPosition(0, selected.getBottom() - area.getHeight());
    }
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

void PresetBrowserPage::showCloseButton() {
    close.setComponentID("presetBrowser.close");
    close.onClick = [this] { onClose(); };
    addAndMakeVisible(close);
    resized();
}

void PresetBrowserPage::showActions() {
    enum { SaveAs = 1, Rename, Trash };
    const auto* selected = grid.selectedRecord();
    PopupMenu menu;
    menu.addItem(SaveAs, "Save workspace as preset...", (bool) onSaveCurrent);
    menu.addSeparator();
    menu.addItem(Rename, "Rename preset...", selected != nullptr && selected->metadataReady);
    menu.addItem(Trash, "Move preset to Trash...", selected != nullptr);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&actions),
            [safe = SafePointer<PresetBrowserPage>(this)](int choice) {
                if (safe == nullptr) {
                    return;
                }
                if (choice == SaveAs && safe->onSaveCurrent) {
                    safe->onSaveCurrent();
                } else if (choice == Rename) {
                    safe->renameSelected();
                } else if (choice == Trash) {
                    safe->trashSelected();
                }
            });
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

void PresetBrowserPage::toggleSelectedTag(const String& tag) {
    const auto* record = grid.selectedRecord();
    if (record == nullptr || !record->metadataReady) {
        return;
    }
    PresetMetadataEditor::toggleTag(*index, record->file, record->presentation.tags, tag, onTagsChanged);
}

}
