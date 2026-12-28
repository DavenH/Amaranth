#include <cstring>

#include <App/SingletonRepo.h>

#include "ModulationService.h"
#include "SynthAudioSource.h"

static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
              "Modulation feedback requires lock-free 64-bit atomics");
static_assert(sizeof(float) == sizeof(std::uint32_t));

ModulationService::ModulationService(SingletonRepo* repo, Layout layout) :
        SingletonAccessor(repo, "ModulationService")
    ,   model(layout) {
}

ModulationService::CommandLock::CommandLock(const ModulationService& service) :
        audioLock(service.sourceLock != nullptr ? *service.sourceLock : service.standaloneLock)
    ,   modelLock(service.modelMutex) {
}

void ModulationService::init() {
    if (repo == nullptr || document != nullptr) {
        return;
    }

    document = &getObj(Document);
    meshLibrary = &getObj(MeshLibrary);
    auto& source = getObj(SynthAudioSource);
    bindSink(source, source.getLock());
    document->addListener(this);
    refreshLayout();
}

void ModulationService::bindSink(Sink& nextSink, juce::CriticalSection& audioLock) {
    const juce::ScopedLock lock(modelMutex);
    sink = &nextSink;
    sourceLock = &audioLock;
}

void ModulationService::unbindSink() {
    const juce::ScopedLock lock(modelMutex);
    sink = nullptr;
    sourceLock = nullptr;
}

void ModulationService::refreshLayoutFacts() {
    if (document == nullptr || meshLibrary == nullptr) {
        return;
    }

    auto facts = Layout::forProductVersion(document->getDetails().getProductVersion());
    for (int group : { GroupTime, GroupSpect, GroupPhase, GroupVolume, GroupPitch, GroupScratch }) {
        facts.layerCounts[static_cast<size_t>(group)] = meshLibrary->getLayerGroup(group).size();
    }
    model.setLayout(facts);
}

void ModulationService::refreshLayout() {
    const CommandLock lock(*this);
    refreshLayoutFacts();
}

bool ModulationService::setLayout(const Layout& facts) {
    const CommandLock lock(*this);
    return model.setLayout(facts);
}

std::uint64_t ModulationService::structureRevision() const {
    const juce::ScopedLock lock(modelMutex);
    return model.structureRevision();
}

ModulationService::Snapshot ModulationService::snapshot() const {
    const juce::ScopedLock lock(modelMutex);
    return { model.inputs(), model.outputs(), model.mappings(), model.layout(), model.structureRevision() };
}

ModulationService::Utilities ModulationService::utilityValues() const {
    const juce::ScopedLock lock(modelMutex);
    return model.utilityValues();
}

double ModulationService::utilityValue(int index) const {
    const juce::ScopedLock lock(modelMutex);
    return model.utilityValue(index);
}

ModulationService::Layout ModulationService::layout() const {
    const juce::ScopedLock lock(modelMutex);
    return model.layout();
}

int ModulationService::envelopeDimensions() const {
    const juce::ScopedLock lock(modelMutex);
    return model.layout().envelopeDimensions;
}

CycleDsp::ModulationTarget ModulationService::targetFor(int outputId) const {
    const juce::ScopedLock lock(modelMutex);
    return model.layout().decode(outputId);
}

MeshLibrary::GroupLayerPair ModulationService::toLayerIndex(int outputId) const {
    const auto target = targetFor(outputId);
    return { target.groupId, target.layerIdx };
}

int ModulationService::indexOfMapping(int inputId, int outputId) const {
    const juce::ScopedLock lock(modelMutex);
    return model.indexOfMapping(inputId, outputId);
}

int ModulationService::dimensionFor(int inputId, int outputId) const {
    const juce::ScopedLock lock(modelMutex);
    return model.dimensionFor(inputId, outputId);
}

bool ModulationService::canEditCell(int inputId, int outputId) const {
    const juce::ScopedLock lock(modelMutex);
    return model.canEditCell(inputId, outputId);
}

ModulationService::Model::LoadDiagnostics ModulationService::loadDiagnostics() const {
    const juce::ScopedLock lock(modelMutex);
    return model.loadDiagnostics();
}

std::uint64_t ModulationService::prunedMappings() const {
    const juce::ScopedLock lock(modelMutex);
    return prunedMappingCount;
}

bool ModulationService::initializeDefaults(int blueInput) {
    const CommandLock lock(*this);
    refreshLayoutFacts();
    return model.initializeDefaults(blueInput);
}

bool ModulationService::addInput(int inputId) {
    const CommandLock lock(*this);
    return model.addInput(inputId);
}

bool ModulationService::addDestination(int outputId) {
    const CommandLock lock(*this);
    return model.addDestination(outputId);
}

bool ModulationService::cycleMapping(int inputId, int outputId) {
    const CommandLock lock(*this);
    return model.cycleMapping(inputId, outputId);
}

bool ModulationService::setMapping(int inputId, int outputId, int dimension) {
    const CommandLock lock(*this);
    return model.setMapping(inputId, outputId, dimension);
}

bool ModulationService::setInteractiveMapping(int inputId, int outputId, int dimension) {
    const CommandLock lock(*this);
    return model.setInteractiveMapping(inputId, outputId, dimension);
}

ModulationService::RouteWork ModulationService::route(float value, int inputId, int voiceIndex) {
    const CommandLock lock(*this);
    const auto work = model.route(value, inputId, voiceIndex, *this);
    prunedMappingCount += work.pruned;
    return work;
}

ModulationService::RouteWork ModulationService::setUtilityValue(int index, double value) {
    const CommandLock lock(*this);
    const auto work = model.setUtilityValue(index, value, this);
    prunedMappingCount += work.pruned;
    return work;
}

void ModulationService::deliver(float value, int voiceIndex, int outputId, int dimension) {
    if (sink != nullptr) {
        sink->deliver(value, voiceIndex, outputId, dimension);
    }

    if (dimension == RedDim) {
        publishRedFeedback(value);
    } else if (dimension == BlueDim) {
        publishBlueFeedback(value);
    }
}

void ModulationService::publishFeedback(std::atomic<std::uint64_t>& destination, float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    auto previous = destination.load(std::memory_order_relaxed);
    std::uint64_t next;
    do {
        const auto generation = static_cast<std::uint32_t>(previous >> 32) + std::uint32_t { 1 };
        next = (std::uint64_t { generation } << 32) | bits;
    } while (!destination.compare_exchange_weak(previous, next, std::memory_order_relaxed));
}

ModulationService::FeedbackValue ModulationService::readFeedback(
        const std::atomic<std::uint64_t>& source) {
    const auto packed = source.load(std::memory_order_relaxed);
    const auto bits = static_cast<std::uint32_t>(packed);
    FeedbackValue result;
    std::memcpy(&result.value, &bits, sizeof(bits));
    result.generation = static_cast<std::uint32_t>(packed >> 32);
    return result;
}

ModulationService::Feedback ModulationService::feedback() const {
    return { readFeedback(redFeedback), readFeedback(blueFeedback) };
}

void ModulationService::publishRedFeedback(float value) {
    publishFeedback(redFeedback, value);
}

void ModulationService::publishBlueFeedback(float value) {
    publishFeedback(blueFeedback, value);
}

void ModulationService::layerAdded(int groupId, int layerIndex) {
    // MeshLibrary invokes listeners under arrayLock: never acquire the audio lock here.
    const juce::ScopedLock lock(modelMutex);
    refreshLayoutFacts();
    model.layerAdded(groupId, layerIndex);
}

void ModulationService::layerRemoved(int groupId, int layerIndex) {
    const juce::ScopedLock lock(modelMutex);
    refreshLayoutFacts();
    model.layerRemoved(groupId, layerIndex);
}

void ModulationService::layerGroupAdded(int) {
    const juce::ScopedLock lock(modelMutex);
    refreshLayoutFacts();
}

void ModulationService::documentAboutToLoad() {
}

void ModulationService::documentHasLoaded() {
    refreshLayout();
}

void ModulationService::writeXML(juce::XmlElement* element) const {
    const juce::ScopedLock lock(modelMutex);
    model.writeXML(element);
}

bool ModulationService::readXML(const juce::XmlElement* element) {
    const CommandLock lock(*this);
    refreshLayoutFacts();
    return model.readXML(element);
}

juce::var ModulationService::writeJSON() const {
    const juce::ScopedLock lock(modelMutex);
    return model.writeJSON();
}

bool ModulationService::readJSON(const juce::var& object) {
    const CommandLock lock(*this);
    refreshLayoutFacts();
    return model.readJSON(object, this);
}

void ModulationService::readMissingJSON() {
    refreshLayout();
}
