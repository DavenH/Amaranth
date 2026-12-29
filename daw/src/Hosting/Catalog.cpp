#include "Hosting/Catalog.h"

namespace Daw {

using namespace juce;

var PluginBuild::read(const String& path) {
    if (!File::isAbsolutePath(path) || !path.endsWithIgnoreCase(".vst3")) {
        return {};
    }
    const auto file = File(path).getChildFile("Contents/Resources/AmaranthBuild.json");
    if (!file.existsAsFile() || file.getSize() > 16384) {
        return {};
    }
    const auto build = JSON::parse(file);
    if (!build.isObject() || build["fingerprint"].toString().length() != 64
            || !build["release"].isString() || (int) build["build"] <= 0) {
        return {};
    }
    return build;
}

String PluginBuild::version(const var& build) {
    return build["release"].toString() + "." + build["build"].toString();
}

String PluginBuild::label(const var& build) {
    auto origin = (bool) build["published"] ? String("Published") : build["workspace"].toString();
    return version(build) + "   " + build["revision"].toString().substring(0, 8)
            + ((bool) build["modified"] ? "*" : "") + "   " + origin + " · "
            + build["configuration"].toString() + "   " + build["fingerprint"].toString().substring(0, 8);
}

bool PluginBuild::differs(const var& saved, const var& current) {
    return saved.isObject() && (saved["fingerprint"] != current["fingerprint"] || version(saved) != version(current));
}

// JUCE checks both class name and ID on load. An archive or scan cache
// can predate the shorter effect names, or survive a rollback.
static bool refreshEffectName(PluginDescription& type) {
    if (type.pluginFormatName != "VST3" || type.isInstrument || type.manufacturerName != "Amaranth"
            || !File::isAbsolutePath(type.fileOrIdentifier)) {
        return false;
    }
    const auto file = File(type.fileOrIdentifier).getChildFile("Contents/Resources/moduleinfo.json");
    if (!file.existsAsFile() || file.getSize() > 65536) {
        return false;
    }
    const auto module = JSON::parse(file);
    if (auto* classes = module["Classes"].getArray()) {
        for (const auto& entry : *classes) {
            if (entry["Category"] != "Audio Module Class" || entry["Vendor"] != type.manufacturerName) {
                continue;
            }
            const String name = entry["Name"];
            if (type.name == "Amaranth " + name || name == "Amaranth " + type.name) {
                type.name = name;
                type.descriptiveName = name;
                return true;
            }
        }
    }
    return false;
}

Catalog::Catalog(File cacheFile) :
        cache(std::move(cacheFile)) {
    formats.addDefaultFormats();
    if (auto xml = parseXML(cache)) {
        plugins.recreateFromXml(*xml);
        for (auto type : plugins.getTypes()) {
            if (refreshEffectName(type)) {
                plugins.removeType(type);
                plugins.addType(type);
            }
        }
    }
}

Catalog::~Catalog() {
    *active = false;
    pool.removeAllJobs(true, -1);
}

std::unique_ptr<PluginDescription> Catalog::lookup(const String& idOrPath) const {
    if (auto type = plugins.getTypeForIdentifierString(idOrPath)) {
        return type;
    }
    return plugins.getTypeForFile(idOrPath);
}

std::unique_ptr<PluginDescription> Catalog::resolve(const ValueTree& slot) const {
    const String id = slot["plugin"];
    if (auto type = plugins.getTypeForIdentifierString(id)) {
        return type;
    }
    if (auto xml = parseXML(slot["description"].toString())) {
        PluginDescription saved;
        if (saved.loadFromXml(*xml) && saved.createIdentifierString() == id) {
            refreshEffectName(saved);
            return std::make_unique<PluginDescription>(saved);
        }
    }
    return {};
}

std::vector<CatalogEntry> Catalog::choices() const {
    std::vector<CatalogEntry> entries;
    for (const auto& type : plugins.getTypes()) {
        entries.push_back({ type, PluginBuild::read(type.fileOrIdentifier) });
    }
    std::stable_partition(entries.begin(), entries.end(), [](const auto& entry) {
        return (bool) entry.build["published"];
    });
    return entries;
}

// JUCE can reuse an already loaded module after publication replaces its directory.
var Catalog::identifyLoaded(const String& path, const String& version, const var& disk) {
    const auto key = std::make_pair(path, version);
    if (version == PluginBuild::version(disk)) {
        observed[key] = disk;
        return disk;
    }
    const auto it = observed.find(key);
    return it == observed.end() ? var() : it->second;
}

void Catalog::link(ValueTree slot, const PluginDescription& type, UndoManager* undo) {
    slot.setProperty("plugin", type.createIdentifierString(), undo);
    slot.setProperty("description", type.createXml()->toString(), undo);
    slot.setProperty("name", type.name, undo);
}

void Catalog::recoverMissing(ValueTree project) const {
    for (auto track : project) {
        for (auto slot : track) {
            if (!slot.hasProperty("plugin") || slot.hasProperty("pinnedBuild")) {
                continue;
            }
            auto current = resolve(slot);
            if (!current || current->pluginFormatName != "VST3" || !File::isAbsolutePath(current->fileOrIdentifier)
                    || current->isInstrument != slot.hasType("instrument")) {
                continue;
            }
            if (File(current->fileOrIdentifier).exists()) {
                if (current->manufacturerName == "Amaranth" && current->createIdentifierString() != slot["plugin"].toString()) {
                    link(slot, *current, nullptr);
                }
                continue;
            }
            std::unique_ptr<PluginDescription> match;
            for (const auto& type : plugins.getTypes()) {
                if (canRelink(*current, type) && (bool) PluginBuild::read(type.fileOrIdentifier)["published"]) {
                    if (match) {
                        match.reset();
                        break;
                    }
                    match = std::make_unique<PluginDescription>(type);
                }
            }
            if (match) {
                link(slot, *match, nullptr);
            }
        }
    }
}

bool Catalog::canRelink(const PluginDescription& current, const PluginDescription& candidate) {
    return current.pluginFormatName == "VST3" && candidate.pluginFormatName == "VST3"
            && current.uniqueId != 0 && current.uniqueId == candidate.uniqueId
            && current.manufacturerName == candidate.manufacturerName
            && current.isInstrument == candidate.isInstrument
            && current.fileOrIdentifier != candidate.fileOrIdentifier
            && File::isAbsolutePath(candidate.fileOrIdentifier) && File(candidate.fileOrIdentifier).exists();
}

bool Catalog::scanChild(const String& identifier, const File& output) {
    AudioPluginFormatManager manager;
    manager.addDefaultFormats();
    KnownPluginList found;
    for (auto* format : manager.getFormats()) {
        if (format->fileMightContainThisPluginType(identifier)) {
            OwnedArray<PluginDescription> types;
            found.scanAndAddFile(identifier, false, types, *format);
        }
    }
    return !found.getTypes().isEmpty() && found.createXml()->writeTo(output);
}

static String scanIsolated(const String& identifier, const File& output) {
    ChildProcess child;
    const auto executable = File::getSpecialLocation(File::currentExecutableFile);
    if (!child.start(StringArray { executable.getFullPathName(), "--scan-child",
            identifier, output.getFullPathName() }, 0)) {
        return "Could not start scan worker";
    }
    const auto deadline = Time::getMillisecondCounterHiRes() + 30000;
    while (!child.waitForProcessToFinish(100)) {
        if (ThreadPoolJob::getCurrentThreadPoolJob()->shouldExit() || Time::getMillisecondCounterHiRes() > deadline) {
            child.kill();
            return "Scan interrupted or timed out";
        }
    }
    return output.existsAsFile() ? String() : "Scan failed for " + identifier;
}

struct ScanBatch {
    FileSearchPath roots;
    Array<PluginDescription> types;
    StringArray failures;
    String error;

    void probe(const String& identifier) {
        TemporaryFile file(".xml");
        const auto failure = scanIsolated(identifier, file.getFile());
        KnownPluginList found;
        if (auto xml = parseXML(file.getFile())) {
            found.recreateFromXml(*xml);
        }
        const auto descriptions = found.getTypes();
        if (descriptions.isEmpty()) {
            failures.add(identifier);
            error = failure.isEmpty() ? "No plugin found in " + identifier : failure;
        } else {
            types.addArray(descriptions);
        }
    }

    void discover(AudioPluginFormatManager& formats) {
        for (auto* format : formats.getFormats()) {
            if (format->getName() != "VST3") {
                continue;
            }
            roots = format->getDefaultLocationsToSearch();
            auto candidates = format->searchPathsForPlugins(roots, true, false);
            candidates.removeDuplicates(false);
            for (const auto& path : candidates) {
                if (ThreadPoolJob::getCurrentThreadPoolJob()->shouldExit()) {
                    return;
                }
                probe(path);
            }
            if (!types.isEmpty()) {
                error.clear();
            }
            return;
        }
        error = "VST3 hosting unavailable";
    }

    void publish(KnownPluginList& plugins) const {
        if (roots.getNumPaths() > 0) {
            for (const auto& type : plugins.getTypes()) {
                if (type.pluginFormatName == "VST3" && roots.isFileInPath(File(type.fileOrIdentifier), true)) {
                    plugins.removeType(type);
                }
            }
            const auto blacklist = plugins.getBlacklistedFiles();
            for (const auto& path : blacklist) {
                if (File::isAbsolutePath(path) && File(path).hasFileExtension("vst3")
                        && roots.isFileInPath(File(path), true)) {
                    plugins.removeFromBlacklist(path);
                }
            }
        }
        for (const auto& path : failures) {
            plugins.addToBlacklist(path);
        }
        for (const auto& type : types) {
            plugins.removeFromBlacklist(type.fileOrIdentifier);
            plugins.addType(type);
        }
    }
};

void Catalog::scan(String identifier, Completion done) {
    pool.addJob([this, alive = active, identifier, done] {
        ScanBatch batch;
        if (identifier.isEmpty()) {
            batch.discover(formats);
        } else {
            batch.probe(identifier);
        }
        MessageManager::callAsync([this, alive, done, batch = std::move(batch)] {
            if (!*alive) {
                return;
            }
            batch.publish(plugins);
            cache.getParentDirectory().createDirectory();
            const bool saved = plugins.createXml()->writeTo(cache);
            done({ batch.types.size(), batch.failures.size(), saved ? batch.error : "Could not save plugin catalog" });
        });
    });
}

}
