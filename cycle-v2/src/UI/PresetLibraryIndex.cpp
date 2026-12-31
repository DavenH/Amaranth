#include "UI/PresetLibraryIndex.h"

#include <algorithm>
#include <map>
#include <set>

namespace CycleV2 {

namespace {

PresetLibraryRecord skeletonRecord(
        const juce::File& file,
        const juce::String& fallbackPack) {
    PresetLibraryRecord record;
    record.file = file;
    record.name = file.getFileNameWithoutExtension();
    record.modificationTime = file.getLastModificationTime().toMilliseconds();
    record.fallbackPack = fallbackPack;
    record.presentation.pack = fallbackPack;
    record.searchText = (record.name + " " + fallbackPack).toLowerCase();
    return record;
}

void updateSearchText(PresetLibraryRecord& record) {
    auto path = juce::StringArray::fromTokens(record.storedPack, "/\\", "");
    path.removeEmptyStrings();
    record.presentation.pack = path.joinIntoString("/");
    if (record.presentation.pack.isEmpty()) {
        record.presentation.pack = record.fallbackPack;
    }

    juce::StringArray searchTerms {
            record.name,
            record.presentation.author,
            record.presentation.pack
    };
    searchTerms.addArray(record.presentation.tags);
    record.searchText = searchTerms.joinIntoString(" ").toLowerCase();
}

PresetLibraryRecord readRecord(const PresetLibraryRecord& skeleton) {
    PresetLibraryRecord record = skeleton;

    juce::var root;
    if (juce::JSON::parse(record.file.loadFileAsString(), root).wasOk()) {
        if (const auto* object = root.getDynamicObject()) {
            record.presentation = PresetPresentationCodec::readMetadataJSON(
                    object->getProperty("presetPresentation")).presentation;
            if (record.presentation.title.isNotEmpty()) {
                record.name = record.presentation.title;
            }
        }
    }
    record.storedPack = record.presentation.pack;
    updateSearchText(record);
    record.metadataReady = true;
    return record;
}

std::vector<int> matchingIndices(
        const std::vector<juce::String>& searchTexts,
        const juce::String& query) {
    std::vector<int> indices;
    const juce::String normalized = query.trim().toLowerCase();
    for (int index = 0; index < (int) searchTexts.size(); ++index) {
        if (normalized.isEmpty()
                || searchTexts[(size_t) index].contains(normalized)) {
            indices.push_back(index);
        }
    }
    return indices;
}

std::vector<juce::String> searchTextsFor(
        const std::vector<PresetLibraryRecord>& records) {
    std::vector<juce::String> searchTexts;
    searchTexts.reserve(records.size());
    for (const auto& record : records) {
        searchTexts.push_back(record.searchText);
    }
    return searchTexts;
}

bool isCheckoutFactoryDirectory(const juce::File& directory) {
    return directory.getFileName() == "presets"
            && directory.getParentDirectory().getFileName() == "content"
            && directory.getParentDirectory().getParentDirectory().getFileName()
                    == "cycle-v2";
}

std::vector<juce::File> removeCoveredDirectories(
        const std::vector<juce::File>& directories) {
    std::vector<juce::File> roots;
    roots.reserve(directories.size());
    const juce::File currentFactory = directories.empty() ? juce::File()
            : directories.front();
    for (const auto& directory : directories) {
        if (directory != currentFactory
                && isCheckoutFactoryDirectory(currentFactory)
                && isCheckoutFactoryDirectory(directory)) {
            continue;
        }
        const bool nested = std::any_of(
                directories.begin(),
                directories.end(),
                [&](const auto& candidateRoot) {
                    // A recent-file ancestor must not displace a managed preset root.
                    if (directory.getFileName().equalsIgnoreCase("presets")
                            && !candidateRoot.getFileName().equalsIgnoreCase("presets")) {
                        return false;
                    }
                    return directory != candidateRoot && directory.isAChildOf(candidateRoot);
                });
        const bool duplicate = std::any_of(
                roots.begin(),
                roots.end(),
                [&](const auto& root) {
                    return directory == root;
                });
        if (!nested && !duplicate) {
            roots.push_back(directory);
        }
    }
    return roots;
}

}

class PresetLibraryIndex::ScanJob final : public juce::ThreadPoolJob {
public:
    ScanJob(
            PresetLibraryIndex& ownerToUse,
            std::vector<juce::File> directoriesToScan,
            Scan scanToRun, uint64_t generationToPublish) :
            ThreadPoolJob("Cycle V2 preset scan")
        ,   owner(&ownerToUse)
        ,   directories(std::move(directoriesToScan))
        ,   scan(scanToRun)
        ,   generation(generationToPublish) {
    }

    JobStatus runJob() override {
        for (int directoryIndex = 0; directoryIndex < (int) directories.size(); ++directoryIndex) {
            if (shouldExit()) {
                return jobHasFinished;
            }
            const auto& root = directories[(size_t) directoryIndex];
            const bool factory = directoryIndex == 0;
            // File history can point at an arbitrary directory, including Documents.
            const bool scanPacks = factory || root.getFileName().equalsIgnoreCase("presets");
            scanDirectory(root, factory ? "Factory" : "User", {}, scanPacks);
        }
        std::sort(found.begin(), found.end(), [](const auto& left, const auto& right) {
            return left.name.compareIgnoreCase(right.name) < 0;
        });

        if (scan == Scan::FileNames) {
            publish(std::move(found));
            return jobHasFinished;
        }
        publish(found);
        for (auto& record : found) {
            if (shouldExit()) {
                return jobHasFinished;
            }
            record = readRecord(record);
        }
        publish(std::move(found));
        return jobHasFinished;
    }

private:
    void scanDirectory(const juce::File& directory, const juce::String& pack,
            const juce::String& relative, bool scanPacks) {
        using File = juce::File;
        for (const auto& file : directory.findChildFiles(File::findFiles, false, "*.cyclegraph")) {
            if (shouldExit()) {
                return;
            }
            if (seen.insert((relative + file.getFileName()).toLowerCase()).second) {
                found.push_back(skeletonRecord(file, pack));
            }
        }
        if (!scanPacks) {
            return;
        }
        for (const auto& child : directory.findChildFiles(File::findDirectories | File::ignoreHiddenFiles, false)) {
            const auto name = child.getFileName();
            if (shouldExit() || child.isSymbolicLink() || name.equalsIgnoreCase("old")
                    || name.equalsIgnoreCase("test")) {
                continue;
            }
            scanDirectory(child, pack + "/" + name, relative + name + "/", true);
        }
    }

    void publish(std::vector<PresetLibraryRecord> results) {
        const juce::WeakReference<PresetLibraryIndex> safeOwner = owner;
        juce::MessageManager::callAsync([
                safeOwner,
                generationToPublish = generation,
                recordsToPublish = std::move(results)]() mutable {
            if (safeOwner != nullptr) {
                safeOwner->publishScan(
                        generationToPublish,
                        std::move(recordsToPublish));
            }
        });
    }

    std::vector<PresetLibraryRecord> found;
    std::set<juce::String> seen;
    juce::WeakReference<PresetLibraryIndex> owner;
    std::vector<juce::File> directories;
    Scan scan;
    uint64_t generation {};
};

class PresetLibraryIndex::FilterJob final : public juce::ThreadPoolJob {
public:
    FilterJob(
            PresetLibraryIndex& ownerToUse,
            std::vector<juce::String> searchTextsToFilter,
            juce::String queryToUse,
            uint64_t generationToPublish) :
            ThreadPoolJob("Cycle V2 preset filter")
        ,   owner(&ownerToUse)
        ,   searchTexts(std::move(searchTextsToFilter))
        ,   query(std::move(queryToUse))
        ,   generation(generationToPublish) {
    }

    JobStatus runJob() override {
        auto indices = matchingIndices(searchTexts, query);
        const juce::WeakReference<PresetLibraryIndex> safeOwner = owner;
        juce::MessageManager::callAsync([
                safeOwner,
                generationToPublish = generation,
                indicesToPublish = std::move(indices)]() mutable {
            if (safeOwner != nullptr) {
                safeOwner->publishFilter(
                        generationToPublish,
                        std::move(indicesToPublish));
            }
        });
        return jobHasFinished;
    }

private:
    juce::WeakReference<PresetLibraryIndex> owner;
    std::vector<juce::String> searchTexts;
    juce::String query;
    uint64_t generation {};
};

PresetLibraryIndex::PresetLibraryIndex(
        std::vector<juce::File> directoriesToScan,
        ResultsCallback resultsCallback) :
        directories(removeCoveredDirectories(directoriesToScan))
    ,   callback(std::move(resultsCallback)) {
}

PresetLibraryIndex::~PresetLibraryIndex() {
    stopTimer();
    worker.removeAllJobs(true, 2000);
}

void PresetLibraryIndex::start(Scan scan) {
    const uint64_t generation = ++requested;
    worker.addJob(new ScanJob(*this, directories, scan, generation), true);
}

void PresetLibraryIndex::setQuery(const juce::String& query) {
    pendingQuery = query;
    ++requested;
    startTimer(70);
}

void PresetLibraryIndex::applyPackChanges(const std::vector<PresetPackChange>& changes) {
    std::map<juce::String, juce::String> packs;
    for (const auto& change : changes) {
        packs.emplace(change.file.getFullPathName(), change.after);
    }
    for (auto& record : records) {
        const auto found = packs.find(record.file.getFullPathName());
        if (found != packs.end()) {
            record.storedPack = found->second;
            updateSearchText(record);
        }
    }
    publishUpdatedRecords();
}

void PresetLibraryIndex::refreshRecord(const juce::File& file) {
    const auto found = std::find_if(records.begin(), records.end(),
            [&](const PresetLibraryRecord& record) {
                return record.file == file;
            });
    if (found == records.end()) {
        return;
    }
    *found = readRecord(*found);
    publishUpdatedRecords();
}

void PresetLibraryIndex::publishUpdatedRecords() {
    stopTimer();
    published = ++requested;
    if (callback) {
        callback(records, matchingIndices(searchTextsFor(records), pendingQuery));
    }
}

void PresetLibraryIndex::timerCallback() {
    stopTimer();
    scheduleFilter();
}

void PresetLibraryIndex::publishScan(
        uint64_t generation,
        std::vector<PresetLibraryRecord> scannedRecords) {
    records = std::move(scannedRecords);
    scanComplete = true;
    if (generation > requested.load()) {
        requested = generation;
    }
    const uint64_t currentGeneration = requested.load();
    published = currentGeneration;
    if (callback) {
        callback(records, matchingIndices(searchTextsFor(records), pendingQuery));
    }
}

void PresetLibraryIndex::publishFilter(
        uint64_t generation,
        std::vector<int> indices) {
    if (generation != requested.load() || generation <= published) {
        return;
    }
    published = generation;
    if (callback) {
        callback(records, indices);
    }
}

void PresetLibraryIndex::scheduleFilter() {
    if (!scanComplete) {
        return;
    }
    const uint64_t generation = requested.load();
    worker.addJob(new FilterJob(
            *this,
            searchTextsFor(records),
            pendingQuery,
            generation), true);
}

}
