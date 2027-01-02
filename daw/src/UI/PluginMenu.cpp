#include "UI/PluginMenu.h"

namespace Daw {

using namespace juce;

namespace {

struct Copy {
    String label;
    String detail;
    StringArray location;
};

Copy describe(const CatalogEntry& entry) {
    const auto& [type, build] = entry;
    const auto& path = type.fileOrIdentifier;
    auto parts = StringArray::fromTokens(path, "/\\", "");
    parts.removeEmptyStrings();
    if (build.isObject() && ((bool) build["published"] || build["workspace"].toString().isNotEmpty())) {
        const auto origin = (bool) build["published"] ? String("Published") : build["workspace"].toString();
        return { origin, build["configuration"].toString() + " " + PluginBuild::version(build), parts };
    }
    if (!File::isAbsolutePath(path)) {
        return { type.manufacturerName.isEmpty() ? type.name : type.manufacturerName, type.version, parts };
    }

    const auto folder = File(path).getParentDirectory();
    const auto preset = folder.getParentDirectory();
    const auto buildRoot = preset.getParentDirectory();
    if (preset.getFileName().startsWith("plugin-") && buildRoot.getFileName() == "build") {
        const auto configuration = preset.getFileName().fromFirstOccurrenceOf("-", false, false);
        return { buildRoot.getParentDirectory().getFileName(), configuration.substring(0, 1).toUpperCase()
                + configuration.substring(1), parts };
    }
    if (path.contains("/Library/Audio/Plug-Ins/VST3/")) {
        return { path.startsWith("/Library/") ? "System plug-ins" : "User plug-ins", type.version, parts };
    }
    return { folder.getFileName(), type.version, parts };
}

String copyLabel(const std::vector<Copy>& copies, const Copy& copy, int id) {
    // Keep the nearest differing folder or bundle name for otherwise identical choices.
    StringArray distinct;
    for (const auto& other : copies) {
        if (&copy == &other || copy.label != other.label || copy.detail != other.detail) {
            continue;
        }
        int a = copy.location.size() - 1;
        int b = other.location.size() - 1;
        while (a >= 0 && b >= 0 && copy.location[a] == other.location[b]) {
            --a;
            --b;
        }
        distinct.addIfNotAlreadyThere(a >= 0 ? copy.location[a] : String::toHexString(id));
    }
    return distinct.isEmpty() ? copy.label : distinct.joinIntoString(" - ");
}

PopupMenu copiesMenu(const std::vector<const CatalogEntry*>& group, const std::function<void(String)>& choose) {
    std::vector<Copy> copies;
    for (auto* entry : group) {
        copies.push_back(describe(*entry));
    }

    PopupMenu menu;
    for (size_t i = 0; i < copies.size(); ++i) {
        const auto& copy = copies[i];
        PopupMenu::Item item(copyLabel(copies, copy, group[i]->type.uniqueId));
        item.shortcutKeyDescription = copy.detail;
        item.action = [choose, id = group[i]->type.createIdentifierString()] { choose(id); };
        menu.addItem(std::move(item));
    }
    return menu;
}

}

File inlayBundle(const File& application, const FileSearchPath& installed) {
    // Development Strata lives at daw/AmaranthDaw_artefacts/<config>/Strata.app.
    // Standalone presets can use the plug-in preset in the same workspace.
    const auto artifacts = application.getParentDirectory().getParentDirectory();
    if (artifacts.getFileName() == "AmaranthDaw_artefacts") {
        const auto preset = artifacts.getParentDirectory().getParentDirectory();
        const auto builds = preset.getParentDirectory();
        for (const auto& root : { preset, builds.getChildFile("plugin-release"), builds.getChildFile("plugin-debug") }) {
            const auto bundle = root.getChildFile("inlay/Inlay.vst3");
            if (bundle.exists()) {
                return bundle;
            }
        }
    }
    for (int i = 0; i < installed.getNumPaths(); ++i) {
        for (auto* name : { "Amaranth/Inlay.vst3", "Inlay.vst3" }) {
            const auto bundle = installed[i].getChildFile(name);
            if (bundle.exists()) {
                return bundle;
            }
        }
    }
    return {};
}

void addPluginChoices(PopupMenu& menu, const std::vector<CatalogEntry>& plugins, bool instruments,
        std::function<void(String)> choose, const File& inlay) {
    using Key = std::pair<String, String>;
    std::map<Key, std::vector<const CatalogEntry*>> groups;
    std::vector<Key> order;
    for (const auto& entry : plugins) {
        if (entry.type.isInstrument != instruments) {
            continue;
        }
        const Key key { entry.type.name, entry.type.pluginFormatName };
        auto& group = groups[key];
        if (group.empty()) {
            order.push_back(key);
        }
        group.push_back(&entry);
    }

    // Keep scanned builds in the ordinary copy picker. Only the first
    // use of an unregistered bundle needs to go through the scan worker.
    if (instruments && inlay != File() && groups.count({ "Inlay", "VST3" }) == 0) {
        PopupMenu::Item item("Inlay");
        item.shortcutKeyDescription = "VST3";
        item.action = [choose, path = inlay.getFullPathName()] { choose(path); };
        menu.addItem(std::move(item));
    }
    for (const auto& key : order) {
        const auto& group = groups.at(key);
        PopupMenu::Item item(key.first);
        item.shortcutKeyDescription = key.second;
        if (group.size() == 1) {
            item.action = [choose, id = group.front()->type.createIdentifierString()] { choose(id); };
        } else {
            item.itemID = 0;
            item.subMenu = std::make_unique<PopupMenu>(copiesMenu(group, choose));
        }
        menu.addItem(std::move(item));
    }
}

}
