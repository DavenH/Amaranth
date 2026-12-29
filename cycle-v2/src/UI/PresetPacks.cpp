#include "UI/PresetPacks.h"

#include <algorithm>

namespace CycleV2 {

using namespace juce;

namespace {

constexpr auto catalogKey = "presetPackPaths";

void includePath(StringArray& paths, String path) {
    while (path.isNotEmpty() && !paths.contains(path)) {
        paths.add(path);
        path = path.upToLastOccurrenceOf("/", false, false);
    }
}

String childPath(const String& parent, const String& name) {
    return parent.isEmpty() ? name : parent + "/" + name;
}

}

PresetPacks::PresetPacks(const std::vector<PresetLibraryRecord>& records, PropertySet* settings) :
        library    (records)
    ,   properties (settings) {
    if (properties != nullptr) {
        catalog = StringArray::fromLines(properties->getValue(catalogKey));
        catalog.removeEmptyStrings();
    }
}

PresetPacks::~PresetPacks() {
    writer.removeAllJobs(true, -1);
}

bool PresetPacks::contains(const String& parent, const String& path) {
    return parent.isEmpty() || parent == path || path.startsWith(parent + "/");
}

bool PresetPacks::isRoot(const String& path) {
    return path == "Factory" || path == "User";
}

StringArray PresetPacks::paths() const {
    StringArray result { "Factory", "User" };
    for (const auto& path : catalog) {
        includePath(result, path);
    }
    for (const auto& record : library) {
        includePath(result, record.presentation.pack);
    }
    // A sibling named "Live Set" must never separate "Live" from "Live/Keys".
    std::sort(result.begin(), result.end(), [](const String& a, const String& b) {
        const auto left = StringArray::fromTokens(a, "/", "");
        const auto right = StringArray::fromTokens(b, "/", "");
        return std::lexicographical_compare(left.begin(), left.end(), right.begin(), right.end(),
                [](const String& x, const String& y) { return x.compareIgnoreCase(y) < 0; });
    });
    return result;
}

bool PresetPacks::canRemove(const String& path) const {
    if (path.isEmpty() || isRoot(path) || !catalog.contains(path)) {
        return false;
    }
    for (const auto& child : catalog) {
        if (child != path && contains(path, child)) {
            return false;
        }
    }
    return std::none_of(library.begin(), library.end(), [&](const auto& record) {
        return contains(path, record.presentation.pack);
    });
}

Result PresetPacks::validate(const String& parent, const String& name, const String& source) const {
    if (name.isEmpty() || name.containsAnyOf("/\\\r\n") || name == "." || name == "..") {
        return Result::fail("Enter a name without slashes.");
    }
    const auto available = paths();
    if (!available.contains(parent) && !(parent.isEmpty() && source.isNotEmpty())) {
        return Result::fail("Choose a parent pack.");
    }
    if (source.isNotEmpty() && (isRoot(source) || !available.contains(source) || contains(source, parent))) {
        return Result::fail("Cannot move this pack here.");
    }
    const auto next = childPath(parent, name);
    if (available.contains(next, true) && !next.equalsIgnoreCase(source)) {
        return Result::fail("That pack already exists.");
    }
    return Result::ok();
}

Result PresetPacks::create(const String& parent, const String& name, const File& assignFile) {
    const auto valid = validate(parent, name.trim());
    if (valid.failed()) {
        return valid;
    }
    Edit edit;
    edit.paths = catalog;
    const auto path = childPath(parent, name.trim());
    edit.to = path;
    includePath(edit.paths, path);
    edit.message = "Created " + name.trim();
    if (assignFile != File()) {
        return assignTo(std::move(edit), assignFile, path);
    }
    return submit(std::move(edit));
}

Result PresetPacks::assign(const File& file, const String& destination) {
    if (!paths().contains(destination)) {
        return Result::fail("Unknown pack.");
    }
    Edit edit;
    edit.paths = catalog;
    return assignTo(std::move(edit), file, destination);
}

Result PresetPacks::assignTo(Edit edit, const File& file, const String& destination) {
    for (const auto& record : library) {
        if (record.file == file && record.metadataReady) {
            if (record.presentation.pack == destination) {
                return Result::ok();
            }
            includePath(edit.paths, record.presentation.pack);
            edit.changes.push_back({ file, record.storedPack, destination });
            edit.message = record.name + " moved to " + destination.replace("/", " / ");
            return submit(std::move(edit));
        }
    }
    return Result::fail("Preset is unavailable.");
}

Result PresetPacks::relocate(const String& path, const String& parent, const String& name) {
    const auto valid = validate(parent, name.trim(), path);
    if (valid.failed() || path.isEmpty()) {
        return Result::fail(path.isEmpty() ? "Choose a pack." : valid.getErrorMessage());
    }
    Edit edit;
    edit.from = path;
    edit.to = childPath(parent, name.trim());
    if (path == edit.to) {
        return Result::ok();
    }
    edit.message = "Updated " + edit.to.replace("/", " / ");
    edit.paths = catalog;
    for (int i = edit.paths.size(); --i >= 0;) {
        if (contains(path, edit.paths[i])) {
            edit.paths.remove(i);
        }
    }
    if (path.contains("/")) {
        includePath(edit.paths, path.upToLastOccurrenceOf("/", false, false));
    }
    for (const auto& child : paths()) {
        if (contains(path, child)) {
            includePath(edit.paths, edit.to + child.substring(path.length()));
        }
    }
    for (const auto& record : library) {
        const auto& current = record.presentation.pack;
        if (contains(path, current)) {
            edit.changes.push_back({ record.file, record.storedPack, edit.to + current.substring(path.length()) });
        }
    }
    return submit(std::move(edit));
}

Result PresetPacks::remove(const String& path) {
    if (!canRemove(path)) {
        return Result::fail("Only empty packs can be deleted.");
    }
    Edit edit;
    edit.paths = catalog;
    edit.paths.removeString(path);
    edit.message = "Deleted " + path.fromLastOccurrenceOf("/", false, false);
    return submit(std::move(edit));
}

Result PresetPacks::undo() {
    return canUndo() ? submit(*previous, true) : Result::fail("Nothing to undo.");
}

Result PresetPacks::submit(Edit edit, bool undoing) {
    if (saving || std::any_of(library.begin(), library.end(), [](const auto& record) {
            return !record.metadataReady;
        })) {
        return Result::fail("Wait for the library to finish updating.");
    }
    if (edit.changes.empty()) {
        publish(edit, undoing);
        return Result::ok();
    }
    saving = true;
    writer.addJob([owner = WeakReference<PresetPacks>(this), edit = std::move(edit), undoing] {
        auto batch = std::make_shared<PresetMetadataStore::PackBatch>();
        const auto result = batch->prepare(edit.changes);
        MessageManager::callAsync([owner, batch, edit, undoing, result] {
            if (owner == nullptr) {
                return;
            }
            const auto saved = result.failed() ? result : batch->commit();
            owner->saving = false;
            if (saved.wasOk()) {
                owner->publish(edit, undoing);
            } else if (owner->onError) {
                owner->onError(saved.getErrorMessage());
            }
        });
    });
    return Result::ok();
}

void PresetPacks::publish(const Edit& edit, bool undoing) {
    previous.reset();
    if (!undoing) {
        previous = edit;
        previous->paths = catalog;
        previous->message = "Pack edit undone";
        std::swap(previous->from, previous->to);
        for (auto& change : previous->changes) {
            std::swap(change.before, change.after);
        }
    }
    catalog = edit.paths;
    if (properties != nullptr) {
        properties->setValue(catalogKey, catalog.joinIntoString("\n"));
    }
    if (onSaved) {
        onSaved(edit);
    }
}

}
