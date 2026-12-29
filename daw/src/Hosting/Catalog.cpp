#include "Hosting/Catalog.h"

namespace Daw {

using namespace juce;

Catalog::Catalog(File cacheFile) :
        cache(std::move(cacheFile)) {
    formats.addDefaultFormats();
    if (auto xml = parseXML(cache)) {
        plugins.recreateFromXml(*xml);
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
            return std::make_unique<PluginDescription>(saved);
        }
    }
    return {};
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
