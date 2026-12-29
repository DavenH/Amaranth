#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

void Workspace::openHistory() {
    const auto state = send(object({ { "type", "listHistories" } }));
    if (!state.isObject()) {
        return;
    }
    PopupMenu items;
    const auto revision = session.revision();
    for (const auto& entry : *state["projects"].getArray()) {
        const auto time = Time::fromISO8601(entry["created"].toString()).formatted("%d %b %Y  %H:%M:%S");
        const auto title = entry["name"].toString() + "    " + entry["variation"].toString() + "    " + time;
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
    const String active = state["active"];
    items.addItem(active, false, true, [] {});
    for (const auto& branch : *state["variations"].getArray()) {
        const String name = branch["name"];
        if (name != active) {
            items.addItem(name, [apply, name] {
                apply(object({ { "type", "switchVariation" }, { "name", name } }));
            });
        }
    }
    PopupMenu named, recovery;
    for (int i = state["revisions"].size(); --i >= 0;) {
        const auto& entry = state["revisions"][i];
        const String name = entry["name"];
        const auto time = Time::fromISO8601(entry["created"].toString()).formatted("%d %b %Y  %H:%M:%S");
        const auto branch = entry["variation"].toString();
        const auto label = (name.isEmpty() ? branch : name + "    " + branch) + "    " + time;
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
    return items;
}

}
