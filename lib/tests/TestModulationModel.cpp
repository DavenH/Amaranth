#include <array>
#include <limits>
#include <new>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../src/App/Doc/PresetFileReader.h"
#include "../src/App/Doc/PresetJson.h"
#include "../src/Audio/CycleDsp/ModulationModel.h"
#include "Support/AllocationTracking.h"

namespace {
    using Catch::Approx;
    using TestSupport::ScopedAllocationCount;
    using Model = CycleDsp::ModulationModel;
    using Layout = CycleDsp::ModulationLayout;
    using Mapping = CycleDsp::ModulationMapping;

    Layout populatedLayout(int count = 3) {
        Layout layout;
        layout.layerCounts.fill(count);
        layout.layerCounts[3] = 0;
        return layout;
    }

    struct Delivery {
        float value {};
        int voice {};
        int output {};
        int dimension {};
        double currentCommand {};
    };

    struct RecordingSink : Model::Sink {
        void deliver(float value, int voice, int output, int dimension) override {
            if (count < (int) events.size()) {
                events[(size_t) count] = { value, voice, output, dimension,
                        model != nullptr ? model->utilityValue(commandIndex) : 0.0 };
            }
            ++count;
        }

        std::array<Delivery, 128> events {};
        int count {};
        Model* model {};
        int commandIndex {};
    };

    struct MeasuredRoute {
        Model::RouteWork work;
        size_t allocationCount {};
    };

    MeasuredRoute measureRoute(Model& model, float value, int input, int voice, Model::Sink& sink) {
        ScopedAllocationCount allocations;
        const auto work = model.route(value, input, voice, sink);
        return { work, allocations.count() };
    }

    MeasuredRoute measureUtilityCommand(Model& model, int index, double value, Model::Sink& sink) {
        ScopedAllocationCount allocations;
        const auto work = model.setUtilityValue(index, value, &sink);
        return { work, allocations.count() };
    }

    void requireDeliveries(const RecordingSink& sink, const std::vector<Mapping>& mappings,
                           int input, float value, int voice) {
        REQUIRE(sink.count <= (int) sink.events.size());
        int index = 0;
        for (const auto& mapping : mappings) {
            if (mapping.in == input) {
                REQUIRE(index < sink.count);
                const auto& event = sink.events[(size_t) index++];
                REQUIRE(event.value == value);
                REQUIRE(event.voice == voice);
                REQUIRE(event.output == mapping.out);
                REQUIRE(event.dimension == mapping.dim);
            }
        }
        REQUIRE(sink.count == index);
    }

    void requireMapping(const Model& model, int input, int output, int dimension) {
        REQUIRE(model.dimensionFor(input, output) == dimension);
        int matches = 0;
        for (const auto& mapping : model.mappings()) {
            if (mapping.out == output && mapping.dim == dimension) {
                REQUIRE(mapping.in == input);
                ++matches;
            }
        }
        REQUIRE(matches == 1);
    }

    void requireWiring(const juce::var& actual, const juce::var& expected) {
        for (const char* key : { "inputs", "outputs", "mappings" }) {
            INFO(key);
            REQUIRE(juce::JSON::toString(PresetJson::property(actual, key))
                    == juce::JSON::toString(PresetJson::property(expected, key)));
        }
    }

    juce::var stateWithUnrelatedHeaders(int count) {
        auto state = juce::JSON::parse(R"({"mappings":[
            {"in":200,"out":101,"dim":2},{"in":4,"out":100,"dim":1},
            {"in":200,"out":100,"dim":-1},{"in":200,"out":100,"dim":-1}]})");
        juce::Array<juce::var> inputs;
        juce::Array<juce::var> outputs;
        for (int index = 0; index < count; ++index) {
            inputs.add(Model::MidiController + index);
            // Duplicate loaded headers are accepted protocol data, not extra routes.
            outputs.add(Model::TimeSurfId);
        }
        state.getDynamicObject()->setProperty("inputs", juce::var(inputs));
        state.getDynamicObject()->setProperty("outputs", juce::var(outputs));
        return state;
    }

    juce::var stateWithUtilities(const Model& model, const char* json) {
        auto state = model.writeJSON();
        state.getDynamicObject()->setProperty("utilities", juce::JSON::parse(json));
        return state;
    }

    juce::var presetRoot(double version) {
        auto details = PresetJson::object();
        details->setProperty("productVersion", version);
        juce::Array<juce::var> groups;
        for (int group = 0; group < 7; ++group) {
            auto entry = PresetJson::object();
            entry->setProperty("layers", juce::var(juce::Array<juce::var> { 0, 0 }));
            groups.add(PresetJson::toVar(entry));
        }
        auto library = PresetJson::object();
        library->setProperty("groups", juce::var(groups));
        auto preset = PresetJson::object();
        preset->setProperty("details", PresetJson::toVar(details));
        preset->setProperty("meshLibrary", PresetJson::toVar(library));
        auto root = PresetJson::object();
        root->setProperty("schemaVersion", 2);
        root->setProperty("preset", PresetJson::toVar(preset));
        return PresetJson::toVar(root);
    }
}

TEST_CASE("Modulation allocation proof observes the shared scalar and array allocation hooks",
          "[modulation][routing][allocation]") {
    size_t allocationCount = 0;
    void* scalar = nullptr;
    void* array = nullptr;
    {
        ScopedAllocationCount allocations;
        scalar = ::operator new(16);
        array = ::operator new[](32);
        allocationCount = allocations.count();
    }
    ::operator delete(scalar);
    ::operator delete[](array);
    REQUIRE(allocationCount == 2);

    {
        ScopedAllocationCount allocations;
        allocationCount = allocations.count();
    }
    REQUIRE(allocationCount == 0);
}

TEST_CASE("Modulation protocol decodes aliases and validates bounds without canonicalizing IDs",
          "[modulation][protocol]") {
    auto layout = populatedLayout(1);
    const int groups[] = { Model::GroupTime, Model::GroupSpect, Model::GroupPhase,
                           Model::GroupVolume, Model::GroupPitch, Model::GroupScratch };
    for (int group : groups) {
        const int base = layout.encode(group, 0);
        for (int offset = 0; offset < layout.stride(group); ++offset) {
            const auto target = layout.decode(base + offset);
            REQUIRE(target.groupId == group);
            REQUIRE(target.layerIdx == 0);
            REQUIRE(layout.isValidOutputId(base + offset));
        }
        REQUIRE_FALSE(layout.isValidOutputId(layout.encode(group, 1)));
    }
    const int invalid[] = { Model::SetAllId, Model::TimeSurfId - 1, Model::NextId };
    for (int output : invalid) {
        REQUIRE_FALSE(layout.decode(output).isNotNull());
        REQUIRE_FALSE(layout.isValidOutputId(output));
    }
    REQUIRE(layout.decode(Model::OldPitchEnvId).groupId == Model::GroupVolume);
    REQUIRE(layout.decode(Model::HarmMagId - 1).groupId == Model::GroupTime);
    REQUIRE(layout.encode(3, 0) == -1);
    REQUIRE(layout.encode(Model::GroupTime, -1) == -1);
    REQUIRE(layout.encode(Model::GroupTime, std::numeric_limits<int>::max()) == -1);
    REQUIRE_FALSE(Layout::isValidInputId(Model::InvVelocity));
    REQUIRE_FALSE(Layout::isValidInputId(Model::MidiController - 1));
    REQUIRE(Layout::isValidInputId(Model::MidiController));
    REQUIRE(Layout::isValidInputId(Model::Utility + Model::utilityCount));
}

TEST_CASE("Modulation validates each current product layout before loading across 1 2 1 transitions",
          "[modulation][protocol][json]") {
    Model model;
    const auto state = juce::JSON::parse(R"({"inputs":[219],"outputs":[504],
        "mappings":[{"in":219,"out":504,"dim":2}]})");
    for (double version : { 1.0, 2.0, 1.0 }) {
        const auto layout = Model::layoutFromPreset(presetRoot(version));
        REQUIRE(layout.envelopeDimensions == (version >= 2.0 ? 3 : 2));
        REQUIRE(layout.layerCounts[Model::GroupScratch] == 2);
        model.setLayout(layout);
        REQUIRE(model.readJSON(state) == (version >= 2.0));
        REQUIRE(model.loadDiagnostics().invalidOutputs == (version >= 2.0 ? 0 : 1));
        REQUIRE(model.loadDiagnostics().invalidMappings == (version >= 2.0 ? 0 : 1));
    }
    REQUIRE(Model::layoutFromPreset(juce::JSON::parse(R"({"schemaVersion":2,"preset":{}})"))
            .envelopeDimensions == 2);
}

TEST_CASE("Modulation defaults share ordered wiring and preserve utilities without sticky blue policy",
          "[modulation][defaults]") {
    Model model(populatedLayout(2));
    model.setUtilityValue(0, 0.25);
    model.setUtilityValue(19, 0.75);
    REQUIRE(model.initializeDefaults(Model::Velocity));
    const juce::Array<int> expectedInputs { Model::VoiceTime, Model::Velocity, Model::KeyScale,
                                            Model::ModWheel, Model::Aftertouch };
    REQUIRE(model.inputs() == expectedInputs);
    int destination = 0;
    const int groups[] = { Model::GroupTime, Model::GroupSpect, Model::GroupPhase,
                           Model::GroupVolume, Model::GroupPitch, Model::GroupScratch };
    for (int group : groups) {
        for (int layer = 0; layer < 2; ++layer) {
            const int output = model.layout().encode(group, layer);
            REQUIRE(model.outputs()[destination++] == output);
            requireMapping(model, Model::KeyScale, output, Model::RedDim);
            requireMapping(model, Model::Velocity, output, Model::BlueDim);
            if (output < Model::VolEnvId) {
                requireMapping(model, Model::VoiceTime, output, Model::YellowDim);
            } else {
                REQUIRE(model.indexOfMapping(Model::VoiceTime, output) == -1);
            }
        }
    }
    const auto revision = model.structureRevision();
    REQUIRE_FALSE(model.initializeDefaults(Model::Velocity));
    REQUIRE(model.structureRevision() == revision);
    REQUIRE(model.utilityValues()[0] == 0.25);
    REQUIRE(model.utilityValues()[19] == 0.75);
    auto layout = model.layout();
    ++layout.layerCounts[Model::GroupScratch];
    model.setLayout(layout);
    REQUIRE(model.layerAdded(Model::GroupScratch, 2));
    requireMapping(model, Model::ModWheel, layout.encode(Model::GroupScratch, 2), Model::BlueDim);
}

TEST_CASE("Modulation load acceptance preserves duplicate None and hidden routes but filters protocol errors",
          "[modulation][json][eligibility]") {
    Model model(populatedLayout(1));
    const auto state = juce::JSON::parse(R"({"inputs":[1,3,200,200],"outputs":[101,100,100,50,999],
        "mappings":[{"in":220,"out":101,"dim":-1},{"in":200,"out":100,"dim":1},
        {"in":200,"out":100,"dim":2},{"in":1,"out":400,"dim":1},{"in":2,"out":100,"dim":0},
        {"in":3,"out":100,"dim":1},{"in":2,"out":50,"dim":1},{"in":2,"out":100,"dim":3}]})");
    REQUIRE(model.readJSON(state));
    REQUIRE(model.inputs() == (juce::Array<int> { 1, 3, 200, 200 }));
    REQUIRE(model.outputs() == (juce::Array<int> { 101, 100, 100 }));
    REQUIRE(model.mappings().size() == 5);
    REQUIRE(model.indexOfMapping(200, 100) == 1);
    REQUIRE(model.dimensionFor(200, 100) == Model::RedDim);
    REQUIRE(model.loadDiagnostics().invalidOutputs == 2);
    REQUIRE(model.loadDiagnostics().invalidMappings == 3);
    REQUIRE_FALSE(model.canEditCell(Model::Velocity, Model::TimeSurfId));
    REQUIRE_FALSE(model.cycleMapping(Model::Velocity, Model::TimeSurfId));
    REQUIRE(model.setMapping(Model::Velocity, Model::TimeSurfId, Model::NullDim));
    REQUIRE_FALSE(model.setMapping(Model::Velocity, Model::TimeSurfId, Model::YellowDim));
    REQUIRE_FALSE(model.canEditCell(Model::VoiceTime, Model::VolEnvId));
    REQUIRE(model.setMapping(Model::VoiceTime, Model::VolEnvId, Model::BlueDim));
    REQUIRE(model.setMapping(200, 100, Model::BlueDim));
    requireMapping(model, 200, 100, Model::BlueDim);
    REQUIRE(model.mappings().front() == (Mapping { 220, 101, Model::NullDim }));
}

TEST_CASE("Modulation editing resolves current IDs and replaces conflicts through the complete None cycle",
          "[modulation][editing]") {
    Model model(populatedLayout(1));
    model.initializeDefaults();
    REQUIRE(model.setMapping(Model::Velocity, Model::TimeSurfId, Model::RedDim));
    REQUIRE(model.indexOfMapping(Model::KeyScale, Model::TimeSurfId) == -1);
    requireMapping(model, Model::Velocity, Model::TimeSurfId, Model::RedDim);
    REQUIRE(model.setMapping(Model::ModWheel, Model::TimeSurfId, Model::RedDim));
    REQUIRE(model.indexOfMapping(Model::Velocity, Model::TimeSurfId) == -1);
    for (int dimension : { Model::RedDim, Model::BlueDim, Model::NullDim }) {
        REQUIRE(model.cycleMapping(Model::Velocity, Model::TimeSurfId));
        REQUIRE(model.dimensionFor(Model::Velocity, Model::TimeSurfId) == dimension);
        if (dimension != Model::NullDim) {
            requireMapping(model, Model::Velocity, Model::TimeSurfId, dimension);
        }
    }
    REQUIRE(model.indexOfMapping(Model::Velocity, Model::TimeSurfId) == -1);
    requireMapping(model, Model::KeyScale, Model::HarmMagId, Model::RedDim);
    const auto revision = model.structureRevision();
    REQUIRE_FALSE(model.setMapping(Model::Velocity, Model::TimeSurfId, Model::NullDim));
    REQUIRE_FALSE(model.cycleMapping(Model::VoiceTime, Model::TimeSurfId));
    REQUIRE_FALSE(model.cycleMapping(Model::VoiceTime, Model::VolEnvId));
    REQUIRE(model.structureRevision() == revision);
}

TEST_CASE("Modulation utility commands publish two raw updates before sink effects and save latest normalized values",
          "[modulation][utility][routing][allocation]") {
    Model model(populatedLayout(1));
    REQUIRE(model.readJSON(juce::JSON::parse(R"({"inputs":[200,219],"outputs":[100,200],
        "mappings":[{"in":200,"out":100,"dim":1},{"in":219,"out":200,"dim":2}]})")));
    RecordingSink sink;
    sink.model = &model;
    const auto revision = model.structureRevision();
    for (double value : { 0.25, 1.5 }) {
        const auto measured = measureUtilityCommand(model, 0, value, sink);
        const auto& work = measured.work;
        REQUIRE(measured.allocationCount == 0);
        REQUIRE(work.mappingsVisited == 2);
        REQUIRE(work.deliveries == 1);
        REQUIRE(work.pruned == 0);
        REQUIRE(sink.events[(size_t) (sink.count - 1)].currentCommand == value);
        REQUIRE(sink.events[(size_t) (sink.count - 1)].value == Approx(value));
        REQUIRE(sink.events[(size_t) (sink.count - 1)].voice == -1);
    }
    sink.commandIndex = 19;
    model.setUtilityValue(19, 0.75, &sink);
    model.setUtilityValue(19, -0.5, &sink);
    REQUIRE(sink.events[3].currentCommand == -0.5);
    REQUIRE(sink.events[3].value == -0.5f);
    REQUIRE(sink.events[3].output == Model::HarmMagId);
    const auto saved = PresetJson::property(model.writeJSON(), "utilities");
    REQUIRE(double(saved.getArray()->getReference(0)) == 1.0);
    REQUIRE(double(saved.getArray()->getReference(19)) == 0.0);
    REQUIRE(model.utilityValue(0) == 1.5);
    REQUIRE(model.utilityValue(19) == -0.5);
    REQUIRE(model.structureRevision() == revision);
    REQUIRE(model.setUtilityValue(Model::utilityCount, 1.0, &sink).deliveries == 0);
    REQUIRE(sink.count == 4);
}

TEST_CASE("Modulation utility codec retains prefixes objects and malformed values while missing means routed zero",
          "[modulation][utility][json]") {
    Model model(populatedLayout(1));
    model.initializeDefaults();
    model.setMapping(Model::Utility, Model::TimeSurfId, Model::RedDim);
    model.setMapping(Model::Utility + 19, Model::TimeSurfId, Model::BlueDim);
    model.setUtilityValue(1, 1.5);
    model.setUtilityValue(19, 0.75);
    RecordingSink sink;
    sink.model = &model;
    REQUIRE(model.readJSON(stateWithUtilities(model, R"([{"value":0.25},{}])"), &sink));
    REQUIRE(model.utilityValue(0) == 0.25);
    REQUIRE(model.utilityValue(1) == 1.5);
    REQUIRE(model.utilityValue(19) == 0.75);
    REQUIRE(sink.count == 1);
    REQUIRE(sink.events[0].currentCommand == 0.25);
    const auto revision = model.structureRevision();
    REQUIRE(model.readJSON(stateWithUtilities(model, "[]")));
    REQUIRE(model.readJSON(stateWithUtilities(model, "{}")));
    REQUIRE(model.utilityValue(19) == 0.75);
    auto missing = model.writeJSON();
    missing.getDynamicObject()->removeProperty("utilities");
    REQUIRE(model.readJSON(missing, &sink));
    REQUIRE(sink.count == 3);
    for (double value : model.utilityValues()) {
        REQUIRE(value == 0.0);
    }
    REQUIRE(model.structureRevision() == revision);
    auto longPrefix = model.writeJSON();
    juce::Array<juce::var> values;
    values.insertMultiple(0, 0.5, Model::utilityCount + 1);
    longPrefix.getDynamicObject()->setProperty("utilities", juce::var(values));
    REQUIRE(model.readJSON(longPrefix));
    REQUIRE(model.utilityValue(19) == 0.5);
}

TEST_CASE("Modulation malformed matrix resets precede utilities but empty header resets follow utility publication",
          "[modulation][json][defaults]") {
    Model model(populatedLayout(1));
    model.initializeDefaults();
    model.setUtilityValue(0, 0.75);
    REQUIRE_FALSE(model.readJSON(juce::JSON::parse(R"({"utilities":[0.25]})")));
    REQUIRE(model.utilityValue(0) == 0.75);
    RecordingSink sink;
    sink.model = &model;
    REQUIRE_FALSE(model.readJSON(juce::JSON::parse(R"({"inputs":[],"outputs":[100],
        "mappings":[{"in":200,"out":100,"dim":1}],"utilities":[0.25]})"), &sink));
    REQUIRE(sink.count == 1);
    REQUIRE(sink.events[0].currentCommand == 0.25);
    REQUIRE(model.utilityValue(0) == 0.25);
    requireMapping(model, Model::KeyScale, Model::TimeSurfId, Model::RedDim);
    const auto emptyMappings = juce::JSON::parse(R"({"inputs":[1],"outputs":[101],"mappings":[]})");
    REQUIRE(model.readJSON(emptyMappings));
    REQUIRE(model.mappings().empty());
    REQUIRE(model.outputs() == (juce::Array<int> { 101 }));
}

TEST_CASE("Modulation XML roundtrip retains exact order duplicates and None without reading utilities",
          "[modulation][xml]") {
    Model source(populatedLayout(1));
    REQUIRE(source.readJSON(juce::JSON::parse(R"({"inputs":[219,2,219],"outputs":[101,100],
        "mappings":[{"in":219,"out":101,"dim":-1},{"in":2,"out":100,"dim":1},
                    {"in":2,"out":100,"dim":1}]})")));
    source.setUtilityValue(0, 0.25);
    juce::XmlElement xml("Preset");
    source.writeXML(&xml);
    const auto* matrix = xml.getChildByName("ModMatrix");
    REQUIRE(matrix != nullptr);
    REQUIRE(matrix->getNumChildElements() == 3);
    REQUIRE(matrix->getChildByName("Inputs") != nullptr);
    REQUIRE(matrix->getChildByName("Outputs") != nullptr);
    REQUIRE(matrix->getChildByName("Mappings") != nullptr);
    Model target(populatedLayout(1));
    target.setUtilityValue(0, 0.625);
    target.setUtilityValue(19, 0.125);
    REQUIRE(target.readXML(&xml));
    requireWiring(target.writeJSON(), source.writeJSON());
    REQUIRE(target.utilityValue(0) == 0.625);
    REQUIRE(target.utilityValue(19) == 0.125);
    juce::XmlElement incomplete("Preset");
    incomplete.createNewChildElement("ModMatrix")->createNewChildElement("Inputs");
    REQUIRE_FALSE(target.readXML(&incomplete));
    REQUIRE(target.utilityValue(0) == 0.625);
    requireMapping(target, Model::ModWheel, Model::TimeSurfId, Model::BlueDim);
}

TEST_CASE("Modulation layer events affect exact raw IDs without reindexing later slots or hidden routes",
          "[modulation][layers]") {
    Model model(populatedLayout());
    model.initializeDefaults();
    const int middle = model.layout().encode(Model::GroupTime, 1);
    const int later = model.layout().encode(Model::GroupTime, 2);
    REQUIRE(model.layerRemoved(Model::GroupTime, 1));
    REQUIRE_FALSE(model.outputs().contains(middle));
    REQUIRE(model.outputs().contains(later));
    requireMapping(model, Model::KeyScale, later, Model::RedDim);
    REQUIRE_FALSE(model.layerRemoved(Model::GroupTime, 1));
    REQUIRE(model.layerAdded(Model::GroupTime, 1));
    REQUIRE(model.outputs().getLast() == middle);
    requireMapping(model, Model::ModWheel, middle, Model::BlueDim);
    REQUIRE_FALSE(model.layerAdded(Model::GroupTime, 1));
    REQUIRE_FALSE(model.layerAdded(Model::GroupTime, -1));
    REQUIRE_FALSE(model.layerAdded(3, 0));
    REQUIRE(model.addDestination(Model::TimeSurfId + 1));
    REQUIRE(model.layerRemoved(Model::GroupTime, 0));
    requireMapping(model, Model::KeyScale, Model::TimeSurfId + 1, Model::RedDim);
    REQUIRE(model.readJSON(juce::JSON::parse(R"({"inputs":[2],"outputs":[200],
        "mappings":[{"in":2,"out":100,"dim":1}]})")));
    const auto revision = model.structureRevision();
    REQUIRE_FALSE(model.layerRemoved(Model::GroupTime, 0));
    REQUIRE(model.structureRevision() == revision);
    requireMapping(model, Model::Velocity, Model::TimeSurfId, Model::RedDim);
}

TEST_CASE("Modulation routing scans every mapping prunes unrelated invalid routes and retains delivery order",
          "[modulation][routing][allocation]") {
    Model model(populatedLayout());
    REQUIRE(model.readJSON(juce::JSON::parse(R"({"inputs":[200],"outputs":[100,103],"mappings":[
        {"in":2,"out":103,"dim":1},{"in":200,"out":101,"dim":2},
        {"in":200,"out":100,"dim":-1},{"in":219,"out":103,"dim":2},
        {"in":200,"out":100,"dim":-1}]})")));
    auto layout = model.layout();
    layout.layerCounts[Model::GroupTime] = 1;
    model.setLayout(layout);
    const auto revision = model.structureRevision();
    RecordingSink sink;
    const auto measured = measureRoute(model, -0.75f, Model::Utility, 7, sink);
    const auto& work = measured.work;
    REQUIRE(measured.allocationCount == 0);
    REQUIRE(work.mappingsVisited == 5);
    REQUIRE(work.deliveries == 3);
    REQUIRE(work.pruned == 2);
    REQUIRE(sink.events[0].output == 101);
    REQUIRE(sink.events[1].dimension == Model::NullDim);
    REQUIRE(sink.events[2].dimension == Model::NullDim);
    for (int index = 0; index < sink.count; ++index) {
        REQUIRE(sink.events[(size_t) index].value == -0.75f);
        REQUIRE(sink.events[(size_t) index].voice == 7);
    }
    REQUIRE(model.mappings().size() == 3);
    REQUIRE(model.mappings()[0] == (Mapping { 200, 101, Model::BlueDim }));
    REQUIRE(model.mappings()[1] == model.mappings()[2]);
    REQUIRE(model.structureRevision() == revision + 1);
    REQUIRE(model.outputs().contains(103));
    REQUIRE(model.route(0.5f, Model::Utility, -1, sink).pruned == 0);
    REQUIRE(model.structureRevision() == revision + 1);
}

TEST_CASE("Modulation valid routing retains storage and fixed work when unrelated layer facts grow",
          "[modulation][routing][complexity][allocation]") {
    Model model(populatedLayout(1));
    model.initializeDefaults();
    RecordingSink sink;
    const auto expectedMappings = model.mappings();
    const auto* storage = model.mappings().data();
    const auto capacity = model.mappings().capacity();
    const auto* inputs = model.inputs().begin();
    const auto* outputs = model.outputs().begin();
    for (int unrelatedLayers : { 1, 1000000 }) {
        auto layout = model.layout();
        layout.layerCounts[Model::GroupScratch] = unrelatedLayers;
        model.setLayout(layout);
        const auto revision = model.structureRevision();
        for (float value : { 0.25f, 0.75f }) {
            sink.count = 0;
            const auto measured = measureRoute(model, value, Model::ModWheel, -1, sink);
            REQUIRE(measured.allocationCount == 0);
            REQUIRE(measured.work.mappingsVisited == 15);
            REQUIRE(measured.work.deliveries == 6);
            REQUIRE(measured.work.pruned == 0);
            requireDeliveries(sink, expectedMappings, Model::ModWheel, value, -1);
            REQUIRE(model.mappings() == expectedMappings);
            REQUIRE(model.mappings().data() == storage);
            REQUIRE(model.mappings().capacity() == capacity);
            REQUIRE(model.inputs().begin() == inputs);
            REQUIRE(model.outputs().begin() == outputs);
            REQUIRE(model.structureRevision() == revision);
        }
    }
}

TEST_CASE("Modulation valid routing and large invalid pruning retain mapping capacity and data",
          "[modulation][routing][capacity][allocation]") {
    Model model(populatedLayout(16));
    model.initializeDefaults();
    Model expected(populatedLayout(1));
    expected.initializeDefaults();
    const auto originalMappings = model.mappings();
    const auto originalInputs = model.inputs();
    const auto originalOutputs = model.outputs();
    const auto* data = model.mappings().data();
    const auto capacity = model.mappings().capacity();
    const auto* inputs = model.inputs().begin();
    const auto* outputs = model.outputs().begin();
    REQUIRE(originalMappings.size() == 240);
    REQUIRE(expected.mappings().size() == 15);
    REQUIRE(expected.mappings().size() < capacity / 2);
    RecordingSink sink;
    for (int update = 0; update < 3; ++update) {
        if (update == 1) {
            model.setLayout(expected.layout());
        }
        const auto revision = model.structureRevision();
        const auto& expectedMappings = update == 0 ? originalMappings : expected.mappings();
        const float value = update == 0 ? 0.25f : 0.75f;
        sink.count = 0;
        const auto measured = measureRoute(model, value, Model::ModWheel, -1, sink);
        REQUIRE(measured.allocationCount == 0);
        REQUIRE(measured.work.mappingsVisited == (update == 2 ? 15 : 240));
        REQUIRE(measured.work.pruned == (update == 1 ? 225 : 0));
        REQUIRE(measured.work.deliveries == (update == 0 ? 96 : 6));
        requireDeliveries(sink, expectedMappings, Model::ModWheel, value, -1);
        REQUIRE(model.mappings() == expectedMappings);
        REQUIRE(model.mappings().capacity() == capacity);
        REQUIRE(model.mappings().data() == data);
        REQUIRE(model.inputs() == originalInputs);
        REQUIRE(model.outputs() == originalOutputs);
        REQUIRE(model.inputs().begin() == inputs);
        REQUIRE(model.outputs().begin() == outputs);
        REQUIRE(model.structureRevision() == revision + (update == 1 ? 1 : 0));
    }
}

TEST_CASE("Modulation utility routing and pruning ignore enlarged unrelated header data",
          "[modulation][utility][routing][complexity][allocation]") {
    for (int headerCount : { 1, 4096 }) {
        INFO(headerCount);
        Model model(populatedLayout(1));
        REQUIRE(model.readJSON(stateWithUnrelatedHeaders(headerCount)));
        REQUIRE(model.inputs().size() == headerCount);
        REQUIRE(model.outputs().size() == headerCount);
        const auto expectedMappings = model.mappings();
        const auto expectedInputs = model.inputs();
        const auto expectedOutputs = model.outputs();
        const auto* data = model.mappings().data();
        const auto capacity = model.mappings().capacity();
        const auto* inputs = model.inputs().begin();
        const auto* outputs = model.outputs().begin();
        const auto revision = model.structureRevision();
        RecordingSink sink;
        sink.model = &model;
        for (double value : { 0.25, 0.75 }) {
            sink.count = 0;
            const auto measured = measureUtilityCommand(model, 0, value, sink);
            REQUIRE(measured.allocationCount == 0);
            REQUIRE(measured.work.mappingsVisited == 4);
            REQUIRE(measured.work.deliveries == 3);
            REQUIRE(measured.work.pruned == 0);
            requireDeliveries(sink, expectedMappings, Model::Utility, (float) value, -1);
            for (int index = 0; index < sink.count; ++index) {
                REQUIRE(sink.events[(size_t) index].currentCommand == value);
            }
            REQUIRE(model.utilityValue(0) == value);
            REQUIRE(model.mappings() == expectedMappings);
            REQUIRE(model.structureRevision() == revision);
        }
        model.setLayout(populatedLayout(0));
        const auto pruningRevision = model.structureRevision();
        for (int update = 0; update < 2; ++update) {
            sink.count = 0;
            const auto measured = measureRoute(model, 0.5f, Model::Utility, 7, sink);
            REQUIRE(measured.allocationCount == 0);
            REQUIRE(measured.work.mappingsVisited == (update == 0 ? 4 : 0));
            REQUIRE(measured.work.pruned == (update == 0 ? 4 : 0));
            REQUIRE(measured.work.deliveries == 0);
            REQUIRE(sink.count == 0);
            REQUIRE(model.mappings().empty());
            REQUIRE(model.structureRevision() == pruningRevision + 1);
        }
        REQUIRE(model.mappings().data() == data);
        REQUIRE(model.mappings().capacity() == capacity);
        REQUIRE(model.inputs() == expectedInputs);
        REQUIRE(model.outputs() == expectedOutputs);
        REQUIRE(model.inputs().begin() == inputs);
        REQUIRE(model.outputs().begin() == outputs);
        REQUIRE(model.utilityValue(0) == 0.75);
    }
}

TEST_CASE("Modulation unmatched routing and complete invalid pruning retain prepared storage",
          "[modulation][routing][capacity][allocation]") {
    Model model(populatedLayout(16));
    model.initializeDefaults();
    const auto* data = model.mappings().data();
    const auto capacity = model.mappings().capacity();
    RecordingSink sink;
    const auto revision = model.structureRevision();
    const auto unmatched = measureRoute(model, -0.5f, Model::Aftertouch, 3, sink);
    REQUIRE(unmatched.allocationCount == 0);
    REQUIRE(unmatched.work.mappingsVisited == 240);
    REQUIRE(unmatched.work.deliveries == 0);
    REQUIRE(unmatched.work.pruned == 0);
    REQUIRE(model.structureRevision() == revision);

    model.setLayout(populatedLayout(0));
    const auto pruningRevision = model.structureRevision();
    for (int update = 0; update < 2; ++update) {
        const auto measured = measureRoute(model, -0.75f, Model::Aftertouch, 3, sink);
        REQUIRE(measured.allocationCount == 0);
        REQUIRE(measured.work.mappingsVisited == (update == 0 ? 240 : 0));
        REQUIRE(measured.work.deliveries == 0);
        REQUIRE(measured.work.pruned == (update == 0 ? 240 : 0));
        REQUIRE(sink.count == 0);
        REQUIRE(model.mappings().empty());
        REQUIRE(model.mappings().data() == data);
        REQUIRE(model.mappings().capacity() == capacity);
        REQUIRE(model.structureRevision() == pruningRevision + 1);
    }
}

TEST_CASE("Modulation headless codecs preserve real decoded legacy and current preset sections",
          "[modulation][preset]") {
    for (const char* filename : { "SimpleBass.cyc", "Cello.cyc", "old/pierce.cyc" }) {
        INFO(filename);
        const auto file = juce::File(LIB_ROOT).getParentDirectory()
                .getChildFile("cycle/content/presets").getChildFile(filename);
        REQUIRE(file.existsAsFile());
        const auto root = PresetFileReader::read(file.getFullPathName(), static_cast<int>(0xc0dedbad));
        const auto section = PresetJson::property(PresetJson::property(root, "preset"), "modMatrix");
        Model model(Model::layoutFromPreset(root));
        REQUIRE(model.readJSON(section));
        REQUIRE(model.loadDiagnostics().invalidOutputs == 0);
        REQUIRE(model.loadDiagnostics().invalidMappings == 0);
        REQUIRE(juce::JSON::toString(model.writeJSON()) == juce::JSON::toString(section));
        juce::XmlElement xml("Preset");
        model.writeXML(&xml);
        Model restored(model.layout());
        REQUIRE(restored.readXML(&xml));
        requireWiring(restored.writeJSON(), section);
    }
}
