#pragma once

#include <atomic>
#include <cstdint>

#include <App/Doc/Document.h>
#include <App/Doc/Savable.h>
#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>
#include <Audio/CycleDsp/ModulationModel.h>

class ModulationService :
        public SingletonAccessor
    ,   public Savable
    ,   public MeshLibrary::Listener
    ,   public Document::Listener
    ,   public CycleDsp::ModulationIds
    ,   private CycleDsp::ModulationModel::Sink {
public:
    using Model = CycleDsp::ModulationModel;
    using Mapping = Model::Mapping;
    using Utilities = Model::Utilities;
    using Layout = CycleDsp::ModulationLayout;
    using Sink = Model::Sink;
    using RouteWork = Model::RouteWork;

    struct Snapshot {
        juce::Array<int> inputs;
        juce::Array<int> outputs;
        std::vector<Mapping> mappings;
        Layout layout;
        std::uint64_t revision {};
    };

    struct FeedbackValue {
        float value {};
        std::uint32_t generation {};
    };

    struct Feedback {
        FeedbackValue red;
        FeedbackValue blue;
    };

    explicit ModulationService(SingletonRepo* repo = nullptr, Layout layout = {});
    void init() override;

    // Binding changes require quiescent producers; destruction does not dereference collaborators.
    void bindSink(Sink& sink, juce::CriticalSection& audioLock);
    void unbindSink();
    void refreshLayout();
    bool setLayout(const Layout& layout);

    std::uint64_t structureRevision() const;
    // Non-realtime structure copy; utility and feedback reads never copy the routing arrays.
    Snapshot snapshot() const;
    Utilities utilityValues() const;
    double utilityValue(int index) const;
    Layout layout() const;
    int envelopeDimensions() const;
    CycleDsp::ModulationTarget targetFor(int outputId) const;
    MeshLibrary::GroupLayerPair toLayerIndex(int outputId) const;
    int indexOfMapping(int inputId, int outputId) const;
    int dimensionFor(int inputId, int outputId) const;
    bool canEditCell(int inputId, int outputId) const;
    Model::LoadDiagnostics loadDiagnostics() const;
    std::uint64_t prunedMappings() const;

    bool initializeDefaults(int blueInput = ModWheel);
    bool addInput(int inputId);
    bool addDestination(int outputId);
    bool cycleMapping(int inputId, int outputId);
    bool setMapping(int inputId, int outputId, int dimension);
    bool setInteractiveMapping(int inputId, int outputId, int dimension);
    RouteWork route(float value, int inputId, int voiceIndex = -1);
    RouteWork setUtilityValue(int index, double value);

    Feedback feedback() const;
    void publishRedFeedback(float value);
    void publishBlueFeedback(float value);

    void layerAdded(int groupId, int layerIndex) override;
    void layerRemoved(int groupId, int layerIndex) override;
    void layerGroupAdded(int groupId) override;
    void documentAboutToLoad() override;
    void documentHasLoaded() override;

    void writeXML(juce::XmlElement* element) const override;
    bool readXML(const juce::XmlElement* element) override;
    juce::var writeJSON() const override;
    bool readJSON(const juce::var& object) override;
    void readMissingJSON() override;

private:
    class CommandLock {
    public:
        explicit CommandLock(const ModulationService& service);

    private:
        juce::ScopedLock audioLock;
        juce::ScopedLock modelLock;
    };

    // Requires stable lifecycle facts and modelMutex; reads counts without taking MeshLibrary's lock.
    void refreshLayoutFacts();
    void deliver(float value, int voiceIndex, int outputId, int dimension) override;
    static void publishFeedback(std::atomic<std::uint64_t>& destination, float value);
    static FeedbackValue readFeedback(const std::atomic<std::uint64_t>& source);

    mutable juce::CriticalSection standaloneLock;
    mutable juce::CriticalSection modelMutex;
    Model model;
    std::uint64_t prunedMappingCount {};
    std::atomic<std::uint64_t> redFeedback { 0 };
    std::atomic<std::uint64_t> blueFeedback { 0 };

    Sink* sink {};
    juce::CriticalSection* sourceLock {};
    Document* document {};
    MeshLibrary* meshLibrary {};
};
