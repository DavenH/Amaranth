#include <algorithm>

#include <App/Doc/Document.h>
#include <App/Doc/PresetCatalog.h>
#include <App/AppConstants.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/PluginProcessor.h>
#include <UI/MiscGraphics.h>
#include <UI/Widgets/CalloutUtils.h>
#include <Util/Arithmetic.h>
#include <Util/MicroTimer.h>
#include <UI/Widgets/SearchField.h>

#include "PresetPage.h"

#include "../CycleDefs.h"
#include "../Widgets/RatingSlider.h"
#include "../Panels/GeneralControls.h"
#include "../Panels/Console.h"
#include "../Panels/MainPanel.h"
#include "../Presentation/PresetBrowserJucePainter.h"
#include "../../App/Dialogs.h"
#include "../../App/Directories.h"
#include "../../App/FileManager.h"
#include "../../Util/CycleEnums.h"


PresetPage::PresetPage(SingletonRepo* repo) : 
        ComponentMovementWatcher(this)
    ,	SingletonAccessor(repo, "PresetPage")

    ,	wave				(0, 5, this, repo, "Show samples")
    ,	verts				(2, 5, this, repo, "Show presets")
    ,	netIcon				(7, 8, this, repo, "Show community presets you don't have")
    ,	prevIcon			(2, 8, this, repo, "Previous Preset")
    ,	nextIcon			(3, 8, this, repo, "Next Preset")

    ,	tagsField			({}, {})

    ,	uploadThread		(repo)
    ,	downloadDeetsThread	(repo)
    ,	downloadPresetThread(repo)

    ,	pendingPresetIndex	(-1)
    ,	spinAnimating		(false)
    ,	pendingSettings		(false)
    ,	spinAngle			(0.f)
    ,	wavLabel			({}, "Dir: ")
    ,	subfolderLabel		({}, "Subfolder: ")
{
}

void PresetPage::init() {
    tableListBox = std::make_unique<TableListBox>("Presets", this);

    setListBox(tableListBox.get());
    tableListBox->setRowHeight(PresetBrowserPresentation::rowHeight);
    tableListBox->setHeaderHeight(PresetBrowserPresentation::headerHeight);

    auto& mg = getObj(MiscGraphics);
    progressImage = mg.getIcon(8, 6);

    TableHeaderComponent& header = tableListBox->getHeader();

    for (const auto& column : PresetBrowserPresentation::columns()) {
        int flags = column.resizableAndSortable ? TableHeaderComponent::defaultFlags
                                                : TableHeaderComponent::notResizableOrSortable;
        if (!column.visible) {
            flags &= ~TableHeaderComponent::visible;
        }
        header.addColumn(column.title, column.id, column.width, column.minimumWidth, column.maximumWidth, flags);
    }

    header.setStretchToFitActive(true);

    search = std::make_unique<SearchField<DocumentDetails>>(this, repo, String());
    addAndMakeVisible(tableListBox.get());
    addAndMakeVisible(search.get());
    addAndMakeVisible(&tagsField);
    addChildComponent(&wavControls);

    folderImage = PNGImageFormat::loadFrom(Images::folder_png, Images::folder_pngSize);
    wavFolderButton = std::make_unique<IconButton>(folderImage, repo);
    upButton.reset(getLookAndFeel().createFileBrowserGoUpButton());

    dismissImage = Image(Image::ARGB, 24, 24, true);
    Graphics g(dismissImage);

    g.setOpacity(0.5f);
    g.drawImageTransformed(getObj(MiscGraphics).getIcon(0, 6),
                           AffineTransform::rotation(MathConstants<float>::pi / 4).translated(12, -6));

    wavControls.addAndMakeVisible(wavFolderButton.get());
    wavControls.addAndMakeVisible(upButton.get());
    wavControls.addAndMakeVisible(&subfolderBox);
    wavControls.addAndMakeVisible(&wavDirectory);
    wavControls.addAndMakeVisible(&wavLabel);
    wavControls.addAndMakeVisible(&subfolderLabel);

    upButton->addListener(this);
    wavFolderButton->addListener(this);
    subfolderBox.addListener(this);
    wavDirectory.setEditable(true, false, false);
    wavDirectory.addListener(this);
    wavDirectory.setColour(Label::outlineColourId, Colour::greyLevel(0.14));

    Label* labels[] = { &tagsField, /* &commentLabel */ };
    for(auto & label : labels) {
        label->setColour(Label::textColourId, Colour::greyLevel(0.65f));
        label->setJustificationType(Justification::centredRight);
        label->setColour(Label::backgroundColourId, Colour::greyLevel(0.1f));
        label->setEditable(true, false, true);
        label->addListener(this);
    }

    Component* selectTemp[] = { &wave, &verts, &netIcon };

    CalloutUtils::addRetractableCallout(selectCO, selectPO, repo, 0, 5, selectTemp,
                                        numElementsInArray(selectTemp), this, true);

    Component* navTemp[] = { &prevIcon, &nextIcon };

    CalloutUtils::addRetractableCallout(navCO, navPO, repo, 0, 5, navTemp,
                                        numElementsInArray(navTemp), this, true);

    verts.setHighlit(true);

    presetDirUpdated();
    readPresetSettings();
}

void PresetPage::addToRevisionMap(const Array<DocumentDetails, CriticalSection>& array) {
    for(auto& details : array) {
        int code = details.getKey().hashCode();
        dldedRevisionMap.set(code, details.getRevision());
    }
}

void PresetPage::addToRevisionMap(const DocumentDetails& deets) {
    int code = deets.getKey().hashCode();
    dldedRevisionMap.set(code, deets.getRevision());

    tableListBox->updateContent();
}

/*
 * Populate downloaded deets array to avoid showing
 */
void PresetPage::presetDirUpdated() {
    localDetails.clear();

    for (auto& dir : getObj(Directories).getPresetSearchDirs()) {
        addFilesToArray(localDetails, dir, getStrConstant(DocumentExt));
    }

    addToRevisionMap(localDetails);
}

PresetPage::~PresetPage() {
    killThreads();

    deleteAndZero(selectPO);
    deleteAndZero(selectCO);

    deleteAndZero(navPO);
    deleteAndZero(navCO);
}

void PresetPage::refresh() {
    allItems.clear();

    if (verts.isHighlit()) {
        for (auto& dir : getObj(Directories).getPresetSearchDirs()) {
            addFilesToDefaultArray(dir, getStrConstant(DocumentExt));
        }
    }

    if (wave.isHighlit()) {
        String exts[] = { "wav", "ogg", "aif", "mp3", "aiff", "flac" };

        for (const auto& ext : exts) {
            addFilesToDefaultArray(wavDirectory.getText(false), ext);
        }
    }

    if (netIcon.isHighlit()) {
        resetList();
        addItems(remoteDetails);
    }

    search->refresh();
}

void PresetPage::addFilesToDefaultArray(const String& path, const String& pattern) {
    addFilesToArray(allItems, path, pattern);
}

void PresetPage::addFilesToArray(Array<DocumentDetails, CriticalSection>& list,
                                const String& path, const String& extension) {
    if (path.isEmpty() || extension.isEmpty()) {
        return;
    }

    File dir(path);

    if (!dir.exists() || !dir.isDirectory()) {
        return;
    }

    if (extension == getStrConstant(DocumentExt)) {
        auto scan = PresetCatalog::scan({ path }, extension, getConstant(DocMagicCode));
        PresetCatalogPreferences preferences;
        preferences.dismissed = dismissedSet;

        HashMap<int, float>::Iterator rating(ratingsMap);

        while (rating.next()) {
            preferences.ratings.emplace(rating.getKey(), rating.getValue());
        }

        for (auto& details : scan.rows) {
            if (preferences.apply(details)) {
                list.add(details);
            }
        }
    } else {
        const bool isWave = String("wav.flac.mp3.aiff.ogg").containsIgnoreCase(extension);
        Array<File> allResults;
        dir.findChildFiles(allResults, File::findFiles, false, "*." + extension, File::FollowSymlinks::no);

        for (const auto& file : allResults) {
            DocumentDetails details;
            details.setName(file.getFileNameWithoutExtension());
            details.setRevision(-1);
            details.setDateMillis(file.getCreationTime().toMilliseconds());
            details.setIsWave(isWave);
            details.setFilename(file.getFullPathName());
            details.setSizeBytes(static_cast<int>(file.getSize()));
            list.add(details);
        }
    }

    resetList();
}

int PresetPage::getNumRows() {
    return getFilteredItems().size();
}

void PresetPage::setWavDirectory(const String& dir) {
    wavDirectory.setText(dir, dontSendNotification);
}

void PresetPage::paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) {
    const auto& details = getFilteredItems().getReference(rowNumber);
    const auto background = PresetBrowserPresentation::rowBackground(rowNumber, height, rowIsSelected, details,
            newlyDownloaded.contains(details.getKey().hashCode()), Time::currentTimeMillis());
    PresetBrowserJucePainter::rowBackground(g, background);
}

void PresetPage::paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) {
    const auto& details = getFilteredItems().getReference(rowNumber);
    PresetBrowserJucePainter::cell(g, PresetBrowserPresentation::cell(details, columnId, width, height));
}

void PresetPage::cellClicked(int rowNumber, int columnId, const MouseEvent& e) {
    selectItem(rowNumber);
    updateTags(rowNumber);
}

void PresetPage::cellDoubleClicked(int rowNumber, int columnId, const MouseEvent& e) {
    if (!PresetCatalog::activatesColumn(columnId)) {
        return;
    }

    if(netIcon.isHighlit()) {
        return;
    }

    loadItem(rowNumber);
    cleanup();
}

void PresetPage::loadItem(int itemIndex, bool ignoreSave) {
    info("loading preset item" << itemIndex << ", ignore save: " << ignoreSave << "\n");

    jassert(isPositiveAndBelow(itemIndex, getNumRows()));

    if(itemIndex >= getNumRows()) {
        return;
    }

    const DocumentDetails& details = getFilteredItems().getReference(itemIndex);

    selectItem(itemIndex);

    loadItem(details);
}

void PresetPage::loadItem(const DocumentDetails& details, bool ignoreSave) {
    const String& filename = details.getFilename();
    const File file(filename);

    if (filename.endsWith(getStrConstant(DocumentExt))) {
        jassert(file.existsAsFile());

        if (ignoreSave || !getObj(EditWatcher).getHaveEdited()) {
            getObj(FileManager).openPreset(file);

            showImportant(details.getName());
            getObj(Console).setKeys(details.getAuthor());

          #if PLUGIN_MODE
            getObj(PluginProcessor).updateHostDisplay();
          #endif
        } else {
            pendingDeetsToLoad = details;
            getObj(Dialogs).promptForSaveApplicably(Dialogs::LoadPresetItem);
        }
    } else if (String(".wav.mp3.ogg.flac.aif.aiff").containsIgnoreCase(file.getFileExtension())) {
        getObj(FileManager).openWave(file, Dialogs::DialogSource);
    }
}

void PresetPage::loadPendingItem() {
    loadItem(pendingDeetsToLoad, true);
}

void PresetPage::resetListAndLoadItem(int itemIndex) {
    clearSearch();
    loadItem(itemIndex);
}

void PresetPage::backgroundClicked(const MouseEvent& e) {
}

void PresetPage::sortOrderChanged(int newSortColumnId, bool isForwards) {
    DocumentDetails::sortColumn = newSortColumnId;

    setSortDirection(isForwards);
    search->refresh();

    updateTags(getSelectedIndex());
    tableListBox->updateContent();
}

int PresetPage::getColumnAutoSizeWidth(int columnId) {
    return PresetBrowserPresentation::autoSizeWidth;
}

void PresetPage::returnKeyPressed(int lastRowSelected) {
    if (getSelectedIndex() >= 0 && getSelectedIndex() < getNumRows()) {
        loadItem(getSelectedIndex());
        cleanup();
    }
}

void PresetPage::paint(Graphics& g) {
    const auto frame = PresetBrowserPresentation::frame(getWidth(), getHeight(), navCO->getExpandedSize(),
                                                       selectCO->getExpandedSize(), wave.isHighlit());
    PresetBrowserJucePainter::frame(g, frame, *getObj(MiscGraphics).getSilkscreen());

    if (spinAnimating) {
        Point<int> r = selectCO->getPosition();
        r.addXY(selectCO->getExpandedSize() + 15, 12);

        AffineTransform transform = AffineTransform::translation(-12, -12).rotated(spinAngle).translated(r.getX(), r.getY());
        g.setColour(Colours::white.withAlpha(0.8f));
        g.drawImageTransformed(progressImage, transform, true);
    }
}

void PresetPage::resized() {
    const auto frame = PresetBrowserPresentation::frame(getWidth(), getHeight(), navCO->getExpandedSize(),
                                                       selectCO->getExpandedSize(), wave.isHighlit());
    navCO->setBounds(frame.navigation);
    selectCO->setBounds(frame.view);
    tagsField.setBounds(frame.tags);
    search->setBounds(frame.search);

    if (wave.isHighlit()) {
        wavControls.setBounds(frame.waveControls);
        wavFolderButton->setBounds(frame.waveFolder);
        upButton->setBounds(frame.waveUp);
        subfolderBox.setBounds(frame.subfolder);
        subfolderLabel.setBounds(frame.subfolderLabel);
        wavLabel.setBounds(frame.directoryLabel);
        wavDirectory.setBounds(frame.directory);
    }

    tableListBox->setBounds(frame.table);
    const int scrollbarWidth = tableListBox->getViewport()->isVerticalScrollBarShown() ? 20 : 0;
    tableListBox->getHeader().resizeAllColumnsToFit(frame.table.getWidth() - scrollbarWidth);
}

bool PresetPage::containsString(DocumentDetails& details, const String& str) {
    return PresetCatalog::containsString(details, str);
}

void PresetPage::updateTags(int index) {
    if(index < 0) {
        return;
    }

    const Array<DocumentDetails, CriticalSection>& filtered = getFilteredItems();

    if (filtered.size() != 0 && index < filtered.size()) {
        const DocumentDetails& details = filtered[index];
        const StringArray& tags = details.getTags();

        tagsField.setText(tags.joinIntoString(", "), dontSendNotification);
    }
}

void PresetPage::doChangeUpdate() {
    repaint();
    selectItem(jmin(getSelectedIndex(), getFilteredItems().size() - 1));
    updateTags(getSelectedIndex());
}

void PresetPage::selectedRowsChanged(int lastRowSelected) {
    updateTags(lastRowSelected);

    selectItem(lastRowSelected);
}

Component* PresetPage::refreshComponentForCell(int rowNumber, int columnId, bool isRowSelected,
                                               Component* existingComponentToUpdate) {
    if (rowNumber >= getFilteredItems().size()) {
        jassertfalse;
        return nullptr;
    }

    const DocumentDetails& details = getFilteredItems().getReference(rowNumber);

    if (details.isWave()) {
        delete existingComponentToUpdate;
        existingComponentToUpdate = nullptr;
    }

    if (existingComponentToUpdate != nullptr) {
        if (columnId == DocumentDetails::Rating) {
            auto* slider = dynamic_cast<RatingSlider*>(existingComponentToUpdate);

            if (slider) {
                int code = details.getKey().hashCode();

                slider->setRating(ratingsMap[code]);
                slider->setRow(rowNumber);
            } else {
                jassertfalse;
            }

            return existingComponentToUpdate;
        }
        if (columnId == DocumentDetails::UploadCol) {
            delete existingComponentToUpdate;

            return createIconButton(details, rowNumber, columnId);
        }

        if (columnId == DocumentDetails::DismissCol) {
            delete existingComponentToUpdate;

            return createIconButton(details, rowNumber, columnId);
        }
    } else {
        bool isPreset = details.getFilename().endsWith(getStrConstant(DocumentExt));

        if (isPreset) {
            int code = details.getKey().hashCode();

            if (columnId == DocumentDetails::Rating) {
                return new RatingSlider(ratingsMap[code], rowNumber, this);
            }

            if (columnId == DocumentDetails::UploadCol) {
                return createIconButton(details, rowNumber, columnId);
            }
            if (columnId == DocumentDetails::DismissCol) {
                return createIconButton(details, rowNumber, columnId);
            }
        }
    }

    return nullptr;
}

IconButton* PresetPage::createIconButton(const DocumentDetails& details, int rowNumber, int column) {
    int code = details.getKey().hashCode();
    bool isDownloaded = downloadedSet.find(code) != downloadedSet.end();

    String alias = getObj(Settings).getProperty("AuthorAlias", {});

    switch (column) {
        case DocumentDetails::UploadCol: {
            String hoverMsg;
            bool isAtLatestRevision = false;

            if (details.getPack().equalsIgnoreCase("Factory") || isDownloaded) {
                return nullptr;
            }

            if (details.isRemote()) {
                if (dldedRevisionMap.contains(code)) {
                    if (dldedRevisionMap[code] < details.getRevision())
                        hoverMsg = "Update " + details.getName() + " to revision " + String(details.getRevision());
                    else {
                        hoverMsg = details.getName() + " already at latest revision";
                        isAtLatestRevision = true;
                    }
                } else {
                    hoverMsg = "Download " + details.getName();
                }
            } else {
                hoverMsg = "Upload " + details.getName();
            }

            int iconY = isAtLatestRevision ? 7 : 8;
            int iconX = isAtLatestRevision ? 5 : details.isRemote() || details.getAuthor().equalsIgnoreCase(alias) ?  1 : 0;
            auto* button = new IconButton(iconX, iconY, this, repo, hoverMsg);

            button->getProperties().set("isAtLatest", isAtLatestRevision);
            button->getProperties().set("rowNumber", rowNumber);
            button->getProperties().set("column", DocumentDetails::UploadCol);

            return button;
        }

        case DocumentDetails::DismissCol: {
            if (!details.isRemote() && !isDownloaded) {
                return nullptr;
            }

            std::unique_ptr<IconButton> button = std::make_unique<IconButton>(dismissImage, repo);
            button->setMessages("Dismiss " + details.getName(), {});
            button->addListener(this);
            button->getProperties().set("rowNumber", rowNumber);
            button->getProperties().set("column", DocumentDetails::DismissCol);

            return button.release();
        }
        default: break;
    }

    return nullptr;
}

void PresetPage::ratingChanged(float rating, int row) {
    Array<DocumentDetails, CriticalSection>& detailsList = getFilteredItemsMutable();
    const String& currentlyLoadedPreset = getObj(FileManager).getCurrentPresetName();

    if (row < detailsList.size()) {
        DocumentDetails& details = detailsList.getReference(row);

        int globalDeetsIndex = allItems.indexOf(details);
        if (globalDeetsIndex == -1) {
            jassertfalse;
            return;
        }

        DocumentDetails& deets = allItems.getReference(globalDeetsIndex);

        int code = deets.getKey().hashCode();
        ratingsMap.set(code, rating);

        pendingSettings = true;

        details.setRating(rating);
        deets.setRating(rating);

        // TODO was commented out, why?
        if (deets.getFilename().equalsIgnoreCase(currentlyLoadedPreset)) {
            getObj(Document).getDetails().setRating(deets.getRating());
            getObj(EditWatcher).setHaveEditedWithoutUndo(true);
        } else {
            int previousRevision = deets.getRevision();
            deets.setRevision(previousRevision - 1);

            // increments revision automatically
            getObj(Document).saveHeaderValidated(deets);
            deets.setRevision(previousRevision);
        }
    }
}

void PresetPage::updateNetItems(const Array<DocumentDetails, CriticalSection>& deets) {
    netIcon.setPendingItems(remoteDetails.size());
    getObj(GeneralControls).setNumCommunityPresets(remoteDetails.size());
}

void PresetPage::addItems(const Array<DocumentDetails, CriticalSection>& deets) {
    allItems.addArray(deets);

    resetList();

    listBox->selectRow(0, false, true);
}

void PresetPage::addItem(const DocumentDetails& details) {
    allItems.add(details);

    resetList();

    if (!selectItem(getFilteredItems().indexOf(details))) {
        jassertfalse;
        selectItem(0);
    }
}

int PresetPage::getIndexOfSelected() const {
    return getSelectedIndex();
}

String PresetPage::getProgramName(int index) const {
    const Array<DocumentDetails, CriticalSection>& detailsList = getFilteredItems();

    if (isPositiveAndBelow(index, detailsList.size())) {
        return detailsList.getReference(index).getName();
    }

    return {};
}

void PresetPage::labelTextChanged(Label* label) {
    if (label == &tagsField) {
        Array<DocumentDetails, CriticalSection>& detailsList = getFilteredItemsMutable();
        const String& currentlyLoadedPreset = getObj(FileManager).getCurrentPresetName();

        if (!isPositiveAndBelow(getSelectedIndex(), detailsList.size())) {
            return;
        }

        DocumentDetails& details = detailsList.getReference(getSelectedIndex());

        int globalDeetsIndex = allItems.indexOf(details);

        if (globalDeetsIndex == -1) {
            jassertfalse;
            return;
        }

        DocumentDetails& deets = allItems.getReference(globalDeetsIndex);

        String tagsString = label->getText(true);
        tagsString = tagsString.removeCharacters("\t. ?");

        StringArray strings;
        strings.addTokens(tagsString, ",", {});

        deets.setTags(strings); // update the underlying data
        details.setTags(strings); // update the viewed details

        if (deets.getFilename().equalsIgnoreCase(currentlyLoadedPreset)) {
            getObj(Document).getDetails() = deets;
            getObj(EditWatcher).setHaveEditedWithoutUndo(true);
        } else {
            int previousRevision = deets.getRevision();
            deets.setRevision(previousRevision - 1);

            // increments revision automatically
            getObj(Document).saveHeaderValidated(deets);
            deets.setRevision(previousRevision);
        }
    } else if (label == &wavDirectory) {
        subfolders.clear();

        File dir(label->getText(false));
        dir.findChildFiles(subfolders, File::findDirectories, false);

        subfolderBox.clear(dontSendNotification);

        for (int i = 0; i < subfolders.size(); ++i) {
            subfolderBox.addItem(subfolders[i].getFileName(), i + 1);
        }

        refresh();
    }
}

void PresetPage::updateCurrentPreset(const String& name) {
    const Array<DocumentDetails, CriticalSection>& detailsList = getFilteredItems();

    int i = 0;
    for(auto& details : detailsList) {
        if (!details.isWave() && details.getName().equalsIgnoreCase(name)) {
            selectItem(i);
            listBox->selectRow(getSelectedIndex());
            break;
        }
        ++i;
    }
}

void PresetPage::setUploadResponse(const String& response) {
    showConsoleMsg(response);
}

void PresetPage::stopSpinAnimation() {
    spinAnimating = false;
    stopTimer(SpinAnimId);
    repaint();
}

void PresetPage::startSpinAnimation() {
    spinAnimating = true;
    spinAngle = 0.f;
    startTimer(SpinAnimId, 40);
}

void PresetPage::timerCallback(int id) {
    switch (id) {
        case SpinAnimId: {
            Rectangle<int> r = selectCO->getBounds().translated(50, 0);

            spinAngle += 0.3f;
            repaint(r);

            break;
        }

        case DownloadPresetsId: {
            // downloadDeetsThread.startThread(Thread::Priority::low);
            stopTimer(id);
            break;
        }

        case DelayLoadId: {
            resetListAndLoadItem(pendingPresetIndex);
            stopTimer(id);
            break;
        }

        default:
            jassertfalse;
            break;
    }
}

void PresetPage::killThreads()
{
    if(downloadDeetsThread.isThreadRunning()) {
        downloadDeetsThread.stopThread(10);
    }

    if(uploadThread.isThreadRunning()) {
        uploadThread.stopThread(10);
    }

    if(downloadPresetThread.isThreadRunning()) {
        downloadPresetThread.stopThread(10);
    }
}

String PresetPage::downloadPreset(DocumentDetails& deets)
{
    URL url(getObj(Directories).getHomeUrl() + "/php/downloadPreset.php");
    String serial = getObj(Settings).getProperty("Serial");

    url = url.withParameter("serial", 		serial);
    url = url.withParameter("product_name", String(ProjectInfo::projectName));
    url = url.withParameter("product_code", getStrConstant(ProductCode));
    url = url.withParameter("preset_name", 	deets.getName());
    url = url.withParameter("author", 		deets.getAuthor());
    url = url.withParameter("pack", 		deets.getPack());
    url = url.withParameter("filename", 	deets.getFilename());

    MemoryBlock block;
    bool succeeded = url.readEntireBinaryStream(block, true);

    MemoryInputStream mis(block, false);
    if (!succeeded || mis.readInt() != getConstant(DocMagicCode)) {
        return "Couldn't download preset " + deets.getName();
    }

    String filenameWithoutExt = getObj(Directories).getUserPresetDir() + deets.getName();
    File saveFile(filenameWithoutExt + "." + getStrConstant(DocumentExt));

    int code = deets.getKey().hashCode();
    if (haveKeyAndEqualRevision(code, deets.getRevision())) {
        return "Latest revision already downloaded";
    }

    int redundancyCount = 2;
    while (saveFile.existsAsFile()) {
        saveFile = filenameWithoutExt + "_" + String(redundancyCount) + "." + getStrConstant(DocumentExt);
        ++redundancyCount;
    }

    FileOutputStream fos(saveFile);
    fos.write(block.getData(), block.getSize());

    deets.setFilename(saveFile.getFullPathName());

    newlyDownloaded.add(code);
    downloadedSet.insert(code);
    allItems.add(deets);

    pendingSettings = true;

    {
        MessageManagerLock lock;

//		lastDownloaded = saveFile.getFullPathName();
        addToRevisionMap(deets);
    }

    return "Downloaded " + deets.getName() + " successfully";
}

void PresetPage::triggerLoadItem() {
    if (getSelectedIndex() >= 0) {
        loadItem(getSelectedIndex());
        cleanup();
    }
}

void PresetPage::clearSearch() {
    search->setText({});
    resetList();
}

void PresetPage::updatePresetIndex() {
    DocumentDetails& deets = getObj(Document).getDetails();

    selectItem(getFilteredItems().indexOf(deets));
}

void PresetPage::componentVisibilityChanged() {
    if (getSelectedIndex() >= 0) {
        listBox->scrollToEnsureRowIsOnscreen(getSelectedIndex());
    }
}

bool PresetPage::haveKeyAndEqualRevision(int code, int revision) {
    return dldedRevisionMap.contains(code) ? dldedRevisionMap[code] >= revision : false;
}

bool PresetPage::removeDetailsFrom(Array<DocumentDetails, CriticalSection>& list, int code) {
    bool found = false;
    for (int i = 0; i < list.size(); ++i) {
        DocumentDetails& deets = list.getReference(i);
        int deetsCode = deets.getKey().hashCode();

        if (deetsCode == code) {
            list.remove(i);
            found = true;
            break;
        }
    }

    return found;
}

void PresetPage::triggerButtonClick(ButtonEnum button) {
    switch (button) {
        case PrevButton: buttonClicked(&prevIcon);
            break;
        case NextButton: buttonClicked(&nextIcon);
            break;
    }
}

void PresetPage::buttonClicked(Button* button) {
    if(button == &wave || button == &verts || button == &netIcon) {
        bool didAnything = false;
        didAnything |= wave.setHighlit(button == &wave);
        didAnything |= verts.setHighlit(button == &verts);
        didAnything |= netIcon.setHighlit(button == &netIcon);

        TableHeaderComponent& header = tableListBox->getHeader();

        bool isNowWave  = wave.isHighlit();
        bool isNet		= netIcon.isHighlit();

        header.setColumnVisible(DocumentDetails::Size, 	 	   isNowWave);
        header.setColumnVisible(DocumentDetails::Author, 	 ! isNowWave);
        header.setColumnVisible(DocumentDetails::Pack, 	 	 ! isNowWave);
        header.setColumnVisible(DocumentDetails::Revision, 	 ! isNowWave);
        header.setColumnVisible(DocumentDetails::Rating, 	 ! isNowWave && ! isNet);
        header.setColumnVisible(DocumentDetails::UploadCol,  ! isNowWave);
        header.setColumnVisible(DocumentDetails::Tag, 		 ! isNowWave);
        header.setColumnVisible(DocumentDetails::DismissCol, ! isNowWave);

        if (isNowWave) {
            if (wavDirectory.getText(false).isEmpty())
                wavDirectory.setText(getObj(Directories).getPresetDir(), dontSendNotification);

            wavControls.setVisible(true);

            resized();
        } else {
            wavControls.setVisible(false);
            resized();
        }

        if (didAnything) {
            refresh();
        }
    }

    else if(button == &nextIcon || button == &prevIcon) {
        const int oldIndex = getSelectedIndex();
        const int nextIndex = adjacentItem(button == &nextIcon ? 1 : -1);

        if (nextIndex >= 0 && oldIndex != nextIndex) {
            info("Attempting to load preset index : " << nextIndex << "\n");

            tableListBox->selectRow(nextIndex);
            loadItem(nextIndex);
        }
    } else if (button == upButton.get()) {
        wavDirectory.setText(File(wavDirectory.getText()).getParentDirectory().getFullPathName(),
                             sendNotificationAsync);
    } else if (button == wavFolderButton.get()) {
        getObj(Dialogs).showOpenWaveDialog(nullptr, {}, DialogActions::TrackPitchAction);
    } else {
        int rowNumber = button->getProperties()["rowNumber"];
        bool isLatest = button->getProperties()["isAtLatest"];
        int column 	  = button->getProperties()["column"];

        jassert(isPositiveAndBelow(rowNumber, getNumRows()));
        const DocumentDetails& deets = getFilteredItemsMutable()[rowNumber];

        if (column == DocumentDetails::DismissCol) {
            int code = deets.getKey().hashCode();
            dismissedSet.insert(code);

            if (netIcon.isHighlit()) {
                removeDetailsFrom(remoteDetails, code);
                updateNetItems(remoteDetails);
            }

            refresh();

            pendingSettings = true;
        } else if (column == DocumentDetails::UploadCol) {
            if (deets.isRemote()) {
                String alias = getObj(Settings).getProperty("AuthorAlias", {});

                if (alias.equalsIgnoreCase(deets.getAuthor())) {
                    return;
                }

                if (!isLatest) {
                    downloadPresetThread.setDetails(deets);
                    downloadPresetThread.startThread(Thread::Priority::low);
                } else {
                    showConsoleMsg("Preset already downloaded!");
                }
            } else {
                File uploadFile(deets.getFilename());

                uploadThread.setFile(uploadFile);
                uploadThread.startThread(Thread::Priority::low);
            }
        }
    }
}

String PresetPage::populateRemoteNames() {
    URL url(getObj(Directories).getHomeUrl() + "/php/presetList.php");

    String serial = getObj(Settings).getProperty("Serial");

    url = url.withParameter("serial", 		serial);
    url = url.withParameter("product_name", ProjectInfo::projectName);

    String page = url.readEntireTextStream(true);
    StringArray presetNames;

    presetNames.addLines(page);
    presetNames.removeEmptyStrings(true);

    remoteDetails.clear();

    for(auto& presetName : presetNames) {
        StringArray tokens;
        DocumentDetails deets;

        tokens.addTokens(presetName, ";", {});

        deets.setFilename(	tokens[0]);
        deets.setName(		tokens[1]);
        deets.setPack(		tokens[2]);
        deets.setAuthor(	tokens[3]);
        deets.setRevision(	tokens[4].getIntValue());
        deets.setDateMillis(tokens[5].getLargeIntValue());

        int code = deets.getKey().hashCode();
        if (dldedRevisionMap.contains(code)) {
            //			if(deets.getRevision() <= dldedRevisionMap[code])
            //			{
            continue;
            //			}
        }

        if (dismissedSet.find(code) != dismissedSet.end()) {
            continue;
        }

        String tags = tokens[6];
        StringArray tagsArr;
        tagsArr.addTokens(tags, ",", {});

        deets.setTags(tagsArr);
        deets.setRating(0);
        deets.setProductVersion(tokens[8].getDoubleValue());
        deets.setSizeBytes(tokens[7].getIntValue());
        deets.setIsRemote(true);

        remoteDetails.add(deets);
    }

    {
        MessageManagerLock lock;

        updateNetItems(remoteDetails);
    }

    if (remoteDetails.size() == 0) {
        return "No new presets or revisions";
    }

    return {};
}

void PresetPage::UploadThread::run()
{
    String serial = getObj(Settings).getProperty("Serial");

    URL uploadUrl(getObj(Directories).getHomeUrl() + "/php/uploadPreset.php");

    uploadUrl = uploadUrl.withParameter(	"serial", 		serial);
    uploadUrl = uploadUrl.withParameter(	"product_code", ProjectInfo::projectName);
    uploadUrl = uploadUrl.withFileToUpload(	"presets", 		uploadFile, "application/octet-stream");

    String response = uploadUrl.readEntireTextStream(true);

    if (response.isEmpty())
        response = "Could not connect to server"; {
        MessageManagerLock lock;
        showConsoleMsg(response);
    }
}

void PresetPage::downloadCommunityDocumentDetails() {
    startTimer(DownloadPresetsId, 1000);
}

void PresetPage::DownloadDetailsThread::run() {
    PresetPage* page = &getObj(PresetPage);
    page->startSpinAnimation();

    String response = page->populateRemoteNames(); {
        MessageManagerLock lock;
        showConsoleMsg(response);
        page->stopSpinAnimation();
    }
}

void PresetPage::DownloadPresetThread::run() {
    PresetPage* page = &getObj(PresetPage);
    page->startSpinAnimation();

    String response = page->downloadPreset(deets); {
        MessageManagerLock lock;
        showConsoleMsg(response);

        page->stopSpinAnimation();
        page->triggerAsyncUpdate();
    }
}

void PresetPage::handleAsyncUpdate() {
    DocumentDetails& deets = downloadPresetThread.getDetails();

    loadItem(deets);
}

Array<DocumentDetails, CriticalSection>& PresetPage::getAllItems() {
    return allItems;
}

void PresetPage::grabSearchFocus() {
    search->grabKeyboardFocus();
    search->repaint();
}

bool PresetPage::keyPressed(const KeyPress& key) {
    int code = key.getKeyCode();
    juce_wchar ch = key.getTextCharacter();

    if (ch >= '1' && ch <= '9') {
        int num = ch - '1';
        if (num < getFilteredItems().size()) {
            listBox->selectRow(num, true, true);
            listBox->scrollToEnsureRowIsOnscreen(num);
        }
    }

    if (code == KeyPress::returnKey) {
        returnKeyPressed(getSelectedIndex());
    } else if (code == KeyPress::escapeKey) {
        cleanup();
    }

    return true;
}

void PresetPage::cleanup() {
    getParentComponent()->exitModalState(1);
    getObj(MainPanel).resetTabToWaveform();
}

void PresetPage::comboBoxChanged(ComboBox* box) {
    if (box == &subfolderBox) {
        int id = box->getSelectedId();
        int index = id - 1;

        if (isPositiveAndBelow(index, subfolders.size())) {
            File file = subfolders[index];
            wavDirectory.setText(file.getFullPathName(), sendNotificationAsync);
        }
    }
}

void PresetPage::triggerAsyncLoad(int index) {
    pendingPresetIndex = index;

    startTimer(DelayLoadId, 20);
}

#include <Util/Util.h>

File PresetPage::getPresetSettingsFile() {
    return CyclePresetBrowserSettings::preferencesFile();
}

void PresetPage::readPresetSettings() {
    const auto preferences = CyclePresetBrowserSettings::readPreferences(getPresetSettingsFile());

    if (!preferences.fileExists) {
        for (int i = 0; i < allItems.size(); ++i) {
            DocumentDetails& deets = allItems.getReference(i);
            int code = deets.getKey().hashCode();

            if (deets.getRating() > 0.f) {
                ratingsMap.set(code, deets.getRating());
            }
        }

        pendingSettings = true;
    }

    for (const auto& rating : preferences.catalog.ratings) {
        ratingsMap.set(rating.first, rating.second);
    }

    dismissedSet.insert(preferences.catalog.dismissed.begin(), preferences.catalog.dismissed.end());
    downloadedSet.insert(preferences.downloaded.begin(), preferences.downloaded.end());
}

void PresetPage::writePresetSettings() {
    if (Util::assignAndWereDifferent(pendingSettings, false)) {
        File settingsFile = getPresetSettingsFile();

        auto* ratingsElem = new XmlElement("Ratings");

        HashMap<int, float>::Iterator iter(ratingsMap);
        while(iter.next()) {
            auto* rating = new XmlElement("Rating");
            rating->setAttribute("code",  iter.getKey());
            rating->setAttribute("value", iter.getValue());

            ratingsElem->addChildElement(rating);
        }

        auto* dismissed = new XmlElement("Dismissed");

        auto it = dismissedSet.begin();
        while(it != dismissedSet.end()) {
            auto* dissed = new XmlElement("Dismissal");
            dissed->setAttribute("code", *it);

            dismissed->addChildElement(dissed);
            ++it;
        }

        auto* downloaded = new XmlElement("DownloadedPresets");
        it = downloadedSet.begin();

        while(it != downloadedSet.end()) {
            auto* dldElem = new XmlElement("Download");
            dldElem->setAttribute("code", *it);

            downloaded->addChildElement(dldElem);
            ++it;
        }

        XmlElement document("PresetSettings");
        document.addChildElement(ratingsElem);
        document.addChildElement(dismissed);
        document.addChildElement(downloaded);

        if (settingsFile.deleteFile()) {
            std::unique_ptr fileStream(settingsFile.createOutputStream());

            if (fileStream != nullptr) {
                String docString = document.toString();
                fileStream->writeString(docString);
                fileStream->flush();
            }
        }
    }
}
