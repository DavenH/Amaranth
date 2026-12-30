#include "UI/Workspace.h"
#include "UI/NoteReview.h"

namespace Daw {

using namespace juce;

static String recoveryLabel(const var& entry) {
    if (entry["missingSlots"].size() > 0) {
        return "Missing plug-in state";
    }
    if (entry["retainedSlots"].size() > 0) {
        return "Retained plug-in state";
    }
    return (bool) entry["automatic"] ? "Auto" : "";
}

static void addHistoryItem(PopupMenu& menu, const var& entry, const String& age, std::function<void()> action) {
    const String name = entry["name"];
    const String branch = entry["variation"];
    PopupMenu::Item item(name.isEmpty() ? branch : name);
    StringArray details { name.isEmpty() ? String() : branch, recoveryLabel(entry), age };
    details.removeEmptyStrings();
    item.shortcutKeyDescription = details.joinIntoString(", ");
    item.action = std::move(action);
    menu.addItem(std::move(item));
}

void Workspace::openHistory() {
    const auto state = send(object({ { "type", "listHistories" } }));
    if (!state.isObject()) {
        return;
    }
    PopupMenu items;
    const auto revision = session.revision();
    const auto now = Time::getCurrentTime();
    for (const auto& entry : *state["projects"].getArray()) {
        const auto time = HistoryTimeline::age(Time::fromISO8601(entry["created"].toString()), now);
        addHistoryItem(items, entry, time, [this, entry, revision] {
            if (session.revision() == revision) {
                confirmDiscard([this, entry] {
                    send(object({ { "type", "openVersion" }, { "projectId", entry["projectId"] },
                            { "revisionId", entry["revisionId"] } }));
                });
            }
        });
    }
    if ((int) state["unavailable"] > 0) {
        PopupMenu::Item item("Unreadable histories");
        item.shortcutKeyDescription = state["unavailable"].toString();
        items.addItem(item.setEnabled(false));
    }
    if (!items.getNumItems()) {
        notice("No local versions yet");
        return;
    }
    menu(items, project.getBounds().getBottomLeft());
}

static bool hasPluginSlots(const var& score) {
    const auto& tracks = score["children"];
    for (int t = 0; t < tracks.size(); ++t) {
        const auto& slots = tracks[t]["children"];
        for (int s = 0; s < slots.size(); ++s) {
            if (slots[s].hasProperty("plugin")) {
                return true;
            }
        }
    }
    return false;
}

void Workspace::promptVersion(var command, const String& title, const String& body) {
    const auto revision = session.revision();
    const bool branching = command["type"] == "createVariation";
    const bool restoring = command["type"] == "restoreVersion";
    auto* dialog = prompt(title, body);
    if (!restoring) {
        dialog->addTextEditor("name", {}, body.isEmpty() ? "" : "Variation name (optional)");
        dialog->getTextEditor("name")->setTextToShowWhenEmpty(branching ? "Optional name" : "Version name",
                palette.text.withAlpha(0.7f));
    }
    dialog->addButton(restoring ? "Restore" : branching ? "Create" : "Save", 1, KeyPress(KeyPress::returnKey));
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    if (body.isEmpty()) {
        dialog->setBounds(dialog->getBounds().withSizeKeepingCentre(292, dialog->getHeight()));
    }
    dialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = SafePointer<Workspace>(this), dialog, revision, command, branching, restoring](int accepted) {
        if (!safe || !accepted || revision != safe->session.revision()) {
            return;
        }
        if (!restoring) {
            command.getDynamicObject()->setProperty("name", dialog->getTextEditorContents("name"));
        }
        const auto result = safe->send(command);
        if (result.isObject()) {
            const String variation = result["variation"];
            safe->notice(restoring ? "Restored " + variation : branching ? "Editing " + variation : String("Version saved"));
        }
    }), true);
    if (!restoring) {
        dialog->getTextEditor("name")->grabKeyboardFocus();
    }
}

void Workspace::listenToHistory(const var& point, std::function<void(String)> ready) {
    if (point.isVoid()) {
        session.endHistoryAudition();
        updatePlaybackSettings();
        return;
    }
    session.auditionHistory(point, [this, ready = std::move(ready)](String error) {
        updatePlaybackSettings();
        ready(error);
        if (error.isNotEmpty()) {
            notice(error);
        }
    });
}

void Workspace::compareNotes(const String& id, const String& name, const String& branch) {
    const auto score = send(object({ { "type", "inspectScore" }, { "revisionId", id } }));
    if (!score.isObject()) {
        return;
    }
    const auto root = session.project();
    auto changes = NoteComparison::compare(describe(root), score);
    if (changes.empty()) {
        if (review) {
            review->close();
        }
        notice("No note changes");
        return;
    }
    auto panel = std::make_unique<NoteReview>(palette, session.revision(), root.getProperty("variation", "Main"),
            name, std::move(changes));
    panel->enableRetrieval([this](var request) { return send(request); },
            [this](const var& point, std::function<void(String)> ready) { listenToHistory(point, std::move(ready)); },
            [this](String message) { notice(message); }, object({ { "revisionId", id }, { "variation", branch } }), name);
    showReview(std::move(panel));
}

void Workspace::layoutEdits(Area cells, int transportLeft) {
    constexpr int selectorWidth = 112;
    variation.setVisible(transportLeft - cells.getRight() >= selectorWidth + 6);
    if (variation.isVisible()) {
        variation.setBounds(cells.withWidth(selectorWidth).reduced(2, 0));
        cells.translate(selectorWidth, 0);
    }
    undo.setBounds(cells.removeFromLeft(30).reduced(0, 1));
    redo.setBounds(cells.removeFromLeft(30).reduced(0, 1));
    editHistory.setBounds(cells.reduced(0, 1));
}

// Keep mixer controls and the live editor bound to the document. Only the
// arrangement clip layer follows the graph that reached the audio device.
void Workspace::refreshAuditionClips(Tree score) {
    auditionScore = score;
    auditionPreviews.clear();
    std::map<String, Tree> sounding;
    for (auto track : score) {
        sounding.emplace(track["id"], track);
        for (auto clip : track) {
            if (clip.hasType("clip") && !isAudioClip(clip)) {
                auditionPreviews[clip["id"]].refresh(clip, score["tempo"]);
            }
        }
    }
    for (auto& row : rows) {
        const auto it = sounding.find(row.track["id"]);
        row.sounding = it == sounding.end() ? Tree() : it->second;
    }
}

void Workspace::toggleEditHistory() {
    if (review && review->isVisible() && review->browsing()) {
        review->close();
        return;
    }
    refreshEditHistory();
}

void Workspace::refreshEditHistory() {
    const bool updating = review && review->browsing() && review->isVisible();
    if (!updating || versionListRevision != session.versionListRevision() || displayedProject != session.project()) {
        savedVersions = send(object({ { "type", "inspectHistory" } }));
        versionListRevision = session.versionListRevision();
    }
    const auto journal = send(object({ { "type", "inspectEditHistory" }, { "review", true } }));
    if (!journal.isObject() || !savedVersions.isObject()) {
        if (updating) {
            review->close();
        }
        return;
    }
    if (journal.hasProperty("error")) {
        notice(journal["error"]);
    }
    HistoryTimeline timeline(journal, savedVersions);
    if (updating) {
        review->refreshHistory(session.revision(), std::move(timeline));
        return;
    }
    auto panel = std::make_unique<NoteReview>(palette, session.revision(), "Before", "After",
            std::vector<NoteComparison>());
    const auto listen = [this](const var& point, std::function<void(String)> ready) {
        listenToHistory(point, std::move(ready));
    };
    panel->browse(std::move(timeline), [this](var command) { return send(command); }, listen);
    panel->enableRetrieval([this](var request) { return send(request); }, listen, [this](String message) { notice(message); });
    panel->bindTravel(undo, redo);
    panel->usePoint = [this](EditHistory::Target target, bool branch) {
        const auto& point = target.point;
        const auto age = HistoryTimeline::age(point.created, Time::getCurrentTime());
        const String side = target.first ? "Before" : "After";
        const String active = session.project().getProperty("variation", "Main");
        const auto title = branch ? "New variation from " + side : "Restore " + active + " to " + side + "?";
        auto body = point.label + " in " + point.branch;
        if (age.isNotEmpty()) {
            body += " (" + age + ")";
        }
        body += branch ? "\n" + active + " stays intact. Undo resets." : "\nStrata keeps a checkpoint. Undo resets.";
        auto command = point.request(branch ? "createVariation" : "restoreVersion");
        if (!point.revision && hasPluginSlots(target.score)) {
            body += "\nUse current settings where recorded plug-in settings are unavailable?";
            command.getDynamicObject()->setProperty("useCurrentPluginState", true);
        }
        promptVersion(command, title, body);
    };
    showReview(std::move(panel));
}

void Workspace::showReview(std::unique_ptr<NoteReview> panel) {
    if (samples.getToggleState()) {
        toggleSamples();
    }
    review = std::move(panel);
    editHistory.setToggleState(review->browsing(), dontSendNotification);
    review->dismissed = [this] {
        editHistory.setToggleState(false, dontSendNotification);
        resized();
        if (isShowing()) {
            grabKeyboardFocus();
        }
        triggerAsyncUpdate();
    };
    addAndMakeVisible(*review);
    resized();
    if (review->isShowing()) {
        review->grabKeyboardFocus();
    }
}

PopupMenu Workspace::versionMenu() {
    PopupMenu items;
    const auto state = send(object({ { "type", "inspectHistory" } }));
    if (!state.isObject()) {
        items.addItem("History unavailable", false, false, [] {});
        return items;
    }
    const auto revision = session.revision();
    const auto apply = [safe = SafePointer<Workspace>(this), revision](const var& command) {
        if (safe && safe->session.revision() == revision) {
            safe->send(command);
        }
    };
    items.addItem("New variation...", [this] { promptVersion(object({ { "type", "createVariation" } }), "New variation"); });
    items.addItem("Save version...", [this] { promptVersion(object({ { "type", "createVersion" } }), "Save version"); });
    items.addItem("Edit history", true, editHistory.getToggleState(), [this] { toggleEditHistory(); });
    items.addSeparator();
    PopupMenu comparisons;
    const auto compare = [safe = SafePointer<Workspace>(this), revision](const String& id, const String& name, const String& branch) {
        return [safe, revision, id, name, branch] {
            if (safe && safe->session.revision() == revision) {
                safe->compareNotes(id, name, branch);
            }
        };
    };
    const String active = state["active"];
    items.addItem(active, false, true, [] {});
    for (const auto& branch : *state["variations"].getArray()) {
        const String name = branch["name"];
        if (name != active) {
            comparisons.addItem(name, compare(branch["head"], name, name));
            items.addItem(name, [apply, name] {
                apply(object({ { "type", "switchVariation" }, { "name", name } }));
            });
        }
    }
    comparisons.addSeparator();
    PopupMenu named, recovery, comparePoints;
    const auto now = Time::getCurrentTime();
    for (int i = state["revisions"].size(); --i >= 0;) {
        const auto& entry = state["revisions"][i];
        const String name = entry["name"];
        const auto time = HistoryTimeline::age(Time::fromISO8601(entry["created"].toString()), now);
        const auto branch = entry["variation"].toString();
        if (name.isNotEmpty()) {
            addHistoryItem(comparisons, entry, time, compare(entry["id"], name, branch));
        } else {
            addHistoryItem(comparePoints, entry, time, compare(entry["id"], branch + "  " + time, branch));
        }
        auto& list = name.isEmpty() ? recovery : named;
        addHistoryItem(list, entry, time, [apply, id = entry["id"]] {
            apply(object({ { "type", "restoreVersion" }, { "revisionId", id } }));
        });
    }
    if (named.getNumItems() || recovery.getNumItems()) {
        items.addSeparator();
        items.addSubMenu("Restore version", named, named.getNumItems() > 0);
        items.addSubMenu("Recovery points", recovery, recovery.getNumItems() > 0);
    }
    if (comparePoints.getNumItems()) {
        comparisons.addSubMenu("Recovery points", comparePoints);
    }
    if (comparisons.getNumItems()) {
        items.addSubMenu("Compare notes", comparisons);
    }
    return items;
}

}
