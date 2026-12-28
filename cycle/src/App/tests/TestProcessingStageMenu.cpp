#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/EnvelopeGraphicSource.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/OscillatorLayerState.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <UI/AsyncUIUpdateIntent.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/CycleTestHarness.h"
#include "../CycleEffectsDocument.h"
#include "../CycleMeshLibraryConfig.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../UI/VertexPanels/Spectrum2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VisualDsp.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

void receipt(const char* name, const juce::var& facts,
             const char* originalVariable = "CYCLE_PROCESSING_STAGE_ORIGINAL_DIR",
             const char* evidenceVariable = "CYCLE_PROCESSING_STAGE_EVIDENCE_DIR") {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable(originalVariable, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable(evidenceVariable, {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalProcessingStage " << name << " bytes=" << bytes << '\n';
}

juce::var morph(const MorphPosition& position) {
    juce::Array<juce::var> result;
    for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        result.add(juce::Array<juce::var> { position[axis].getCurrentValue(),
                position[axis].getTargetValue(), position.depthAt(axis) });
    }
    return result;
}

juce::var samples(Buffer<float> values) {
    juce::Array<juce::var> result;
    if (!values.empty()) {
        for (const int index : { 0, values.size() / 2, values.size() - 1 }) {
            result.add(juce::Array<juce::var> { index, values[index] });
        }
    }
    return result;
}

juce::var columns(const std::vector<Column>& values) {
    juce::Array<juce::var> result;
    if (!values.empty()) {
        for (const std::size_t index : { std::size_t(0), values.size() / 2, values.size() - 1 }) {
            const auto& column = values[index];
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("index", int(index));
            row->setProperty("size", column.size());
            row->setProperty("x", column.x);
            row->setProperty("key", int(column.midiKey));
            row->setProperty("samples", samples(column));
            result.add(juce::var(row.get()));
        }
    }
    return result;
}

struct Hook final : Updateable::Listener {
    Hook(juce::String name, juce::Array<juce::var>& trace) :
            name  (std::move(name))
        ,   trace (trace) {
    }
    void preUpdateHook(int type) override { trace.add(juce::Array<juce::var> { name, type }); }
    juce::String name;
    juce::Array<juce::var>& trace;
};

struct Fixture {
    Fixture() {
        CycleMeshLibraryConfig::configure(repo().get<MeshLibrary>("MeshLibrary"));
        auto& document = repo().get<Document>("Document");
        // The normal app registers Effects; the reusable test host suppresses
        // automatic Savable registration. Restore the real Cello effects too.
        document.registerSavable(&repo().get<CycleEffectsDocument>("CycleEffectsDocument"));
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo());
            REQUIRE(document.open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            settings().getGlobalSetting(AppSettings::DrawWave) = 0;
            repo().get<Waveform3D>("Waveform3D").Panel::getComponent()->setSize(320, 220);
            repo().get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(320, 220);
            repo().get<Waveform2D>("Waveform2D").Panel::getComponent()->setSize(600, 260);
            repo().get<Spectrum2D>("Spectrum2D").Panel::getComponent()->setSize(600, 260);
        }
        repo().get<Updater>("Updater").setThrottling(false, 0);
        repo().get<Spectrum3D>("Spectrum3D").modeChanged(true, true);
        // Genuine host primary switching composes Playback and its original
        // seed policy. No manual source seed or synthetic morph movement.
        auto& main = repo().get<MainPanel>("MainPanel");
        main.setPrimaryDimension(Vertex::Red, true);
        main.setPrimaryDimension(Vertex::Time, true);
        observeGraph();
        choose(0);
        trace.clear();
        watch().reset();
    }

    SingletonRepo& repo() { return harness.getRepo(); }
    Settings& settings() { return repo().get<Settings>("Settings"); }
    EditWatcher& watch() { return repo().get<EditWatcher>("EditWatcher"); }
    int stage() { return settings().getGlobalSettingValue(AppSettings::ViewStage); }
    void choose(int value) {
        repo().get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(9 + value, SynthMenuBarModel::ViewMenu);
    }
    void invoke(int id) {
        const juce::ApplicationCommandTarget::InvocationInfo command(id);
        REQUIRE(repo().get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager().invoke(command, false));
    }
    int updates(const char* name, int type = Update) const {
        int result {};
        for (const auto& call : trace) {
            result += call[0].toString() == name && int(call[1]) == type;
        }
        return result;
    }

    void observeGraph() {
        std::set<Updater::Node*> visited;
        std::set<Updateable*> observed;
        const std::function<void(Updater::Node*)> visit = [&](Updater::Node* node) {
            if (node == nullptr || !visited.insert(node).second) {
                return;
            }
            if (auto* target = node->getTarget(); target != nullptr && observed.insert(target).second) {
                hooks.push_back(std::make_unique<Hook>(target->getUpdateName(), trace));
                target->addListener(hooks.back().get());
            }
            for (const auto& nodes : { &node->getParents(), &node->getChildren(), &node->getMarkedNodes() }) {
                for (auto* child : *nodes) {
                    visit(child);
                }
            }
        };
        for (auto* head : repo().get<Updater>("Updater").getGraph().getHeadNodes()) {
            visit(head);
        }
        REQUIRE(std::any_of(hooks.begin(), hooks.end(), [](const auto& hook) { return hook->name == "mrph"; }));
    }

    juce::var rows() {
        const auto view = repo().get<SynthMenuBarModel>("SynthMenuBarModel").getMenuForIndex(SynthMenuBarModel::ViewMenu, "View");
        juce::PopupMenu::MenuItemIterator iterator(view, false);
        juce::String previous;
        juce::Array<juce::var> result;
        while (iterator.next()) {
            const auto& item = iterator.getItem();
            if (item.text != "Displayed Processing Stage") {
                previous = item.text;
                continue;
            }
            REQUIRE(previous == "Time Surface Colour");
            REQUIRE(item.isEnabled);
            REQUIRE(item.subMenu != nullptr);
            juce::PopupMenu::MenuItemIterator leaves(*item.subMenu, false);
            constexpr std::array<const char*, 4> labels {
                "1. Just wireframe", "2. After envelopes", "3. After spectral filtering", "4. After effects"
            };
            for (int index = 0; index < 4; ++index) {
                REQUIRE(leaves.next());
                const auto& leaf = leaves.getItem();
                REQUIRE(leaf.itemID == 9 + index);
                REQUIRE(leaf.text == labels[std::size_t(index)]);
                REQUIRE(leaf.isTicked == (stage() == index));
                REQUIRE(leaf.isEnabled == (index != 0 || settings().getGlobalSettingValue(AppSettings::DrawWave) == 0));
                REQUIRE_FALSE(leaf.isSeparator);
                REQUIRE(leaf.subMenu == nullptr);
                REQUIRE(leaf.commandManager == nullptr);
                REQUIRE(leaf.shortcutKeyDescription.isEmpty());
                juce::DynamicObject::Ptr row = new juce::DynamicObject();
                row->setProperty("id", leaf.itemID);
                row->setProperty("label", leaf.text);
                row->setProperty("checked", leaf.isTicked);
                row->setProperty("enabled", leaf.isEnabled);
                row->setProperty("shortcut", leaf.shortcutKeyDescription);
                result.add(juce::var(row.get()));
            }
            REQUIRE_FALSE(leaves.next());
            REQUIRE(iterator.next());
            REQUIRE(iterator.getItem().text == "Vertex Point Size");
            break;
        }
        REQUIRE(result.size() == 4);
        return result;
    }

    juce::var capture(bool requireProducts = true) {
        const juce::ScopedLock audio(repo().get<SynthAudioSource>("SynthAudioSource").getLock());
        auto& visual = repo().get<VisualDsp>("VisualDsp");
        const juce::ScopedLock calculation(visual.getCalculationLock());
        const auto& time = visual.getTimeColumns();
        const auto& frequency = visual.getFreqColumns();
        if (requireProducts) {
            REQUIRE_FALSE(time.empty());
            REQUIRE_FALSE(frequency.empty());
        }
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("rows", rows());
        result->setProperty("stage", stage());
        result->setProperty("axis", settings().getGlobalSettingValue(AppSettings::CurrentMorphAxis));
        result->setProperty("ownerMorph", morph(repo().get<MorphPanel>("MorphPanel").getMorphPosition()));
        result->setProperty("trace", trace);
        result->setProperty("timeStorage", stage() == 3 ? "postFX" : stage() == 0 ? "preEnv" : "postEnv");
        result->setProperty("frequencyStorage", stage() == 3 ? "fftPostFX" : "fftPreFX");
        result->setProperty("timeColumns", int(time.size()));
        result->setProperty("frequencyColumns", int(frequency.size()));
        result->setProperty("canonicalSampleProduct", requireProducts ? "current" : "unavailable-inactive-sources");
        if (requireProducts) {
            result->setProperty("timeFacts", columns(time));
            result->setProperty("frequencyFacts", columns(frequency));
            result->setProperty("timeArray", samples(visual.getTimeArray()));
            result->setProperty("frequencyArray", samples(visual.getFreqArray()));
        }
        // With no participating source, C1 can retain downstream column storage
        // without current samples. Counts do not certify those buffers for reads.
        const auto active = repo().get<OscillatorLayerState>("OscillatorLayerState").availability();
        result->setProperty("availability", juce::Array<juce::var> { active.time, active.magnitude, active.phase });
        const auto envelope = EnvelopeGraphicSource(repo()).preparedCurrent(
                { repo().get<SynthAudioSource>("SynthAudioSource").getVoiceLengthSeconds(), 4 });
        result->setProperty("envelopeGroup", envelope.group);
        result->setProperty("envelopeStatus", int(envelope.status));
        result->setProperty("envelopeCurves", int(envelope.snapshot.curves().size()));
        result->setProperty("envelopeWaveSize", envelope.snapshot.waveY().size());
        result->setProperty("envelopeWave", samples(envelope.snapshot.waveY()));
        result->setProperty("envelopeResolution", visual.getEnvelopeResolution());
        result->setProperty("panelSpeedEnvelope", samples(visual.getPanelSpeedEnv()));
        juce::Array<juce::var> sources;
        for (const auto* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
            auto& source = repo().get<GraphicRasterizer>(name);
            const auto raw = source.snapshotView();
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("name", name);
            row->setProperty("seed", source.getNoiseSeed());
            row->setProperty("morph", morph(source.getMorphPosition()));
            row->setProperty("intercepts", int(raw.intercepts().size()));
            row->setProperty("curves", int(raw.curves().size()));
            row->setProperty("waveSize", raw.waveY().size());
            row->setProperty("wave", samples(raw.waveY()));
            sources.add(juce::var(row.get()));
        }
        result->setProperty("sources", sources);
        result->setProperty("guidePreparations", juce::int64(repo().get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount()));
        result->setProperty("dirty", watch().getHaveEdited());
        result->setProperty("canUndo", watch().getUndoManager().canUndo());
        result->setProperty("canRedo", watch().getUndoManager().canRedo());
        result->setProperty("undo", watch().getUndoManager().getUndoDescription());
        result->setProperty("redo", watch().getUndoManager().getRedoDescription());
        result->setProperty("transactions", watch().getUndoManager().getUndoDescriptions());
        return juce::var(result.get());
    }

    // Existing public graph hooks only; no scheduling/numeric algorithm is copied.
    // Observers and trace outlive repository teardown. No GL/audio callback is run.
    juce::Array<juce::var> trace;
    std::vector<std::unique_ptr<Hook>> hooks;
    CycleTestSupport::CycleTestHarness harness;
};

juce::var detailRows(Fixture& fixture) {
    const auto menu = fixture.repo().get<SynthMenuBarModel>("SynthMenuBarModel")
            .getMenuForIndex(SynthMenuBarModel::ViewMenu, "View");
    juce::PopupMenu::MenuItemIterator items(menu, false);
    juce::String previous;
    juce::Array<juce::var> result;
    constexpr std::array<int, 3> factors { 1, 3, 5 };
    while (items.next()) {
        const auto& item = items.getItem();
        if (item.text != "Detail Reduction") {
            previous = item.text;
            continue;
        }
        REQUIRE(previous == "Vertex Point Size");
        REQUIRE(item.isEnabled);
        REQUIRE(item.subMenu != nullptr);
        juce::PopupMenu::MenuItemIterator leaves(*item.subMenu, false);
        for (int index = 0; index < 3; ++index) {
            REQUIRE(leaves.next());
            const auto& leaf = leaves.getItem();
            const int factor = factors[std::size_t(index)];
            REQUIRE(leaf.itemID == 19 + index);
            REQUIRE(leaf.text == juce::String(factor) + "x");
            REQUIRE(leaf.isEnabled);
            REQUIRE(leaf.isTicked == (fixture.settings().getGlobalSettingValue(AppSettings::ReductionFactor) == factor));
            REQUIRE_FALSE(leaf.isSeparator);
            REQUIRE(leaf.subMenu == nullptr);
            REQUIRE(leaf.commandManager == nullptr);
            REQUIRE(leaf.shortcutKeyDescription.isEmpty());
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("id", leaf.itemID);
            row->setProperty("factor", factor);
            row->setProperty("label", leaf.text);
            row->setProperty("checked", leaf.isTicked);
            row->setProperty("enabled", leaf.isEnabled);
            result.add(juce::var(row.get()));
        }
        REQUIRE_FALSE(leaves.next());
        REQUIRE(items.next());
        REQUIRE(items.getItem().text == "Sample Display");
        break;
    }
    REQUIRE(result.size() == 3);
    return result;
}

juce::var captureDetail(Fixture& fixture, bool requireProducts = true) {
    auto result = fixture.capture(requireProducts);
    auto* object = result.getDynamicObject();
    object->setProperty("detailRows", detailRows(fixture));
    object->setProperty("factor", fixture.settings().getGlobalSettingValue(AppSettings::ReductionFactor));
    object->setProperty("pan", fixture.repo().get<MorphPanel>("MorphPanel").getPanSlider()->getValue());
    juce::Array<juce::var> rawFlags;
    for (const auto* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
        rawFlags.add(fixture.repo().get<GraphicRasterizer>(name).isDetailReduced());
    }
    object->setProperty("rawDetailFlags", rawFlags);
    auto& dsp = fixture.repo().get<VisualDspUpdater>("VisualDspUpdater");
    juce::Array<juce::var> stageFlags;
    for (auto* processor : { dsp.getTimeProcessor(), dsp.getEnvProcessor(), dsp.getFFTProcessor(), dsp.getFXProcessor() }) {
        const auto* detail = dynamic_cast<DynamicDetailUpdateable*>(processor);
        REQUIRE(detail != nullptr);
        stageFlags.add(detail->isDetailReduced());
    }
    object->setProperty("stageDetailFlags", stageFlags);
    return result;
}

std::array<Rasterization::SnapshotView, 3> rawSnapshots(Fixture& fixture) {
    return { fixture.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView(),
             fixture.repo().get<SpectRasterizer>("SpectRasterizer").snapshotView(),
             fixture.repo().get<PhaseRasterizer>("PhaseRasterizer").snapshotView() };
}

void requireRetained(Fixture& fixture, const std::array<Rasterization::SnapshotView, 3>& raw,
                     const float* time, const float* frequency) {
    const auto current = rawSnapshots(fixture);
    for (std::size_t index = 0; index < current.size(); ++index) {
        REQUIRE(&current[index].intercepts() == &raw[index].intercepts());
        REQUIRE(current[index].waveX().get() == raw[index].waveX().get());
        REQUIRE(current[index].waveY().get() == raw[index].waveY().get());
    }
    auto& visual = fixture.repo().get<VisualDsp>("VisualDsp");
    REQUIRE(visual.getTimeArray().get() == time);
    REQUIRE(visual.getFreqArray().get() == frequency);
}

}

TEST_CASE("Original processing-stage menu follows actual SourceMorph traversal and retains quiet repeats and clean state",
          "[cycle][original-processing-stage-menu][stages]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    REQUIRE(MeshOperationDiagnostics::enabled());
    REQUIRE(fixture.stage() == 0);
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guides = fixture.repo().get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalProcessingStage.stages.v1");
    result->setProperty("initial", fixture.capture());
    juce::Array<juce::var> phases;
    for (const int stage : { 1, 2, 3, 3, 0 }) {
        const int previous = fixture.stage();
        fixture.trace.clear();
        fixture.choose(stage);
        REQUIRE(fixture.stage() == stage);
        REQUIRE(fixture.updates("mrph") == (previous != stage ? 1 : 0));
        if (previous == stage) {
            REQUIRE(fixture.trace.isEmpty());
        }
        REQUIRE_FALSE(fixture.watch().getHaveEdited());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canRedo());
        phases.add(fixture.capture());
    }
    result->setProperty("choices", phases);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    REQUIRE(fixture.repo().get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    juce::Array<juce::var> admission;
    fixture.trace.clear();
    // Row admission only. No sample is fabricated and no disabled item is dispatched.
    for (const int raw : { 1, 3, 0 }) {
        fixture.settings().getGlobalSetting(AppSettings::DrawWave) = raw;
        admission.add(juce::Array<juce::var> { raw, fixture.rows() });
        REQUIRE(fixture.trace.isEmpty());
    }
    result->setProperty("drawWaveAdmission", admission);
    auto& layers = fixture.repo().get<OscillatorLayerState>("OscillatorLayerState");
    for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect }) {
        for (int index = 0; index < layers.layerCount(group); ++index) {
            layers.setActive(group, index, false);
        }
        REQUIRE(layers.activeCount(group) == 0);
    }
    fixture.repo().get<SynthAudioSource>("SynthAudioSource").enablementChanged();
    // Native current-target controls visit and restore the real source layers.
    // Both hosts establish the same Playback-owned source context afterwards.
    auto& main = fixture.repo().get<MainPanel>("MainPanel");
    main.setPrimaryDimension(Vertex::Red, true);
    main.setPrimaryDimension(Vertex::Time, true);
    const auto inactive = layers.availability();
    REQUIRE_FALSE(inactive.time);
    REQUIRE_FALSE(inactive.magnitude);
    fixture.trace.clear();
    result->setProperty("inactiveBefore", fixture.capture(false));
    fixture.choose(1);
    REQUIRE(fixture.stage() == 1);
    REQUIRE(fixture.updates("mrph") == 1);
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
    REQUIRE_FALSE(fixture.watch().getUndoManager().canRedo());
    result->setProperty("inactiveAfter", fixture.capture(false));
    receipt("processing-stage-stages-v1.json", juce::var(result.get()));
}

TEST_CASE("Original processing-stage commands preserve a real Delay inverse and its pending Redo",
          "[cycle][original-processing-stage-menu][history]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    auto& group = fixture.repo().get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double initial = knob->getValue();
    group.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    REQUIRE(knob->getValue() != initial);
    knob->setValue(0.73, juce::sendNotificationSync);
    group.sliderDragEnded(knob);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == 1);
    REQUIRE(fixture.watch().getHaveEdited());
    fixture.choose(2);
    REQUIRE(fixture.watch().getHaveEdited());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == initial);
    REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
    REQUIRE(fixture.watch().getUndoManager().canRedo());
    const bool dirty = fixture.watch().getHaveEdited();
    const auto redo = fixture.watch().getUndoManager().getRedoDescription();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalProcessingStage.history.v1");
    result->setProperty("delayUndone", fixture.capture());
    juce::Array<juce::var> phases;
    for (const int stage : { 2, 3, 0 }) {
        const int previous = fixture.stage();
        fixture.trace.clear();
        fixture.choose(stage);
        REQUIRE(fixture.updates("mrph") == (previous != stage ? 1 : 0));
        REQUIRE(fixture.watch().getHaveEdited() == dirty);
        REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
        REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
        REQUIRE(knob->getValue() == initial);
        phases.add(fixture.capture());
    }
    result->setProperty("choicesDuringRedo", phases);
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(fixture.stage() == 0);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == 1);
    result->setProperty("delayRedone", fixture.capture());
    receipt("processing-stage-history-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Detail Reduction rows restore detail without preparing or editing and keep quiet repeats",
          "[cycle][original-detail-reduction][commands]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guides = fixture.repo().get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    const auto raw = rawSnapshots(fixture);
    auto& visual = fixture.repo().get<VisualDsp>("VisualDsp");
    const auto* time = visual.getTimeArray().get();
    const auto* frequency = visual.getFreqArray().get();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalDetailReduction.commands.v1");
    result->setProperty("initial", captureDetail(fixture));
    juce::Array<juce::var> phases;
    constexpr std::array<std::pair<int, int>, 4> choices {{ { 19, 1 }, { 20, 3 }, { 21, 5 }, { 21, 5 } }};
    for (const auto& choice : choices) {
        const int previous = fixture.settings().getGlobalSettingValue(AppSettings::ReductionFactor);
        fixture.trace.clear();
        fixture.repo().get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(choice.first, SynthMenuBarModel::ViewMenu);
        REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ReductionFactor) == choice.second);
        REQUIRE(fixture.updates("mrph", RestoreDetail) == (previous != choice.second ? 1 : 0));
        REQUIRE(fixture.updates("mrph") == 0);
        for (const auto& call : fixture.trace) {
            REQUIRE(int(call[1]) == RestoreDetail);
        }
        if (previous == choice.second) {
            REQUIRE(fixture.trace.isEmpty());
        }
        requireRetained(fixture, raw, time, frequency);
        REQUIRE_FALSE(fixture.watch().getHaveEdited());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canRedo());
        phases.add(captureDetail(fixture));
    }
    result->setProperty("choices", phases);
    fixture.trace.clear();
    // A restored unsupported field value is observed, never dispatched as a menu command.
    fixture.settings().getGlobalSetting(AppSettings::ReductionFactor) = 7;
    result->setProperty("unsupportedRaw", captureDetail(fixture));
    REQUIRE(fixture.trace.isEmpty());
    fixture.repo().get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(19, SynthMenuBarModel::ViewMenu);
    REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ReductionFactor) == 1);
    REQUIRE(fixture.updates("mrph", RestoreDetail) == 1);
    REQUIRE(fixture.updates("mrph") == 0);
    requireRetained(fixture, raw, time, frequency);
    result->setProperty("supportedAgain", captureDetail(fixture));
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    REQUIRE(fixture.repo().get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    receipt("detail-reduction-commands-v1.json", juce::var(result.get()),
            "CYCLE_DETAIL_REDUCTION_ORIGINAL_DIR", "CYCLE_DETAIL_REDUCTION_EVIDENCE_DIR");
}

TEST_CASE("Original Detail Reduction restores an actual held Pan gesture and preserves Delay Redo",
          "[cycle][original-detail-reduction][history][morph]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    fixture.choose(1);
    fixture.repo().get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(19, SynthMenuBarModel::ViewMenu);
    auto& group = fixture.repo().get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double initial = knob->getValue();
    group.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    group.sliderDragEnded(knob);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == 1);
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == initial);
    REQUIRE(fixture.watch().getUndoManager().canRedo());
    const auto redo = fixture.watch().getUndoManager().getRedoDescription();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalDetailReduction.morph-history.v1");
    fixture.trace.clear();
    result->setProperty("before", captureDetail(fixture));
    auto& morphPanel = fixture.repo().get<MorphPanel>("MorphPanel");
    auto* pan = morphPanel.getPanSlider();
    REQUIRE(pan != nullptr);
    morphPanel.sliderDragStarted(pan);
    morphPanel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    REQUIRE(fixture.updates("mrph", ReduceDetail) == 1);
    REQUIRE(fixture.repo().get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
    result->setProperty("dragStarted", captureDetail(fixture));
    juce::Array<juce::var> movements;
    for (const double value : { 0.21, 0.67 }) {
        fixture.trace.clear();
        pan->setValue(value, juce::sendNotificationSync);
        morphPanel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(pan->getValue() == value);
        REQUIRE(fixture.updates("mrph") == 1);
        REQUIRE(fixture.repo().get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
        movements.add(captureDetail(fixture));
    }
    result->setProperty("movements", movements);
    const auto raw = rawSnapshots(fixture);
    auto& visual = fixture.repo().get<VisualDsp>("VisualDsp");
    const auto* time = visual.getTimeArray().get();
    const auto* frequency = visual.getFreqArray().get();
    const bool dirty = fixture.watch().getHaveEdited();
    fixture.trace.clear();
    fixture.repo().get<SynthMenuBarModel>("SynthMenuBarModel").menuItemSelected(20, SynthMenuBarModel::ViewMenu);
    REQUIRE(fixture.updates("mrph", RestoreDetail) == 1);
    REQUIRE(fixture.updates("mrph") == 0);
    REQUIRE_FALSE(fixture.repo().get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
    requireRetained(fixture, raw, time, frequency);
    REQUIRE(fixture.watch().getHaveEdited() == dirty);
    REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
    result->setProperty("menuWhileHeld", captureDetail(fixture));
    fixture.trace.clear();
    morphPanel.sliderDragEnded(pan);
    morphPanel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    REQUIRE(fixture.updates("mrph", RestoreDetail) == 1);
    REQUIRE(fixture.updates("mrph") == 1);
    REQUIRE_FALSE(fixture.repo().get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
    REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
    REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
    result->setProperty("released", captureDetail(fixture));
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(fixture.settings().getGlobalSettingValue(AppSettings::ReductionFactor) == 3);
    result->setProperty("delayRedone", captureDetail(fixture));
    receipt("detail-reduction-morph-history-v1.json", juce::var(result.get()),
            "CYCLE_DETAIL_REDUCTION_ORIGINAL_DIR", "CYCLE_DETAIL_REDUCTION_EVIDENCE_DIR");
}

namespace {

template<class Tag, typename Tag::Type Member>
struct ReadMorphMember {
    friend typename Tag::Type morphMember(Tag) { return Member; }
};

struct MorphIntent {
    using Type = AsyncUIUpdateIntent AsyncUIUpdater::*;
    friend Type morphMember(MorphIntent);
};

template struct ReadMorphMember<MorphIntent, &AsyncUIUpdater::intent>;

juce::var fullSamples(Buffer<float> values) {
    juce::Array<juce::var> result;
    for (const float value : values) {
        result.add(value);
    }
    return result;
}

juce::var fullColumns(const std::vector<Column>& columns) {
    juce::Array<juce::var> result;
    for (const auto& column : columns) {
        result.add(juce::Array<juce::var> { column.x, int(column.midiKey), fullSamples(column) });
    }
    return result;
}

juce::var morphPhase(Fixture& fixture, juce::Slider& slider, const char* phase,
                     bool complete = false, bool requireProducts = true) {
    CAPTURE(phase, slider.getName(), slider.getValue(), fixture.stage());
    auto result = captureDetail(fixture, requireProducts);
    auto* object = result.getDynamicObject();
    auto& panel = fixture.repo().get<MorphPanel>("MorphPanel");
    const auto& intent = static_cast<AsyncUIUpdater&>(panel).*morphMember(MorphIntent {});
    object->setProperty("phase", phase);
    object->setProperty("slider", slider.getName());
    object->setProperty("value", slider.getValue());
    object->setProperty("requestedDetailLevel", intent.level());
    object->setProperty("requestedRefresh", intent.refreshPending());
    object->setProperty("uiPending", panel.isUpdatePending());
    if (!requireProducts) {
        object->setProperty("canonicalSampleProduct", "unavailable-unprepared-sample-callback-control");
    }
    if (complete && requireProducts) {
        const juce::ScopedLock audio(fixture.repo().get<SynthAudioSource>("SynthAudioSource").getLock());
        auto& visual = fixture.repo().get<VisualDsp>("VisualDsp");
        const juce::ScopedLock calculation(visual.getCalculationLock());
        const auto raw = fixture.repo().get<TimeRasterizer>("TimeRasterizer").snapshotView();
        object->setProperty("fullRawTimeX", fullSamples(raw.waveX()));
        object->setProperty("fullRawTimeY", fullSamples(raw.waveY()));
        object->setProperty("fullTimeColumns", fullColumns(visual.getTimeColumns()));
        object->setProperty("fullFrequencyColumns", fullColumns(visual.getFreqColumns()));
    }
    return result;
}

juce::MouseEvent morphPointer(juce::Slider& slider, int x, bool down, bool moved = false) {
    const juce::Point<float> pressed { 40.f, 9.f };
    return { juce::Desktop::getInstance().getMainMouseSource(), { float(x), 9.f },
             juce::ModifierKeys(down ? juce::ModifierKeys::leftButtonModifier : 0),
             1.f, 0.f, 0.f, 0.f, 0.f, &slider, &slider, juce::Time(1), pressed, juce::Time(1), 1, moved };
}

void morphSetup(Fixture& fixture, int stage) {
    {
        CycleTestSupport::ScopedPresetLoadSuppression suppression(fixture.repo());
        REQUIRE(fixture.repo().get<Document>("Document").open(
                juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Acidic1.cyc"));
    }
    REQUIRE(fixture.repo().get<OscillatorLayerState>("OscillatorLayerState").availability().time);
    fixture.repo().get<Waveform3D>("Waveform3D").Panel::getComponent()->setSize(64, 220);
    fixture.repo().get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 220);
    auto& main = fixture.repo().get<MainPanel>("MainPanel");
    main.setPrimaryDimension(Vertex::Red, true);
    main.setPrimaryDimension(Vertex::Time, true);
    fixture.choose(stage);
    REQUIRE(fixture.repo().get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
    fixture.trace.clear();
}

}

TEST_CASE("Original morph widgets request and deliver detail around two movements and unchanged release",
          "[cycle][original-morph-detail][morph]") {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> keys(juce::ModifierKeys::currentModifiers, {});
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalMorphDetail.v1");
    result->setProperty("preset", "Acidic1.cyc");
    result->setProperty("throttling", "disabled semantic order; default Release timing is a separate probe");
    juce::Array<juce::var> strokes;
    for (const int control : { 0, 1, 2 }) {
        CAPTURE(control);
        Fixture fixture;
        morphSetup(fixture, control == 2 ? 0 : 3);
        auto& panel = fixture.repo().get<MorphPanel>("MorphPanel");
        auto* slider = control == 0 ? panel.getMorphSlider()
                : control == 1 ? panel.getTimeSlider() : panel.getPanSlider();
        REQUIRE(slider != nullptr);
        slider->setSize(220, 18);
        const bool eligible = control != 1;
        juce::Array<juce::var> phases;
        phases.add(morphPhase(fixture, *slider, "before"));
        slider->mouseDown(morphPointer(*slider, 40, true));
        const auto& pending = static_cast<AsyncUIUpdater&>(panel).*morphMember(MorphIntent {});
        REQUIRE((pending.level() < 0) == eligible);
        phases.add(morphPhase(fixture, *slider, "down-requested"));
        panel.handleUpdateNowIfNeeded();
        REQUIRE(fixture.updates("mrph", ReduceDetail) == int(eligible));
        phases.add(morphPhase(fixture, *slider, "down-delivered"));
        double previous = slider->getValue();
        for (const int position : { 90, 170 }) {
            fixture.trace.clear();
            slider->mouseDrag(morphPointer(*slider, position, true, true));
            REQUIRE(slider->getValue() != previous);
            previous = slider->getValue();
            phases.add(morphPhase(fixture, *slider, "move-requested"));
            panel.handleUpdateNowIfNeeded();
            phases.add(morphPhase(fixture, *slider, "move-delivered"));
        }
        fixture.trace.clear();
        slider->mouseDrag(morphPointer(*slider, 170, true, true));
        REQUIRE(slider->getValue() == previous);
        phases.add(morphPhase(fixture, *slider, "same-final-position"));
        slider->mouseUp(morphPointer(*slider, 170, false, true));
        REQUIRE(slider->getValue() == previous);
        REQUIRE((pending.level() > 0) == eligible);
        phases.add(morphPhase(fixture, *slider, "up-requested"));
        panel.handleUpdateNowIfNeeded();
        REQUIRE(fixture.updates("mrph", RestoreDetail) == int(eligible));
        REQUIRE_FALSE(fixture.repo().get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
        phases.add(morphPhase(fixture, *slider, "up-delivered", true));
        juce::DynamicObject::Ptr stroke = new juce::DynamicObject();
        stroke->setProperty("control", control == 0 ? "Blue off-axis" : control == 1 ? "Time primary" : "Pan stage zero");
        stroke->setProperty("phases", phases);
        strokes.add(juce::var(stroke.get()));
    }
    result->setProperty("strokes", strokes);
    {
        Fixture fixture;
        morphSetup(fixture, 3);
        auto& panel = fixture.repo().get<MorphPanel>("MorphPanel");
        auto* slider = panel.getMorphSlider();
        juce::Array<juce::var> phases;
        // Actual listener callbacks only: sample-mode eligibility without a claim
        // about the unprepared sample pipeline or a fabricated sample resource.
        fixture.settings().getGlobalSetting(AppSettings::DrawWave) = 1;
        panel.sliderDragStarted(slider);
        panel.sliderDragEnded(slider);
        phases.add(morphPhase(fixture, *slider, "sample-callbacks-requested", false, false));
        panel.handleUpdateNowIfNeeded();
        REQUIRE(fixture.trace.isEmpty());
        phases.add(morphPhase(fixture, *slider, "sample-callbacks-delivered", false, false));
        fixture.settings().getGlobalSetting(AppSettings::DrawWave) = 0;
        fixture.trace.clear();
        panel.sliderDragStarted(slider);
        panel.sliderDragEnded(slider);
        phases.add(morphPhase(fixture, *slider, "coalesced-begin-end-requested"));
        panel.handleUpdateNowIfNeeded();
        REQUIRE(fixture.updates("mrph", ReduceDetail) == 0);
        REQUIRE(fixture.updates("mrph", RestoreDetail) == 0);
        REQUIRE(fixture.updates("mrph") == 1);
        phases.add(morphPhase(fixture, *slider, "coalesced-begin-end-delivered", true));
        result->setProperty("callbackControls", phases);
    }
    receipt("morph-detail-v1.json", juce::var(result.get()),
            "CYCLE_MORPH_DETAIL_ORIGINAL_DIR", "CYCLE_MORPH_DETAIL_EVIDENCE_DIR");
}
