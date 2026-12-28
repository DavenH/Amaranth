#include <cmath>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Doc/DocumentDetails.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <JuceHeader.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../../Audio/ModulationService.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../UI/Panels/ModMatrixPanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Util/CycleEnums.h"

using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;

namespace {
    using Service = ModulationService;

    struct Delivery {
        float value {};
        int voice {};
        int output {};
        int dimension {};
        double command {};
    };

    struct RecordingSink : Service::Sink {
        void deliver(float value, int voice, int output, int dimension) override {
            events.push_back({ value, voice, output, dimension,
                    service != nullptr ? service->utilityValue(commandIndex) : 0.0 });
        }

        std::vector<Delivery> events;
        Service* service {};
        int commandIndex {};
    };

    struct RemovalObservation {
        int groupId;
        int originalIndex;
        int size;
        int current;
        Mesh* currentMesh;
    };

    struct RecordingRemovalListener : MeshLibrary::Listener {
        void layerRemoved(int groupId, int originalIndex) override {
            const auto& group = library->getLayerGroup(groupId);
            events.push_back({ groupId, originalIndex, group.size(), group.current, group.getCurrentMesh() });
        }

        MeshLibrary* library {};
        std::vector<RemovalObservation> events;
    };

    class HeaderChanges : private juce::TableHeaderComponent::Listener {
    public:
        explicit HeaderChanges(juce::TableHeaderComponent& header) : header(header) {
            header.addListener(this);
        }

        ~HeaderChanges() override {
            header.removeListener(this);
        }

        int structureChanges {};

    private:
        void tableColumnsChanged(juce::TableHeaderComponent*) override { ++structureChanges; }
        void tableColumnsResized(juce::TableHeaderComponent*) override {}
        void tableSortOrderChanged(juce::TableHeaderComponent*) override {}

        juce::TableHeaderComponent& header;
    };

    Service::Layout populatedLayout() {
        Service::Layout layout;
        layout.layerCounts.fill(1);
        return layout;
    }

    void requireDelivery(const Delivery& event, float value, int voice, int output, int dimension) {
        REQUIRE(event.value == value);
        REQUIRE(event.voice == voice);
        REQUIRE(event.output == output);
        REQUIRE(event.dimension == dimension);
    }

    void requireSavedUtility(const juce::var& matrix, int index, double expected) {
        const auto utilities = PresetJson::property(matrix, "utilities");
        REQUIRE(utilities.getArray() != nullptr);
        REQUIRE(utilities.getArray()->size() == Service::utilityCount);
        REQUIRE(double(utilities[index]) == expected);
    }

    void requireSameStructure(const Service::Snapshot& actual, const Service::Snapshot& expected) {
        REQUIRE(actual.revision == expected.revision);
        REQUIRE(actual.layout == expected.layout);
        REQUIRE(actual.inputs == expected.inputs);
        REQUIRE(actual.outputs == expected.outputs);
        REQUIRE(actual.mappings == expected.mappings);
    }

    bool openJsonPreset(Document& document, const juce::var& root) {
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream compressor(&compressed, 5);
            const auto text = juce::JSON::toString(root);
            const auto utf8 = text.toUTF8();
            compressor.write(utf8, utf8.sizeInBytes());
        }
        juce::MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
        return document.open(&input);
    }

    template<class Headers>
    int headerIndex(const Headers& headers, int id) {
        for (int index = 0; index < headers.size(); ++index) {
            if (headers.getReference(index).id == id) {
                return index;
            }
        }
        FAIL("Missing modulation header " << id);
        return -1;
    }

    void requireRawValue(double actual, double expected) {
        if (std::isnan(expected)) {
            REQUIRE(std::isnan(actual));
        } else {
            REQUIRE(actual == expected);
        }
    }

    template<class Trigger>
    void requireLastLayerRoutingRetained(SingletonRepo& repo, int groupId, const Trigger& trigger) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& service = repo.get<Service>("ModulationService");
        REQUIRE(library.getLayerGroup(groupId).size() == 1);
        service.initializeDefaults();
        const int output = service.layout().encode(groupId, 0);
        REQUIRE(service.setMapping(Service::Utility, output, Service::BlueDim));
        const auto before = service.snapshot();
        library.getProps(groupId, 0)->gain = 0.375f;
        trigger(CycleTour::IdBttnRemove);
        REQUIRE(library.getLayerGroup(groupId).size() == 1);
        REQUIRE(library.getProps(groupId, 0)->gain != 0.375f);
        requireSameStructure(service.snapshot(), before);
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        service.bindSink(source, source.getLock());
        REQUIRE(service.route(0.625f, Service::Utility, 0).deliveries == 1);
    }

    template<class Trigger>
    void exerciseUiLayerRemoval(SingletonRepo& repo, RecordingSink& sink, int groupId,
                                int removedIndex, const Trigger& trigger) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& service = repo.get<Service>("ModulationService");
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        service.bindSink(sink, source.getLock());
        service.initializeDefaults();
        REQUIRE(library.getLayerGroup(groupId).size() == 1);
        trigger(CycleTour::IdBttnAdd);
        REQUIRE(library.getLayerGroup(groupId).size() == 2);
        REQUIRE(service.layout().layerCounts[static_cast<size_t>(groupId)] == 2);
        const auto layout = service.layout();
        const int removedOutput = layout.encode(groupId, removedIndex);
        const int survivingOutput = layout.encode(groupId, 1 - removedIndex);
        REQUIRE(service.addInput(Service::Utility));
        REQUIRE(service.setMapping(Service::Utility, removedOutput, Service::BlueDim));
        REQUIRE(service.setMapping(Service::Utility, survivingOutput, Service::BlueDim));
        library.setCurrentIndex(groupId, removedIndex);
        REQUIRE(library.getCurrentIndex(groupId) == removedIndex);

        trigger(CycleTour::IdBttnRemove);
        REQUIRE(library.getLayerGroup(groupId).size() == 1);
        REQUIRE(service.layout().layerCounts[static_cast<size_t>(groupId)] == 1);
        const auto after = service.snapshot();
        REQUIRE_FALSE(after.outputs.contains(removedOutput));
        REQUIRE(after.outputs.contains(survivingOutput));
        REQUIRE(service.indexOfMapping(Service::Utility, removedOutput) == -1);
        REQUIRE(service.dimensionFor(Service::Utility, survivingOutput) == Service::BlueDim);
        sink.events.clear();
        const auto work = service.route(0.375f, Service::Utility, 0);
        if (removedIndex == 1) {
            REQUIRE(work.pruned == 0);
            REQUIRE(work.deliveries == 1);
            REQUIRE(sink.events.size() == 1);
            requireDelivery(sink.events[0], 0.375f, 0, survivingOutput, Service::BlueDim);
        } else {
            REQUIRE(work.pruned > 0);
            REQUIRE(work.deliveries == 0);
            REQUIRE(sink.events.empty());
            REQUIRE(service.indexOfMapping(Service::Utility, survivingOutput) == -1);
        }
        service.bindSink(source, source.getLock());
        REQUIRE(service.route(0.5f, Service::Utility, 0).deliveries == (removedIndex == 1 ? 1 : 0));
        service.bindSink(sink, source.getLock());
        requireLastLayerRoutingRetained(repo, groupId, trigger);
    }

    juce::var savedPresetRoot(Document& document) {
        juce::MemoryOutputStream saved;
        document.save(&saved);
        REQUIRE(saved.getDataSize() > Document::headerSizeBytes);
        juce::MemoryInputStream input(saved.getData(), saved.getDataSize(), false);
        input.setPosition(Document::headerSizeBytes);
        juce::GZIPDecompressorInputStream decompressor(&input, false);
        const auto root = juce::JSON::parse(decompressor.readEntireStreamAsString());
        REQUIRE(root.getDynamicObject() != nullptr);
        return root;
    }
}

TEST_CASE("Modulation service routes ordered raw deliveries and voice selection without a repository",
          "[cycle][modulation][modulation-service][routing]") {
    RecordingSink sink;
    juce::CriticalSection audioLock;
    Service service(nullptr, populatedLayout());
    service.init();
    service.bindSink(sink, audioLock);
    const auto state = juce::JSON::parse(R"({"inputs":[219,2],"outputs":[201,101],
        "mappings":[{"in":219,"out":201,"dim":2},{"in":2,"out":101,"dim":1},
                    {"in":219,"out":101,"dim":1},{"in":219,"out":201,"dim":2}],
        "utilities":[]})");
    REQUIRE(service.readJSON(state));
    REQUIRE(sink.events.empty());
    const auto structure = service.snapshot();

    for (int voice : { 4, -1 }) {
        sink.events.clear();
        const auto work = service.route(1.25f, Service::Utility + 19, voice);
        REQUIRE(work.mappingsVisited == 4);
        REQUIRE(work.deliveries == 3);
        REQUIRE(work.pruned == 0);
        REQUIRE(sink.events.size() == 3);
        requireDelivery(sink.events[0], 1.25f, voice, Service::HarmMagId + 1, Service::BlueDim);
        requireDelivery(sink.events[1], 1.25f, voice, Service::TimeSurfId + 1, Service::RedDim);
        requireDelivery(sink.events[2], 1.25f, voice, Service::HarmMagId + 1, Service::BlueDim);
    }
    requireSameStructure(service.snapshot(), structure);

    service.unbindSink();
    sink.events.clear();
    const auto before = service.feedback();
    REQUIRE(service.route(1.25f, Service::Utility + 19, 4).deliveries == 3);
    REQUIRE(sink.events.empty());
    REQUIRE(service.feedback().red.generation == before.red.generation + 1);
    REQUIRE(service.feedback().blue.generation == before.blue.generation + 2);
}

TEST_CASE("Modulation feedback generations refresh for identical values without a GUI or sink",
          "[cycle][modulation][modulation-service][feedback]") {
    Service service(nullptr, populatedLayout());
    REQUIRE(service.setMapping(Service::KeyScale, Service::TimeSurfId, Service::RedDim));
    REQUIRE(service.setMapping(Service::ModWheel, Service::HarmMagId, Service::BlueDim));

    for (int repetition = 0; repetition < 2; ++repetition) {
        const auto before = service.feedback();
        REQUIRE(service.route(0.375f, Service::KeyScale, 2).deliveries == 1);
        const auto red = service.feedback();
        REQUIRE(red.red.value == 0.375f);
        REQUIRE(red.red.generation == before.red.generation + 1);
        REQUIRE(red.blue.generation == before.blue.generation);
        REQUIRE(service.route(0.625f, Service::ModWheel).deliveries == 1);
        const auto blue = service.feedback();
        REQUIRE(blue.blue.value == 0.625f);
        REQUIRE(blue.blue.generation == before.blue.generation + 1);
        REQUIRE(blue.red.generation == red.red.generation);
    }

    const auto before = service.feedback();
    REQUIRE(service.route(0.5f, Service::Aftertouch).deliveries == 0);
    REQUIRE(service.feedback().red.generation == before.red.generation);
    REQUIRE(service.feedback().blue.generation == before.blue.generation);
    service.publishRedFeedback(0.375f);
    service.publishBlueFeedback(0.625f);
    REQUIRE(service.feedback().red.generation == before.red.generation + 1);
    REQUIRE(service.feedback().blue.generation == before.blue.generation + 1);
}

TEST_CASE("Headless utility commands publish before delivery and persist the latest unit representation",
          "[cycle][modulation][modulation-service][persistence]") {
    RecordingSink sink;
    juce::CriticalSection audioLock;
    Service service(nullptr, populatedLayout());
    sink.service = &service;
    sink.commandIndex = 19;
    service.bindSink(sink, audioLock);
    REQUIRE(service.addInput(Service::Utility + 19));
    REQUIRE(service.addDestination(Service::TimeSurfId));
    REQUIRE(service.setMapping(Service::Utility + 19, Service::TimeSurfId, Service::BlueDim));
    const auto structure = service.snapshot();

    for (const auto [command, saved] : { std::pair { -0.25, 0.0 }, std::pair { 0.875, 0.875 },
                                        std::pair { 1.25, 1.0 } }) {
        sink.events.clear();
        REQUIRE(service.setUtilityValue(19, command).deliveries == 1);
        REQUIRE(service.utilityValue(19) == command);
        REQUIRE(sink.events.size() == 1);
        requireDelivery(sink.events[0], static_cast<float>(command), -1,
                        Service::TimeSurfId, Service::BlueDim);
        REQUIRE(sink.events[0].command == command);

        requireSavedUtility(service.writeJSON(), 19, saved);
        REQUIRE(service.utilityValue(19) == command);
        requireSameStructure(service.snapshot(), structure);
    }

    service.setUtilityValue(0, 0.625);
    Service restored(nullptr, populatedLayout());
    REQUIRE(restored.readJSON(service.writeJSON()));
    REQUIRE(restored.utilityValue(0) == 0.625);
    REQUIRE(restored.utilityValue(19) == 1.0);
    REQUIRE(restored.snapshot().mappings == structure.mappings);
}

TEST_CASE("Modulation service prunes stale routes once after layer facts change",
          "[cycle][modulation][modulation-service][routing]") {
    RecordingSink sink;
    juce::CriticalSection audioLock;
    auto layout = populatedLayout();
    layout.layerCounts[Service::GroupTime] = 2;
    Service service(nullptr, layout);
    service.bindSink(sink, audioLock);
    REQUIRE(service.setMapping(Service::Utility, Service::TimeSurfId + 3, Service::RedDim));
    REQUIRE(service.setMapping(Service::Utility, Service::TimeSurfId, Service::BlueDim));
    REQUIRE(service.route(0.25f, Service::Utility, 1).deliveries == 2);
    sink.events.clear();
    layout.layerCounts[Service::GroupTime] = 1;
    REQUIRE(service.setLayout(layout));
    const auto revision = service.structureRevision();

    const auto work = service.route(0.75f, Service::Utility, 1);
    REQUIRE(work.mappingsVisited == 2);
    REQUIRE(work.pruned == 1);
    REQUIRE(work.deliveries == 1);
    REQUIRE(service.prunedMappings() == 1);
    REQUIRE(service.structureRevision() == revision + 1);
    REQUIRE(sink.events.size() == 1);
    requireDelivery(sink.events[0], 0.75f, 1, Service::TimeSurfId, Service::BlueDim);
    REQUIRE(service.indexOfMapping(Service::Utility, Service::TimeSurfId + 3) == -1);
    const auto retained = service.snapshot();
    const auto repeated = service.route(0.75f, Service::Utility, 1);
    REQUIRE(repeated.mappingsVisited == 1);
    REQUIRE(repeated.pruned == 0);
    REQUIRE(repeated.deliveries == 1);
    REQUIRE(service.prunedMappings() == 1);
    requireSameStructure(service.snapshot(), retained);
}

TEST_CASE("Document modulation validation follows current product version across 1 2 1 loads",
          "[cycle][modulation][modulation-service][preset]") {
    RecordingSink sink;
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& document = repo.get<Document>("Document");
    auto& service = repo.get<Service>("ModulationService");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    library.addLayer(LayerGroups::GroupScratch);
    REQUIRE(library.getLayerGroup(LayerGroups::GroupScratch).size() == 2);
    auto root = document.exportPresetJSON();
    auto preset = PresetJson::property(root, "preset");
    auto details = PresetJson::property(preset, "details");
    REQUIRE(PresetJson::intProperty(root, "schemaVersion") == 2);
    preset.getDynamicObject()->setProperty("modMatrix", juce::JSON::parse(R"({
        "inputs":[4],"outputs":[100,504],
        "mappings":[{"in":4,"out":100,"dim":1},{"in":4,"out":504,"dim":2}],
        "utilities":[]})"));
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    service.bindSink(sink, source.getLock());

    for (double version : { 1.0, 2.0, 1.0 }) {
        INFO("productVersion=" << version);
        details.getDynamicObject()->setProperty("productVersion", version);
        REQUIRE(openJsonPreset(document, root));
        REQUIRE(document.getDetails().getProductVersion() == version);
        REQUIRE(library.getLayerGroup(LayerGroups::GroupScratch).size() == 2);
        REQUIRE(service.envelopeDimensions() == (version == 2.0 ? 3 : 2));
        REQUIRE(service.targetFor(504).layerIdx == (version == 2.0 ? 1 : 2));
        const auto diagnostics = service.loadDiagnostics();
        REQUIRE(diagnostics.invalidOutputs == (version == 2.0 ? 0 : 1));
        REQUIRE(diagnostics.invalidMappings == (version == 2.0 ? 0 : 1));
        REQUIRE(service.snapshot().outputs.contains(504) == (version == 2.0));
        REQUIRE(service.dimensionFor(Service::KeyScale, 504)
                == (version == 2.0 ? Service::BlueDim : Service::NullDim));
        sink.events.clear();
        REQUIRE(service.route(0.375f, Service::KeyScale, 1).deliveries == (version == 2.0 ? 2 : 1));
        REQUIRE(sink.events.size() == (version == 2.0 ? 2 : 1));
        requireDelivery(sink.events[0], 0.375f, 1, Service::TimeSurfId, Service::RedDim);
        if (version == 2.0) {
            requireDelivery(sink.events[1], 0.375f, 1, 504, Service::BlueDim);
        }
    }
    service.bindSink(source, source.getLock());
}

TEST_CASE("Delayed utility displays do not own persistence or rebuild the matrix structure",
          "[cycle][modulation][modulation-service][persistence][automation]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& service = repo.get<Service>("ModulationService");
    auto& panel = repo.get<ModMatrixPanel>("ModMatrixPanel");
    auto& document = repo.get<Document>("Document");
    auto& parameters = panel.getParamGroup();
    service.initializeDefaults();
    REQUIRE(service.addInput(Service::Utility));
    REQUIRE(service.setMapping(Service::Utility, Service::TimeSurfId, Service::RedDim));
    parameters.setKnobValue(0, 0.125, false);
    panel.refreshPresentation();
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    const auto structure = service.snapshot();
    const auto mappings = panel.getMappings();
    auto* firstSlider = parameters.getKnob<juce::Slider>(0);
    auto* lastSlider = parameters.getKnob<juce::Slider>(19);
    REQUIRE(firstSlider != nullptr);
    REQUIRE(lastSlider != nullptr);
    const auto lastDisplayed = lastSlider->getValue();
    HeaderChanges headerChanges(panel.getModMatrix().getListbox().getHeader());

    parameters.setKnobValue(0, 0.625, false, true);
    parameters.setKnobValue(19, 0.375, false, true);
    REQUIRE(firstSlider->getValue() == 0.125);
    REQUIRE(lastSlider->getValue() == lastDisplayed);
    REQUIRE(service.utilityValue(0) == 0.625);
    REQUIRE(service.utilityValue(19) == 0.375);
    REQUIRE(service.setUtilityValue(0, 0.875).deliveries == 1);
    REQUIRE(firstSlider->getValue() == 0.125);
    REQUIRE(panel.getUtilityValue(0) == 0.875f);
    requireSavedUtility(panel.writeJSON(), 0, 0.875);
    const auto savedRoot = savedPresetRoot(document);
    const auto savedMatrix = PresetJson::property(PresetJson::property(savedRoot, "preset"), "modMatrix");
    requireSavedUtility(savedMatrix, 0, 0.875);
    requireSavedUtility(savedMatrix, 19, 0.375);
    requireSameStructure(service.snapshot(), structure);
    const auto feedback = service.feedback();

    panel.refreshPresentation();
    REQUIRE(firstSlider->getValue() == 0.875);
    REQUIRE(lastSlider->getValue() == 0.375);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(firstSlider->getValue() == 0.875);
    REQUIRE(lastSlider->getValue() == 0.375);
    REQUIRE(service.utilityValue(0) == 0.875);
    requireSavedUtility(panel.writeJSON(), 0, 0.875);
    requireSameStructure(service.snapshot(), structure);
    REQUIRE(panel.getMappings() == mappings);
    REQUIRE(headerChanges.structureChanges == 0);
    REQUIRE(service.feedback().red.generation == feedback.red.generation);
    REQUIRE(service.feedback().blue.generation == feedback.blue.generation);
}

TEST_CASE("Real synth modulation delivers to one voice or broadcasts without touching other coordinates",
          "[cycle][modulation][modulation-service][audio]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& service = repo.get<Service>("ModulationService");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/CalmingKeys.cyc");
    REQUIRE(preset.existsAsFile());
    REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));
    REQUIRE(library.getMesh(LayerGroups::GroupTime, 0)->hasEnoughCubesForCrossSection());
    REQUIRE(library.getMesh(LayerGroups::GroupSpect, 0)->hasEnoughCubesForCrossSection());
    auto* time = library.getProps(LayerGroups::GroupTime, 0);
    auto* spectrum = library.getProps(LayerGroups::GroupSpect, 0);
    REQUIRE(time != nullptr);
    REQUIRE(spectrum != nullptr);
    time->active = true;
    spectrum->active = true;
    source.enablementChanged();
    const int voiceCount = source.synth.getNumVoices();
    REQUIRE(voiceCount >= 2);
    REQUIRE(voiceCount <= static_cast<int>(std::size(time->pos)));
    REQUIRE(service.readJSON(juce::JSON::parse(R"({"inputs":[200],"outputs":[101],
        "mappings":[{"in":200,"out":101,"dim":1}],"utilities":[]})")));

    for (int voice = 0; voice < voiceCount; ++voice) {
        time->pos[voice].red.setValueDirect(0.125f);
        time->pos[voice].blue.setValueDirect(0.625f);
        spectrum->pos[voice].red.setValueDirect(0.875f);
    }
    auto requireVoiceTargets = [&](int selectedVoice, float selectedValue, float otherValue) {
        for (int voice = 0; voice < voiceCount; ++voice) {
            INFO("voice=" << voice);
            const float expected = voice == selectedVoice ? selectedValue : otherValue;
            REQUIRE(time->pos[voice].red.getTargetValue() == expected);
            REQUIRE(time->pos[voice].blue.getTargetValue() == 0.625f);
            REQUIRE(spectrum->pos[voice].red.getTargetValue() == 0.875f);
        }
    };

    REQUIRE(service.route(0.375f, Service::Utility, 1).deliveries == 1);
    requireVoiceTargets(1, 0.375f, 0.125f);
    REQUIRE(service.setUtilityValue(0, 0.75).deliveries == 1);
    requireVoiceTargets(-1, 0.75f, 0.75f);
    REQUIRE(service.route(0.25f, Service::Utility, 0).deliveries == 1);
    requireVoiceTargets(0, 0.25f, 0.75f);
}

TEST_CASE("Magnitude and phase UI layer removal updates routing facts without renumbering IDs",
          "[cycle][modulation][modulation-service][layers][spectrum]") {
    for (bool magnitude : { true, false }) {
        for (int removedIndex : { 0, 1 }) {
            DYNAMIC_SECTION((magnitude ? "magnitude" : "phase") << " remove index " << removedIndex) {
                RecordingSink sink;
                CycleTestHarness harness;
                auto& repo = harness.getRepo();
                ScopedPresetLoadSuppression suppression(repo);
                auto& panel = repo.get<Spectrum3D>("Spectrum3D");
                panel.modeChanged(magnitude, false);
                const int groupId = magnitude ? LayerGroups::GroupSpect : LayerGroups::GroupPhase;
                exerciseUiLayerRemoval(repo, sink, groupId, removedIndex, [&](int button) {
                    panel.triggerButton(button);
                });
            }
        }
    }
}

TEST_CASE("Time surface UI removal keeps surviving and last-layer routes coherent",
          "[cycle][modulation][modulation-service][layers][time]") {
    for (int removedIndex : { 0, 1 }) {
        DYNAMIC_SECTION("remove time index " << removedIndex) {
            RecordingSink sink;
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            ScopedPresetLoadSuppression suppression(repo);
            auto& panel = repo.get<Waveform3D>("Waveform3D");
            exerciseUiLayerRemoval(repo, sink, LayerGroups::GroupTime, removedIndex, [&](int button) {
                panel.triggerButton(button);
            });
        }
    }
}

TEST_CASE("Scratch UI removal uses the original selected index and retains its last layer routing",
          "[cycle][modulation][modulation-service][layers][scratch]") {
    for (int removedIndex : { 0, 1 }) {
        DYNAMIC_SECTION("remove scratch index " << removedIndex) {
            RecordingSink sink;
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            ScopedPresetLoadSuppression suppression(repo);
            auto& editor = repo.get<EnvelopeInter2D>("EnvelopeInter2D");
            editor.switchedEnvelope(LayerGroups::GroupScratch, false);
            exerciseUiLayerRemoval(repo, sink, LayerGroups::GroupScratch, removedIndex, [&](int button) {
                editor.triggerButton(button);
            });
        }
    }
}

TEST_CASE("Programmatic panel assignments remain weaker than interactive matrix cell locks",
          "[cycle][modulation][modulation-service][panel][assignment]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& panel = repo.get<ModMatrixPanel>("ModMatrixPanel");
    auto& service = repo.get<Service>("ModulationService");
    panel.initializeDefaults();
    const int row = headerIndex(panel.getInputs(), Service::VoiceTime);
    const int timeColumn = headerIndex(panel.getOutputs(), Service::TimeSurfId);
    const int envelopeColumn = headerIndex(panel.getOutputs(), Service::VolEnvId);
    REQUIRE(service.dimensionFor(Service::VoiceTime, Service::TimeSurfId) == Service::YellowDim);
    REQUIRE_FALSE(service.canEditCell(Service::VoiceTime, Service::TimeSurfId));
    REQUIRE_FALSE(service.canEditCell(Service::VoiceTime, Service::VolEnvId));
    const auto locked = service.snapshot();
    panel.getModMatrix().cycleDimensionMapping(row, timeColumn);
    panel.getModMatrix().cycleDimensionMapping(row, envelopeColumn);
    requireSameStructure(service.snapshot(), locked);

    panel.setMatrixCell(Service::VoiceTime, Service::TimeSurfId, Service::RedDim);
    REQUIRE(service.dimensionFor(Service::VoiceTime, Service::TimeSurfId) == Service::RedDim);
    REQUIRE(service.indexOfMapping(Service::KeyScale, Service::TimeSurfId) == -1);
    REQUIRE(service.canEditCell(Service::VoiceTime, Service::TimeSurfId));
    panel.getModMatrix().cycleDimensionMapping(row, timeColumn);
    REQUIRE(service.dimensionFor(Service::VoiceTime, Service::TimeSurfId) == Service::BlueDim);
    panel.setMatrixCell(Service::VoiceTime, Service::VolEnvId, Service::RedDim);
    REQUIRE(service.dimensionFor(Service::VoiceTime, Service::VolEnvId) == Service::RedDim);
    REQUIRE_FALSE(service.canEditCell(Service::VoiceTime, Service::VolEnvId));
    const auto assignedEnvelope = service.snapshot();
    panel.getModMatrix().cycleDimensionMapping(row, envelopeColumn);
    requireSameStructure(service.snapshot(), assignedEnvelope);
    panel.setMatrixCell(Service::VoiceTime, Service::VolEnvId, Service::BlueDim);
    REQUIRE(service.dimensionFor(Service::VoiceTime, Service::VolEnvId) == Service::BlueDim);
    panel.setMatrixCell(Service::VoiceTime, Service::VolEnvId, Service::NullDim);
    REQUIRE(service.indexOfMapping(Service::VoiceTime, Service::VolEnvId) == -1);
}

TEST_CASE("Raw utility commands have finite unit displays and saved values without changing their routing",
          "[cycle][modulation][modulation-service][panel][persistence][nonfinite]") {
    struct UtilityCase {
        const char* name;
        double raw;
        double unit;
    };
    const UtilityCase cases[] {
        { "negative", -0.5, 0.0 },
        { "zero", 0.0, 0.0 },
        { "unit", 0.375, 0.375 },
        { "one", 1.0, 1.0 },
        { "above one", 1.5, 1.0 },
        { "NaN", std::numeric_limits<double>::quiet_NaN(), 0.0 },
        { "positive infinity", std::numeric_limits<double>::infinity(), 1.0 },
        { "negative infinity", -std::numeric_limits<double>::infinity(), 0.0 }
    };
    RecordingSink sink;
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& service = repo.get<Service>("ModulationService");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& panel = repo.get<ModMatrixPanel>("ModMatrixPanel");
    auto& document = repo.get<Document>("Document");
    service.bindSink(sink, source.getLock());
    sink.service = &service;
    service.initializeDefaults();
    REQUIRE(service.addInput(Service::Utility));
    REQUIRE(service.setMapping(Service::Utility, Service::TimeSurfId, Service::BlueDim));
    panel.refreshPresentation();
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    const auto structure = service.snapshot();
    auto& parameters = panel.getParamGroup();
    auto* slider = parameters.getKnob<juce::Slider>(0);
    REQUIRE(slider != nullptr);
    HeaderChanges headerChanges(panel.getModMatrix().getListbox().getHeader());

    for (const auto& value : cases) {
        INFO("utility command=" << value.name);
        sink.events.clear();
        panel.setUtilityValue(0, static_cast<float>(value.raw));
        REQUIRE(sink.events.size() == 1);
        const auto& event = sink.events[0];
        requireRawValue(event.value, value.raw);
        requireRawValue(event.command, value.raw);
        REQUIRE(event.voice == -1);
        REQUIRE(event.output == Service::TimeSurfId);
        REQUIRE(event.dimension == Service::BlueDim);
        REQUIRE(slider->getValue() == value.unit);
        REQUIRE(parameters.getKnobValue(0) == value.unit);
        requireSavedUtility(service.writeJSON(), 0, value.unit);
        const auto savedRoot = savedPresetRoot(document);
        requireSavedUtility(PresetJson::property(PresetJson::property(savedRoot, "preset"), "modMatrix"),
                            0, value.unit);
        panel.refreshPresentation();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
        REQUIRE(slider->getValue() == value.unit);
        requireRawValue(service.utilityValue(0), value.raw);
        requireRawValue(panel.getUtilityValue(0), value.raw);
        REQUIRE(sink.events.size() == 1);
        requireSameStructure(service.snapshot(), structure);
    }
    REQUIRE(headerChanges.structureChanges == 0);
}

TEST_CASE("Mesh layer removal notifies once after erasure and never for replacement or guide repair",
          "[cycle][modulation][modulation-service][layers][listener]") {
    for (int removedIndex : { 0, 1, 2 }) {
        DYNAMIC_SECTION("original removed index " << removedIndex) {
            RecordingRemovalListener listener;
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            ScopedPresetLoadSuppression suppression(repo);
            auto& library = repo.get<MeshLibrary>("MeshLibrary");
            const int groupId = LayerGroups::GroupSpect;
            library.addLayer(groupId);
            library.addLayer(groupId);
            REQUIRE(library.getLayerGroup(groupId).size() == 3);
            library.setCurrentIndex(groupId, 2);
            listener.library = &library;
            library.addListener(&listener);

            REQUIRE_FALSE(library.removeLayerKeepingOne(groupId, removedIndex));
            REQUIRE(listener.events.size() == 1);
            const auto& first = listener.events[0];
            REQUIRE(first.groupId == groupId);
            REQUIRE(first.originalIndex == removedIndex);
            REQUIRE(first.size == 2);
            REQUIRE(first.current == 1);
            REQUIRE(first.currentMesh != nullptr);
            REQUIRE(first.currentMesh == library.getCurrentMesh(groupId));
            library.layerRemoved(LayerGroups::GroupGuideCurve, 0);
            REQUIRE(listener.events.size() == 1);

            REQUIRE_FALSE(library.removeLayerKeepingOne(groupId, 1));
            REQUIRE(listener.events.size() == 2);
            const auto& second = listener.events[1];
            REQUIRE(second.originalIndex == 1);
            REQUIRE(second.size == 1);
            REQUIRE(second.current == 0);
            REQUIRE(second.currentMesh == library.getCurrentMesh(groupId));
            library.getProps(groupId, 0)->gain = 0.375f;
            REQUIRE(library.removeLayerKeepingOne(groupId, 0));
            REQUIRE(library.getLayerGroup(groupId).size() == 1);
            REQUIRE(library.getCurrentIndex(groupId) == 0);
            REQUIRE(library.getProps(groupId, 0)->gain != 0.375f);
            library.layerRemoved(LayerGroups::GroupGuideCurve, 0);
            REQUIRE(listener.events.size() == 2);
        }
    }
}

TEST_CASE("Interactive submission rechecks cell eligibility instead of trusting the earlier menu state",
          "[cycle][modulation][modulation-service][assignment][interactive]") {
    Service service(nullptr, populatedLayout());
    auto state = juce::JSON::parse(R"({"inputs":[2],"outputs":[100],
        "mappings":[{"in":2,"out":100,"dim":1}],"utilities":[]})");
    REQUIRE(service.readJSON(state));
    REQUIRE(service.canEditCell(Service::Velocity, Service::TimeSurfId));
    auto mappings = PresetJson::property(state, "mappings");
    mappings.getArray()->getReference(0).getDynamicObject()->setProperty("dim", Service::YellowDim);
    REQUIRE(service.readJSON(state));
    REQUIRE_FALSE(service.canEditCell(Service::Velocity, Service::TimeSurfId));
    const auto locked = service.snapshot();
    REQUIRE_FALSE(service.setInteractiveMapping(Service::Velocity, Service::TimeSurfId, Service::BlueDim));
    requireSameStructure(service.snapshot(), locked);

    REQUIRE(service.setMapping(Service::Velocity, Service::TimeSurfId, Service::RedDim));
    REQUIRE(service.canEditCell(Service::Velocity, Service::TimeSurfId));
    REQUIRE(service.setInteractiveMapping(Service::Velocity, Service::TimeSurfId, Service::BlueDim));
    REQUIRE(service.dimensionFor(Service::Velocity, Service::TimeSurfId) == Service::BlueDim);
    REQUIRE(service.snapshot().mappings.size() == 1);
}
