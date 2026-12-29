#include "UI/Workspace.h"
#include "UI/NoteReview.h"

namespace Daw {

using namespace juce;

static String recoveryLabel(const var& entry) {
    if (entry["missingSlots"].size() > 0) {
        return "    Missing plug-in state";
    }
    if (entry["retainedSlots"].size() > 0) {
        return "    Retained plug-in state";
    }
    return (bool) entry["automatic"] ? "    Auto" : "";
}

void Workspace::openHistory() {
    const auto state = send(object({ { "type", "listHistories" } }));
    if (!state.isObject()) {
        return;
    }
    PopupMenu items;
    const auto revision = session.revision();
    for (const auto& entry : *state["projects"].getArray()) {
        const auto time = Time::fromISO8601(entry["created"].toString()).formatted("%d %b %Y  %H:%M:%S");
        const auto title = entry["name"].toString() + "    " + entry["variation"].toString() + "    " + time + recoveryLabel(entry);
        items.addItem(title, [this, entry, revision] {
            if (session.revision() == revision) {
                confirmDiscard([this, entry] {
                    send(object({ { "type", "openVersion" }, { "projectId", entry["projectId"] },
                            { "revisionId", entry["revisionId"] } }));
                });
            }
        });
    }
    if ((int) state["unavailable"] > 0) {
        items.addItem("Unreadable histories    " + state["unavailable"].toString(), false, false, [] {});
    }
    if (!items.getNumItems()) {
        notice("No local versions yet");
        return;
    }
    menu(items, project.getBounds().getBottomLeft());
}

void Workspace::nameVersion(bool branching) {
    const auto revision = session.revision();
    auto* dialog = prompt(branching ? "New variation" : "Save version", {});
    dialog->addTextEditor("name", {});
    auto* editor = dialog->getTextEditor("name");
    editor->setTextToShowWhenEmpty(branching ? "Optional name" : "Version name", palette.text.withAlpha(0.7f));
    dialog->addButton(branching ? "Create" : "Save", 1, KeyPress(KeyPress::returnKey));
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    dialog->setBounds(dialog->getBounds().withSizeKeepingCentre(292, dialog->getHeight()));
    dialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = SafePointer<Workspace>(this), dialog, revision, branching](int accepted) {
        if (!safe || !accepted || revision != safe->session.revision()) {
            return;
        }
        const auto result = safe->send(object({ { "type", branching ? "createVariation" : "createVersion" },
                { "name", dialog->getTextEditorContents("name") } }));
        if (result.isObject()) {
            safe->notice(branching ? "Editing " + result["variation"].toString() : String("Version saved"));
        }
    }), true);
    editor->grabKeyboardFocus();
}

void Workspace::compareNotes(const String& id, const String& name) {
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
    showReview(std::make_unique<NoteReview>(palette, session.revision(), root.getProperty("variation", "Main"),
            name, std::move(changes)));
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

void Workspace::toggleEditHistory() {
    if (review && review->isVisible() && review->browsing()) {
        review->close();
        return;
    }
    const auto journal = send(object({ { "type", "inspectEditHistory" }, { "review", true } }));
    const auto versions = send(object({ { "type", "inspectHistory" } }));
    if (!journal.isObject() || !versions.isObject()) {
        return;
    }
    if (journal.hasProperty("error")) {
        notice(journal["error"]);
    }
    auto panel = std::make_unique<NoteReview>(palette, session.revision(), "Before", "After",
            std::vector<NoteComparison>());
    const auto listen = [this](const var& point, std::function<void(String)> ready) {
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
    };
    panel->browse(HistoryTimeline(journal, versions), [this](var command) { return send(command); }, listen);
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
    items.addItem("New variation...", [this] { nameVersion(true); });
    items.addItem("Save version...", [this] { nameVersion(false); });
    items.addSeparator();
    PopupMenu comparisons;
    const auto compare = [safe = SafePointer<Workspace>(this), revision](const String& id, const String& name) {
        return [safe, revision, id, name] {
            if (safe && safe->session.revision() == revision) {
                safe->compareNotes(id, name);
            }
        };
    };
    const String active = state["active"];
    items.addItem(active, false, true, [] {});
    for (const auto& branch : *state["variations"].getArray()) {
        const String name = branch["name"];
        if (name != active) {
            comparisons.addItem(name, compare(branch["head"], name));
            items.addItem(name, [apply, name] {
                apply(object({ { "type", "switchVariation" }, { "name", name } }));
            });
        }
    }
    comparisons.addSeparator();
    PopupMenu named, recovery, comparePoints;
    for (int i = state["revisions"].size(); --i >= 0;) {
        const auto& entry = state["revisions"][i];
        const String name = entry["name"];
        const auto time = Time::fromISO8601(entry["created"].toString()).formatted("%d %b %Y  %H:%M:%S");
        const auto branch = entry["variation"].toString();
        const auto label = (name.isEmpty() ? branch : name + "    " + branch) + "    " + time + recoveryLabel(entry);
        if (name.isNotEmpty()) {
            comparisons.addItem(label, compare(entry["id"], name));
        } else {
            comparePoints.addItem(label, compare(entry["id"], branch + "  " + time.fromLastOccurrenceOf(" ", false, false)));
        }
        auto& list = name.isEmpty() ? recovery : named;
        list.addItem(label, [apply, id = entry["id"]] {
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
