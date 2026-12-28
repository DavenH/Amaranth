#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>
#include <functional>
#include <thread>
#include <utility>
#include <vector>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>

#include "JuceHeader.h"
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../GuideCurveGraphicSource.h"
#include "../GuideMeshChooserSession.h"
#include "../MeshPresetCatalog.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../Util/CycleEnums.h"

using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;
using juce::Array;
using juce::File;
using juce::JSON;
using juce::ScopedLock;
using juce::String;
using juce::var;

namespace {
    var guideProofSamples(Buffer<float> samples) {
        Array<var> values;
        values.ensureStorageAllocated(samples.size());
        for (int index = 0; index < samples.size(); ++index) {
            REQUIRE(std::isfinite(samples[index]));
            values.add(double(samples[index]));
        }
        return var(values);
    }

    var captureGuideProofSlots(GuideCurveRuntime& runtime, MeshLibrary& library,
                              const GuideCurveProvider::NoiseContext& context) {
        const GuideCurveProvider::ScopedAccess access(&runtime);
        const var parameters = PresetJson::property(runtime.writeJSON(), "guides");
        REQUIRE(parameters.getArray() != nullptr);
        constexpr int densities[] { 6, 2, 78, 5, 3, 2, 2, 2, 11, 4 };
        REQUIRE(runtime.size() == 10);
        REQUIRE(parameters.getArray()->size() == runtime.size());
        Array<var> slots;
        for (int slot = 0; slot < runtime.size(); ++slot) {
            INFO("guide slot=" << slot);
            auto entry = PresetJson::object();
            const var props = parameters.getArray()->getReference(slot);
            for (const char* key : { "noiseLevel", "offsetLevel", "phaseLevel" }) {
                REQUIRE(std::isfinite(PresetJson::doubleProperty(props, key)));
            }
            REQUIRE(runtime.getTableDensity(slot) == densities[slot]);
            REQUIRE(runtime.getTableDensity(slot)
                    == library.getLayer(LayerGroups::GroupGuideCurve, slot).mesh->getNumVerts());
            entry->setProperty("slot", slot);
            entry->setProperty("parameters", props);
            entry->setProperty("density", runtime.getTableDensity(slot));
            REQUIRE(runtime.getTable(slot).size() == 8192);
            entry->setProperty("table", guideProofSamples(runtime.getTable(slot)));
            Array<var> scalarSamples;
            for (float progress : { 0.f, 0.25f, 0.5f, 0.9f, 1.f }) {
                const float value = runtime.getTableValue(slot, progress, context);
                REQUIRE(std::isfinite(value));
                scalarSamples.add(var(Array<var> { double(progress), double(value) }));
            }
            entry->setProperty("scalarSamples", var(scalarSamples));
            for (int size : { 64, 256 }) {
                std::vector<float> samples((size_t) size);
                Buffer<float> buffer(samples.data(), size);
                runtime.sampleDownAddNoise(slot, buffer, context);
                entry->setProperty("block" + String(size), guideProofSamples(buffer));
            }
            slots.add(PresetJson::toVar(entry));
        }
        return var(slots);
    }

    var captureGuideProofIntercepts(const std::vector<Intercept>& intercepts) {
        REQUIRE_FALSE(intercepts.empty());
        Array<var> values;
        for (const auto& intercept : intercepts) {
            REQUIRE(std::isfinite(intercept.x));
            REQUIRE(std::isfinite(intercept.y));
            REQUIRE(std::isfinite(intercept.adjustedX));
            REQUIRE(std::isfinite(intercept.shp));
            auto value = PresetJson::object();
            value->setProperty("x", double(intercept.x));
            value->setProperty("y", double(intercept.y));
            value->setProperty("adjustedX", double(intercept.adjustedX));
            value->setProperty("sharpness", double(intercept.shp));
            value->setProperty("padBefore", intercept.padBefore);
            value->setProperty("padAfter", intercept.padAfter);
            value->setProperty("isWrapped", intercept.isWrapped);
            values.add(PresetJson::toVar(value));
        }
        return var(values);
    }

    var captureGuideProofRender(Mesh& mesh, GuideCurveProvider* provider, float red) {
        Rasterization::RasterizationRequest request;
        request.dims = Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
        request.morph = MorphPosition(0.5f, red, 0.5f);
        request.scalingMode = Rasterization::PointScalingMode::Unipolar;
        request.cyclic = true;
        request.noiseSeed = -1;
        // A fresh core keeps its default zero offset arrays; no visualization seed derivation.
        Rasterization::TrilinearMeshRasterizer rasterizer;
        rasterizer.setGuideCurveProvider(provider);
        const auto& result = rasterizer.renderWaveform({ mesh, request, 0.f });
        REQUIRE(result.sampleable);
        REQUIRE_FALSE(result.waveform.waveX.empty());
        REQUIRE(result.waveform.waveX.size() == result.waveform.waveY.size());
        auto render = PresetJson::object();
        render->setProperty("waveformX", guideProofSamples(result.waveform.waveX));
        render->setProperty("waveformY", guideProofSamples(result.waveform.waveY));
        render->setProperty("intercepts", captureGuideProofIntercepts(result.intercepts));
        return PresetJson::toVar(render);
    }

    bool guideProofWaveformChanged(const var& first, const var& second) {
        bool changed = false;
        for (const char* key : { "waveformX", "waveformY" }) {
            const var firstValues = PresetJson::property(first, key);
            const var secondValues = PresetJson::property(second, key);
            REQUIRE(firstValues.getArray() != nullptr);
            REQUIRE(secondValues.getArray() != nullptr);
            changed |= *firstValues.getArray() != *secondValues.getArray();
        }
        return changed;
    }

    var captureGuideProofRenders(MeshLibrary& library, GuideCurveRuntime& runtime) {
        Array<var> renders;
        for (int group : { LayerGroups::GroupTime, LayerGroups::GroupPhase }) {
            Mesh* mesh = library.getCurrentMesh(group);
            REQUIRE(mesh != nullptr);
            REQUIRE(mesh->hasEnoughCubesForCrossSection());
            var lowRed;
            for (float red : { 0.25f, 0.75f }) {
                INFO("group=" << group << " red=" << red);
                const var guided = captureGuideProofRender(*mesh, &runtime, red);
                const var unguided = captureGuideProofRender(*mesh, nullptr, red);
                REQUIRE(guideProofWaveformChanged(guided, unguided));
                if (red == 0.25f) {
                    lowRed = guided;
                } else if (group == LayerGroups::GroupPhase) {
                    REQUIRE(guideProofWaveformChanged(lowRed, guided));
                }
                auto entry = PresetJson::object();
                entry->setProperty("group", group);
                entry->setProperty("morph", var(Array<var> { 0.5, double(red), 0.5 }));
                entry->setProperty("guided", guided);
                entry->setProperty("unguided", unguided);
                renders.add(PresetJson::toVar(entry));
            }
        }
        return var(renders);
    }

    void writeGuideProofIfRequested(const var& proof) {
        const char* path = std::getenv("AMARANTH_GUIDE_PROOF");
        if (path != nullptr && path[0] != '\0') {
            INFO("guide proof output=" << path);
            REQUIRE(File(String::fromUTF8(path)).replaceWithText(JSON::toString(proof)));
        }
    }
}

TEST_CASE("Cello legacy guide resources preserve prepared sampling and guided waveforms",
          "[cycle][guide-resource-proof]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    const File preset(String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");
    REQUIRE(preset.existsAsFile());
    ScopedPresetLoadSuppression suppressPresetUpdates(repo);
    REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));
    for (auto& layer : library.getLayerGroup(LayerGroups::GroupGuideCurve).layers) {
        REQUIRE(layer.mesh != nullptr);
    }
    panel.rasterizeAllTables();

    GuideCurveProvider::NoiseContext context;
    context.noiseSeed = 81;
    context.vertOffset = 23;
    context.phaseOffset = 711;
    auto noiseContext = PresetJson::object();
    noiseContext->setProperty("noiseSeed", context.noiseSeed);
    noiseContext->setProperty("vertOffset", int(context.vertOffset));
    noiseContext->setProperty("phaseOffset", int(context.phaseOffset));
    auto proof = PresetJson::object();
    proof->setProperty("fixture", "Cello.cyc");
    proof->setProperty("noiseContext", PresetJson::toVar(noiseContext));
    proof->setProperty("renderNoiseSeed", -1);
    proof->setProperty("renderOffsetSeeds", "default-zero");
    proof->setProperty("renderDimensions", "Phase/Amp; hidden Time/Red/Blue");
    proof->setProperty("renderScaling", "unipolar");
    proof->setProperty("renderCyclic", true);
    proof->setProperty("slots", captureGuideProofSlots(runtime, library, context));
    proof->setProperty("renders", captureGuideProofRenders(library, runtime));
    writeGuideProofIfRequested(PresetJson::toVar(proof));
}

TEST_CASE("Guide density follows durable layers across reorder preview and absent-property shrink",
          "[cycle][guide-curves][density][regression]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    const File preset(String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");
    REQUIRE(preset.existsAsFile());
    ScopedPresetLoadSuppression suppressPresetUpdates(repo);
    REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));

    ScopedFunction<GuideCurvePanel> clientLock(
            &panel, &GuideCurvePanel::enterClientLock, &GuideCurvePanel::exitClientLock);
    // moveLayer does not acquire the library's array lock itself.
    const ScopedLock libraryLock(library.getLock());
    constexpr int group = LayerGroups::GroupGuideCurve;
    REQUIRE(library.getLayerGroup(group).size() == 10);
    for (auto& layer : library.getLayerGroup(group).layers) {
        REQUIRE(layer.mesh != nullptr);
    }
    panel.rasterizeAllTables();
    library.setCurrentIndex(group, 0);
    const int firstDensity = runtime.getTableDensity(0);
    const int secondDensity = runtime.getTableDensity(1);
    REQUIRE(firstDensity == 6);
    REQUIRE(secondDensity == 2);
    const String savedProperties = JSON::toString(runtime.writeJSON());

    library.moveLayer(group, 0, 1);
    REQUIRE(runtime.getTableDensity(0) == secondDensity);
    REQUIRE(runtime.getTableDensity(1) == firstDensity);

    Mesh* durable = library.getCurrentMesh(group);
    Mesh* preview = library.getLayer(group, 2).mesh;
    REQUIRE(durable != nullptr);
    REQUIRE(preview != nullptr);
    REQUIRE(durable->getNumVerts() == secondDensity);
    REQUIRE(preview->getNumVerts() != durable->getNumVerts());
    {
        panel.prepareForPopup();
        ScopedLambda previewScope([&] { panel.previewMesh(preview); },
                                 [&] {
                                     panel.previewMeshEnded(durable);
                                     panel.retirePreview();
                                 });
        REQUIRE(panel.getCurrentMesh() == preview);
        panel.rasterizeTable();
        REQUIRE(runtime.getTableDensity(0) == durable->getNumVerts());
        REQUIRE(runtime.getTableDensity(1) == firstDensity);
    }
    REQUIRE(panel.getCurrentMesh() == durable);
    REQUIRE(runtime.getTableDensity(0) == secondDensity);

    // Apply only the mesh section, as when the next preset omits guideCurveProps.
    const var replacement = library.writeJSON();
    const var groups = PresetJson::property(replacement, "groups");
    REQUIRE(groups.getArray() != nullptr);
    REQUIRE(groups.getArray()->size() > group);
    const var layers = PresetJson::property(groups.getArray()->getReference(group), "layers");
    REQUIRE(layers.getArray() != nullptr);
    layers.getArray()->removeRange(1, layers.getArray()->size() - 1);
    REQUIRE(library.readJSON(replacement));
    REQUIRE(library.getLayerGroup(group).size() == 1);
    REQUIRE(runtime.getTableDensity(0) == secondDensity);
    for (int index = 1; index < 10; ++index) {
        REQUIRE(runtime.getTableDensity(index) == 0);
    }
    REQUIRE(JSON::toString(runtime.writeJSON()) == savedProperties);
    const var retained = PresetJson::property(runtime.writeJSON(), "guides");
    REQUIRE(retained.getArray() != nullptr);
    REQUIRE(retained.getArray()->size() == 10);
    REQUIRE_FALSE(runtime.isAvailable(9));
    GuideCurveProvider& provider = runtime;
    REQUIRE(provider.getTable(9).empty());
    for (float progress : { 0.f, 0.5f, 1.f }) {
        REQUIRE(provider.getTableValue(9, progress, {}) == 0.f);
    }
    std::vector<float> output(64, 1.f);
    provider.sampleDownAddNoise(9, { output.data(), static_cast<int>(output.size()) }, {});
    for (const float sample : output) {
        REQUIRE(sample == 0.f);
    }
}

TEST_CASE("Guide sliders retain no undo while marking persistent changes and reject a held retired selection",
          "[cycle][guide-frontend][guide-level][ui][dirty]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    REQUIRE(repo.get<Document>("Document").open(String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    auto& watcher = repo.get<EditWatcher>("EditWatcher");
    repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) = 0;
    library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
    panel.layerChanged();
    watcher.reset();
    auto* slider = dynamic_cast<HSlider*>(panel.getComponent(CycleTour::TargDfrmNoise));
    REQUIRE(slider != nullptr);
    const auto fills = runtime.preparationCount();
    const auto bakes = runtime.waveformPreparationCount();

    panel.sliderDragStarted(slider);
    slider->setValue(slider->getValue() == 0.35 ? 0.45 : 0.35, juce::sendNotificationSync);
    slider->setValue(0.65, juce::sendNotificationSync);
    REQUIRE(runtime.parameters(0).noiseLevel == powf(0.65f, 2.f));
    REQUIRE(watcher.getHaveEdited());
    REQUIRE_FALSE(watcher.getUndoManager().canUndo());
    REQUIRE_FALSE(watcher.getUndoManager().canRedo());
    REQUIRE(runtime.preparationCount() == fills);
    panel.sliderDragEnded(slider);
    REQUIRE(runtime.preparationCount() == fills + 1);
    REQUIRE(runtime.waveformPreparationCount() == bakes);

    panel.sliderDragStarted(slider);
    library.setCurrentIndex(LayerGroups::GroupGuideCurve, 1);
    panel.layerChanged();
    const auto second = runtime.parameters(1).noiseLevel;
    slider->setValue(0.2, juce::sendNotificationSync);
    slider->setValue(0.8, juce::sendNotificationSync);
    panel.sliderDragEnded(slider);
    REQUIRE(runtime.parameters(0).noiseLevel == powf(0.65f, 2.f));
    REQUIRE(runtime.parameters(1).noiseLevel == second);
    REQUIRE(runtime.preparationCount() == fills + 1);
    REQUIRE_FALSE(watcher.getUndoManager().canUndo());
}

TEST_CASE("Guide membership releases selection-clear gates before listeners and aborts a redirected target",
          "[cycle][guide-membership][ui][selection-retirement]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    REQUIRE(repo.get<Document>("Document").open(String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    auto& watcher = repo.get<EditWatcher>("EditWatcher");
    library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
    panel.layerChanged();
    watcher.reset();
    const auto fills = runtime.preparationCount();
    const int count = library.getLayerGroup(LayerGroups::GroupGuideCurve).size();
    struct Redirect final : InteractorListener {
        void selectionChanged(Mesh*, const std::vector<VertexFrame>&) override {
            if (callback) {
                auto once = std::move(callback);
                once();
            }
        }
        std::function<void()> callback;
    } redirect;
    bool renderReleased {};
    bool audioHeld {};
    redirect.callback = [&] {
        std::thread check([&] {
            renderReleased = panel.getRenderLock().tryEnter();
            if (renderReleased) {
                panel.getRenderLock().exit();
            }
            auto& audio = repo.get<SynthAudioSource>("SynthAudioSource").getLock();
            audioHeld = !audio.tryEnter();
            if (!audioHeld) {
                audio.exit();
            }
        });
        check.join();
        library.setCurrentIndex(LayerGroups::GroupGuideCurve, 1);
    };
    static_cast<Interactor&>(panel).addListener(&redirect);
    panel.triggerButton(CycleTour::IdBttnRemove);
    static_cast<Interactor&>(panel).removeListener(&redirect);
    REQUIRE(renderReleased);
    REQUIRE(audioHeld);
    REQUIRE(library.getCurrentIndex(LayerGroups::GroupGuideCurve) == 1);
    REQUIRE(library.getLayerGroup(LayerGroups::GroupGuideCurve).size() == count);
    REQUIRE(runtime.preparationCount() == fills);
    REQUIRE_FALSE(watcher.getHaveEdited());
}

TEST_CASE("The original Guide effective handler ignores a retired preview after an earlier callback releases its catalog",
          "[cycle][guide-mesh-chooser][ui][stale-effective-event]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    REQUIRE(repo.get<Document>("Document").open(String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    auto& graphic = repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    constexpr int group = LayerGroups::GroupGuideCurve;
    library.setCurrentIndex(group, 0);
    panel.layerChanged();
    auto* durable = library.getCurrentMesh(group);
    MeshPresetCatalog<Mesh> catalog("mesh", true);
    catalog.appendDirectory(File(CYCLE_SOURCE_DIR).getChildFile("content/mesh/guide-curves/basic"));
    REQUIRE(catalog.entries().size() == 1);
    auto* candidate = catalog.preview(catalog.entries().front().id);
    REQUIRE(candidate != nullptr);
    GuideMeshChooserSession chooser(repo);
    const auto token = chooser.open(library.currentLayerTarget(group));
    REQUIRE(token != 0);
    const auto authored = graphic.counts().authoredUpdates;
    const auto singles = graphic.counts().singleTables;
    const auto fills = runtime.preparationCount();
    const auto bulk = runtime.waveformPreparationCount();

    struct CancelPreview final : MeshLibrary::Listener {
        void effectiveMeshChanged(int owner, Mesh* mesh, MeshLibrary::ChangeCause cause) override {
            if (callback) {
                callback(owner, mesh, cause);
            }
        }
        std::function<void(int, Mesh*, MeshLibrary::ChangeCause)> callback;
    } early;
    struct ForwardOriginalHandler final : MeshLibrary::Listener {
        void effectiveMeshChanged(int owner, Mesh* mesh) override {
            if (callback) {
                callback(owner, mesh);
            }
        }
        std::function<void(int, Mesh*)> callback;
    } late;
    bool cancelled {};
    int forwarded {};
    early.callback = [&](int owner, Mesh* mesh, MeshLibrary::ChangeCause cause) {
        if (owner == group && mesh == candidate && cause == MeshLibrary::ChangeCause::Preview) {
            cancelled = true;
            REQUIRE(chooser.cancel(token));
            catalog.clear();
        }
    };
    late.callback = [&](int owner, Mesh* mesh) {
        if (owner == group && mesh == candidate) {
            ++forwarded;
            // The real legacy entry point receives the unchanged event pointer
            // after the earlier observer has retired its catalog owner.
            panel.effectiveMeshChanged(owner, mesh);
        }
    };
    auto earlySubscription = library.subscribe(early);
    auto lateSubscription = library.subscribe(late);
    REQUIRE_FALSE(chooser.preview(token, candidate));
    REQUIRE(cancelled);
    REQUIRE(forwarded == 1);
    REQUIRE(catalog.entries().empty());
    REQUIRE(library.getEffectiveMesh(group) == durable);
    REQUIRE(graphic.isBoundTo(durable));
    REQUIRE(graphic.counts().authoredUpdates == authored + 1);
    REQUIRE(graphic.counts().singleTables == singles);
    REQUIRE(runtime.preparationCount() == fills);
    REQUIRE(runtime.waveformPreparationCount() == bulk);
    FXRasterizer original(nullptr, "OriginalRetiredGuidePreview");
    original.setMesh(durable);
    original.performUpdate(Update);
    const auto expected = original.snapshotView();
    const auto actual = graphic.preparedCurrent();
    REQUIRE(actual.status == GuideCurveGraphicSource::Status::Ready);
    REQUIRE(actual.snapshot.waveX().size() == expected.waveX().size());
    REQUIRE(actual.snapshot.waveY().size() == expected.waveY().size());
    for (int index = 0; index < expected.waveY().size(); ++index) {
        if (actual.snapshot.waveX()[index] != expected.waveX()[index]
                || actual.snapshot.waveY()[index] != expected.waveY()[index]) {
            CAPTURE(index, actual.snapshot.waveX()[index], expected.waveX()[index],
                    actual.snapshot.waveY()[index], expected.waveY()[index]);
            FAIL("Retired Guide preview changed the original durable FX samples");
        }
    }
}
