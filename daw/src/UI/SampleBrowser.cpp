#include "UI/SampleBrowser.h"
#include "Hosting/SampleTransfer.h"

namespace Daw {

using namespace juce;

SampleBrowser::SampleBrowser(Session& owner, const File& settings) :
        session(owner)
    ,   library(settings) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    for (auto* button : std::initializer_list<TextButton*> { &choose, &rescan, &dismiss, &star, &automatic, &add, &listen }) {
        addAndMakeVisible(button);
        button->setMouseClickGrabsKeyboardFocus(false);
        button->setWantsKeyboardFocus(false);
    }
    for (auto* list : { &locations, &results }) {
        addAndMakeVisible(list);
        list->setRowHeight(27);
        list->setOutlineThickness(0);
        list->getViewport()->setScrollBarThickness(9);
    }
    addChildComponent(send);
    send.setMouseClickGrabsKeyboardFocus(false);
    send.onClick = [this] { sendToSampler(); };
    addChildComponent(restore);
    restore.setWantsKeyboardFocus(false);
    restore.onClick = [this] { resetSample(); };
    addAndMakeVisible(search);
    search.onTextChange = [this] { filter(); };
    search.onEscapeKey = [this] {
        search.clear();
        if (isShowing()) {
            results.grabKeyboardFocus();
        }
    };
    search.onReturnKey = [this] {
        if (isShowing()) {
            results.grabKeyboardFocus();
        }
        if (library.searching()) {
            playResult = true;
        } else {
            play(0);
        }
    };
    addAndMakeVisible(level);
    level.setName("Preview level");
    level.setSliderStyle(Slider::LinearHorizontal);
    level.setTextBoxStyle(Slider::TextBoxRight, true, 56, 22);
    level.setTextValueSuffix(" dB");
    level.setRange(-60, 0, 1);
    level.setValue(-12, dontSendNotification);
    level.setDoubleClickReturnValue(true, -12);
    level.onValueChange = [this] { session.audition.setGain((float) level.getValue()); };
    listen.onClick = [this] { toggle(); };
    listen.setTooltip("Preview or stop\tSpace");
    automatic.setClickingTogglesState(true);
    automatic.setToggleState(true, dontSendNotification);
    automatic.onClick = [this] {
        if (!automatic.getToggleState()) {
            stop();
        }
        updateButtons();
    };
    star.onClick = [this] {
        library.favorite(selected);
        if (locations.getSelectedRow() == 1) {
            filter();
        }
        updateButtons();
        results.repaint();
    };
    add.onClick = [this] { returnKeyPressed(results.getSelectedRow()); };
    choose.onClick = [this] { chooseFolder(); };
    rescan.onClick = [this] {
        if (library.scanning()) {
            library.cancel();
            cancelled = true;
        } else if (library.paused()) {
            library.resume();
        } else {
            scan(library.root());
        }
        updateScan();
    };
    dismiss.onClick = [this] { close(); };
    library.updateProject(session.project());
    locations.selectRow(0);
    updateScan();
    updateButtons();
}

SampleBrowser::~SampleBrowser() {
    stopTimer();
    stop();
    decoded.reset();
    results.setModel(nullptr);
    locations.setModel(nullptr);
}

void SampleBrowser::visibilityChanged() {
    if (isVisible()) {
        startTimerHz(50);
        updateProject();
        if (selected != File() && !decoded) {
            load();
            updateButtons();
        }
    } else {
        stopTimer();
        playResult = false;
        pendingInsert = {};
        stop();
        decoded.reset();
        preview.setSource({});
    }
}

void SampleBrowser::updateProject() {
    destinations.clear();
    for (auto track : session.project()) {
        if (auto slot = instrumentSlot(track); slot.isValid()) {
            const String id = slot["id"];
            if (auto* instance = session.audio().plugin(id); instance && supportsSampleImport(*instance)) {
                destinations.emplace(id, track);
            }
        }
    }
    updateButtons();
    if (library.updateProject(session.project()) && locations.getSelectedRow() == 2) {
        filter();
    }
}

void SampleBrowser::chooseFolder() {
    chooser = std::make_unique<FileChooser>("Sample folder", library.root());
    chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
            [safe = SafePointer<SampleBrowser>(this)](const FileChooser& dialog) {
                if (safe && dialog.getResult().isDirectory()) {
                    safe->scan(dialog.getResult());
                }
            });
}

void SampleBrowser::scan(const File& folder) {
    cancelled = false;
    library.scan(folder);
    select(-1, false);
    results.updateContent();
    search.setText({}, false);
    locations.updateContent();
    locations.selectRow(0);
    filter();
    updateScan();
}

void SampleBrowser::filter(bool revealSample) {
    playResult = false;
    locateAfterScan = revealSample && library.scanning();
    const int scope = revealSample ? SampleLibrary::containingFolder : locations.getSelectedRow();
    library.filter(scope, search.getText(), selected);
    updateButtons();
}

void SampleBrowser::showResults() {
    const ScopedValueSetter<bool> guard(filtering, true);
    locations.selectRow(library.selectedScope());
    results.updateContent();
    const int row = getNumRows() ? jmax(0, library.selectedRow()) : -1;
    if (row < 0) {
        results.deselectAllRows();
    } else {
        results.selectRow(row);
    }
    select(row, false);
    updateButtons();
    if (playResult) {
        playResult = false;
        play(0);
    }
    repaint();
}

int SampleBrowser::Folders::getNumRows() {
    return 3 + owner.library.folders().size();
}

var SampleBrowser::Folders::getDragSourceDescription(const SparseSet<int>& rows) {
    if (owner.targetLane.isNotEmpty() || rows.size() != 1 || rows[0] < 3 || rows[0] >= getNumRows()) {
        return {};
    }
    owner.stop();
    const auto folder = owner.library.root().getChildFile(owner.library.folders()[rows[0] - 3]);
    return object({ { "sampleFolder", folder.getFullPathName() } });
}

void SampleBrowser::Folders::selectedRowsChanged(int row) {
    if (!owner.filtering && row >= 0) {
        owner.filter();
    }
}

int SampleBrowser::getNumRows() {
    return library.size();
}

void SampleBrowser::selectedRowsChanged(int row) {
    if (!filtering && !library.searching()) {
        locateAfterScan = false;
        select(row, automatic.getToggleState());
    }
}

void SampleBrowser::listBoxItemClicked(int row, const MouseEvent&) {
    if (!library.searching() && automatic.getToggleState() && row == results.getSelectedRow()) {
        play(region.getStart());
    }
}

void SampleBrowser::select(int row, bool audition) {
    const File file = isPositiveAndBelow(row, getNumRows()) ? library.at(row).file : File();
    if (file == selected) {
        return;
    }
    stop();
    pendingInsert = {};
    selected = file;
    anchor = -1;
    region = {};
    error.clear();
    preview.setSource({});
    decoded.reset();
    if (selected != File()) {
        pendingFrame = audition ? 0 : -1;
        load();
    }
    updateButtons();
    repaint(inspector);
    repaint(getLocalBounds().removeFromBottom(28));
}

void SampleBrowser::load(AudioAsset::Ptr existing) {
    error.clear();
    published = false;
    decoded = std::make_shared<Decode>();
    decoded->rate = session.audio().sampleRate();
    if (!existing && library.inProject(selected)) {
        existing = AudioAsset::inProject(session.project(), selected);
    }
    decoder.addJob([file = selected, existing, work = std::weak_ptr<Decode>(decoded)] {
        if (work.expired()) {
            return;
        }
        String failure;
        auto asset = existing && existing->matches(file) ? existing : AudioAsset::read(file, &failure);
        if (auto target = work.lock()) {
            if (asset) {
                target->output = asset->atRate(target->rate);
                if (target->output) {
                    target->source = asset;
                } else {
                    failure = AudioAsset::memoryError;
                }
            }
            target->error = failure;
            target->ready = true;
        }
    });
}

AudioAsset::Ptr SampleBrowser::source() const {
    return decoded && published ? decoded->source : nullptr;
}

bool SampleBrowser::withPreview(const File& file, std::function<void(AudioAsset::Ptr)> apply) {
    if (!isVisible() || file != selected || !decoded) {
        return false;
    }
    if (!published) {
        pendingInsert = std::move(apply);
    } else if (auto asset = source()) {
        apply(asset);
    }
    return true;
}

void SampleBrowser::updateScan() {
    scanned = library.found();
    rescan.setButtonText(library.scanning() ? "Cancel" : library.paused() ? "Continue" : "Refresh");
    rescan.setTooltip(library.paused() ? "Index 100,000 more samples" : "");
    repaint();
}

void SampleBrowser::timerCallback() {
    const auto active = search.hasKeyboardFocus(true) ? Shortcuts::Search
            : locations.hasKeyboardFocus(true) ? Shortcuts::Folders : Shortcuts::Results;
    if (shortcuts != active) {
        shortcuts = active;
        repaint(getLocalBounds().removeFromBottom(28));
    }
    if (library.scanning()) {
        const int scope = locations.getSelectedRow();
        const auto path = scope >= 3 ? library.folders()[scope - 3] : String();
        if (library.publish()) {
            const ScopedValueSetter<bool> guard(filtering, true);
            locations.updateContent();
            if (scope >= 3) {
                locations.selectRow(3 + library.folders().indexOf(path));
            }
            filter(locateAfterScan);
            updateScan();
        } else if (scanned != library.found()) {
            scanned = library.found();
            repaint(inspector.withY(0).withHeight(44));
        }
    }
    if (library.publishFilter()) {
        showResults();
    }
    if (library.updateFormats(results.getRowContainingPosition(1, 1), results.getHeight() / results.getRowHeight() + 2)) {
        results.repaint();
        repaint(inspector);
    }
    if (decoded && decoded->ready && !published) {
        published = true;
        if (auto asset = source()) {
            if (region.getEnd() > asset->samples->getNumSamples()) {
                region = {};
            }
            preview.setSource(asset);
            if (pendingInsert) {
                auto apply = std::exchange(pendingInsert, {});
                apply(asset);
            } else if (pendingFrame >= 0) {
                play(pendingFrame);
            }
        } else {
            pendingFrame = -1;
            pendingInsert = {};
            error = decoded->error.isNotEmpty() ? decoded->error : "Cannot read this recording";
        }
        updateButtons();
        repaint(inspector);
    }
    if (preview.updated()) {
        repaint(waveform);
    }
}

void SampleBrowser::updateCursor(double displayTime) {
    setCursorSeconds(session.audition.audibleSeconds(displayTime));
}

void SampleBrowser::stop() {
    pendingFrame = -1;
    session.audition.stop();
    setCursorSeconds(-1.);
}

void SampleBrowser::play(int frame) {
    if (!decoded) {
        return;
    }
    if (!published) {
        pendingFrame = frame;
        return;
    }
    const auto asset = source();
    if (!asset) {
        return;
    }
    pendingFrame = -1;
    error = session.startDevice();
    if (error.isNotEmpty()) {
        repaint(inspector);
        return;
    }
    if (decoded->rate != session.audio().sampleRate()) {
        pendingFrame = frame;
        load(asset);
        updateButtons();
        return;
    }
    const double ratio = decoded->rate / asset->rate;
    const int end = region.isEmpty() ? decoded->output->getNumSamples() : roundToInt(region.getEnd() * ratio);
    session.audition.start(decoded->output, decoded->rate, { roundToInt(frame * ratio), end });
    updateCursor(session.displayTime());
    if (auditioning() && auditionStarted) {
        auditionStarted();
    }
}

void SampleBrowser::toggle() {
    if (pendingFrame >= 0 || auditioning()) {
        stop();
    } else {
        play(region.getStart());
    }
}

void SampleBrowser::setTarget(const String& lane, Tree sample) {
    targetLane = lane;
    restore.setVisible(sample.isValid());
    locateAfterScan = false;
    if (sample.isValid()) {
        const ScopedValueSetter<bool> guard(filtering, true);
        search.setText({}, false);
        locations.deselectAllRows();
        results.deselectAllRows();
        library.updateProject(session.project());
        selected = File(sample["audioPath"].toString());
        const int frames = sample["durationFrames"];
        region = frames == (int) sample["sourceFrames"] ? Range<int>()
                : Range<int>::withStartAndLength(sample["offsetFrames"], frames);
        filter(true);
    }
    updateButtons();
    repaint();
}

void SampleBrowser::updateButtons() {
    const bool ready = source() != nullptr && !library.searching();
    send.setVisible(targetLane.isEmpty() && !destinations.empty());
    send.setEnabled(ready);
    add.setEnabled(ready);
    add.setButtonText(targetLane.isNotEmpty() ? "Use for " + targetLane
            : region.isEmpty() ? String("Insert at playhead") : String("Insert selection"));
    listen.setEnabled(ready);
    rescan.setEnabled(library.root() != File());
    star.setEnabled(selected != File());
    const bool saved = library.starred(selected);
    star.setToggleState(saved, dontSendNotification);
    star.setButtonText(saved ? "Starred" : "Favorite");
    automatic.setButtonText(automatic.getToggleState() ? "Auto on" : "Auto off");
}

void SampleBrowser::sendToSampler() {
    stop();
    PopupMenu menu;
    const int folderIndex = locations.getSelectedRow() - 3;
    const auto folder = isPositiveAndBelow(folderIndex, library.folders().size())
            ? library.root().getChildFile(library.folders()[folderIndex]) : File();
    for (const auto& [id, track] : destinations) {
        const auto slot = instrumentSlot(track);
        auto stage = [safe = SafePointer<SampleBrowser>(this), slot, id = id](File file, Range<int> range) {
            if (!safe || !slot.isAChildOf(safe->session.project())) {
                return;
            }
            auto& owner = safe->session;
            auto* processor = owner.audio().plugin(id);
            if (!processor || !supportsSampleImport(*processor)) {
                return;
            }
            auto result = owner.dispatch(object({ { "type", "openPluginEditor" }, { "slotId", id } }));
            if (!(bool) result["ok"] || owner.audio().plugin(id) != processor || !stageSample(*processor, file, range)) {
                safe->error = "Open Inlay's native editor and finish the current import.";
                safe->repaint();
            } else {
                safe->error.clear();
                safe->repaint();
            }
        };
        menu.addSectionHeader(track["name"].toString());
        menu.addItem(region.isEmpty() ? selected.getFileName() : String("Selected region"),
                [stage, file = selected, range = region] { stage(file, range); });
        if (folder != File()) {
            menu.addItem("Folder    " + folder.getFileName(), [stage, folder] { stage(folder, {}); });
        }
    }
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(send).withDeletionCheck(*this));
}

bool SampleBrowser::keyPressed(const KeyPress& key) {
    if (key == KeyPress::escapeKey) {
        close();
    } else if (key == KeyPress::spaceKey) {
        toggle();
    } else if (key.getTextCharacter() == '/' || (key.getModifiers().isCommandDown() && key.getKeyCode() == 'F')) {
        search.grabKeyboardFocus();
        search.selectAll();
    } else if (key == KeyPress::downKey || key == KeyPress::upKey) {
        if (isShowing()) {
            results.grabKeyboardFocus();
        }
        results.keyPressed(key);
    } else if (key == KeyPress::returnKey && !locations.hasKeyboardFocus(true)) {
        returnKeyPressed(results.getSelectedRow());
    } else if (key == KeyPress::backspaceKey || key == KeyPress::deleteKey) {
        return true;
    } else {
        return false;
    }
    return true;
}

void SampleBrowser::returnKeyPressed(int row) {
    if (!library.searching() && isPositiveAndBelow(row, getNumRows()) && source() && insert) {
        stop();
        insert(selected, region);
    }
}

var SampleBrowser::getDragSourceDescription(const SparseSet<int>& rows) {
    if (targetLane.isNotEmpty() || library.searching() || rows.size() != 1 || !isPositiveAndBelow(rows[0], getNumRows())) {
        return {};
    }
    stop();
    const auto file = library.at(rows[0]).file;
    const auto range = file == selected ? region : Range<int>();
    const auto asset = file == selected ? source() : nullptr;
    double seconds = 0.;
    if (asset) {
        seconds = (range.isEmpty() ? asset->samples->getNumSamples() : range.getLength()) / asset->rate;
    }
    return object({ { "sample", file.getFullPathName() }, { "offset", range.getStart() },
            { "end", range.getEnd() }, { "seconds", seconds } });
}

int SampleBrowser::frameAt(int x) const {
    const auto count = source()->samples->getNumSamples();
    return jlimit(0, count, roundToInt(count * (double) (x - waveform.getX()) / waveform.getWidth()));
}

void SampleBrowser::mouseDown(const MouseEvent& e) {
    if (waveform.contains(e.getPosition()) && source()) {
        stop();
        anchor = frameAt(e.x);
        region = {};
        updateButtons();
        repaint(inspector);
    }
}

void SampleBrowser::mouseDrag(const MouseEvent& e) {
    if (anchor >= 0 && source() && e.mouseWasDraggedSinceMouseDown()) {
        region = Range<int>::between(anchor, frameAt(e.x));
        updateButtons();
        repaint(inspector);
    }
}

void SampleBrowser::mouseUp(const MouseEvent&) {
    if (anchor >= 0 && source() && (region.isEmpty() || automatic.getToggleState())) {
        play(region.isEmpty() ? anchor : region.getStart());
    }
    anchor = -1;
}

}
