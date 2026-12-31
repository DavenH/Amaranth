#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "Graph/PresetPresentation.h"
#include "Graph/PresetMetadataStore.h"

namespace CycleV2 {

struct PresetLibraryRecord {
    juce::File file;
    juce::String name;
    PresetPresentation presentation;
    juce::String searchText;
    juce::int64 modificationTime {};
    bool metadataReady {};
    juce::String fallbackPack;
    juce::String storedPack;
};

class PresetLibraryIndex final : private juce::Timer {
public:
    using ResultsCallback = std::function<void(
            const std::vector<PresetLibraryRecord>&,
            const std::vector<int>&)>;

    PresetLibraryIndex(
            std::vector<juce::File> directories,
            ResultsCallback resultsCallback);
    ~PresetLibraryIndex() override;

    enum class Scan { FileNames, Metadata };
    void start(Scan scan = Scan::Metadata);
    void setQuery(const juce::String& query);
    void applyPackChanges(const std::vector<PresetPackChange>& changes);
    void refreshRecord(const juce::File& file);
    uint64_t publishedGeneration() const { return published; }

private:
    class ScanJob;
    class FilterJob;

    void timerCallback() override;
    void publishScan(uint64_t generation, std::vector<PresetLibraryRecord> records);
    void publishFilter(uint64_t generation, std::vector<int> indices);
    void scheduleFilter();
    void publishUpdatedRecords();

    std::vector<juce::File> directories;
    std::vector<PresetLibraryRecord> records;
    ResultsCallback callback;
    juce::ThreadPool worker { 2 };
    juce::String pendingQuery;
    std::atomic<uint64_t> requested { 0 };
    uint64_t published {};
    bool scanComplete {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(PresetLibraryIndex)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetLibraryIndex)
};

}
