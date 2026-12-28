#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Curve.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/CurveReshapeStrategy.h>
#include <Inter/UndoableActions.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>

#include "Support/CycleTestHarness.h"
#include "Support/OriginalTimePointDrag.h"
#include "../CycleMeshLibraryConfig.h"
#include "../CycleMorphDocument.h"
#include "../GraphicProductsSource.h"
#include "../TimeGraphicSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

constexpr int group = LayerGroups::GroupTime;
using Values = std::array<float, Vertex::numElements>;

struct TextureAccess : Panel {
    static auto member() { return &TextureAccess::grabTex; }
};

struct InteractionAccess : Interactor {
    using CornerQuery = Vertex* (Interactor::*)(VertCube*, const Vertex2&);

    static auto morph() { return &InteractionAccess::getModPosition; }
    static CornerQuery corner() { return &InteractionAccess::findLinesClosestVertex; }
    static auto linked() { return &InteractionAccess::isDimensionLinked; }
};

juce::MouseEvent pointer(juce::Component& component, juce::Point<int> position,
                         juce::Point<int> pressed, bool down, bool dragged = false, int keys = 0) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
             juce::ModifierKeys(keys | (down ? juce::ModifierKeys::leftButtonModifier : 0)),
             1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, juce::Time(1), pressed.toFloat(),
             juce::Time(1), 1, dragged };
}

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        if (type == Update) {
            ++updates;
        } else if (type == ReduceDetail) {
            ++reductions;
        } else if (type == RestoreDetail) {
            ++restores;
        }
    }

    std::size_t updates {};
    std::size_t reductions {};
    std::size_t restores {};
};

struct Hit {
    juce::Point<int> pixel;
    Vertex* vertex {};
    VertCube* cube {};
};

struct Fixture {
    explicit Fixture(bool realtime, int linkMask = 7) :
            repo       (harness.getRepo())
        ,   library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   interactor (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   panel      (repo.get<Waveform2D>("Waveform2D"))
        ,   rasterizer (repo.get<TimeRasterizer>("TimeRasterizer"))
        ,   guides     (repo.get<GuideCurveRuntime>("GuideCurveRuntime"))
        ,   watcher    (repo.get<EditWatcher>("EditWatcher"))
        ,   source     (repo) {
        CycleMeshLibraryConfig::configure(library);
        REQUIRE(library.getGroupBindings().scratch == LayerGroups::GroupScratch);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(group, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::LinkYellow) = (linkMask & 1) != 0;
            settings.getGlobalSetting(AppSettings::LinkRed) = (linkMask & 2) != 0;
            settings.getGlobalSetting(AppSettings::LinkBlue) = (linkMask & 4) != 0;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            REQUIRE(settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1);
            canvas = panel.getComponent();
            REQUIRE(canvas != nullptr);
            canvas->setSize(600, 260);
            auto& waveformSurface = repo.get<Waveform3D>("Waveform3D");
            auto* surface = waveformSurface.Panel::getComponent();
            REQUIRE(surface != nullptr);
            surface->setSize(64, 260);
            auto* spectralSurface = repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent();
            REQUIRE(spectralSurface != nullptr);
            spectralSurface->setSize(64, 260);
            panel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            // Match the certified gesture capsule's controlled effect input.
            auto& equalizer = repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer();
            equalizer.parameters().setEnabled(false);
            REQUIRE_FALSE(equalizer.isEnabled());
            rasterizer.setNoiseSeed(713);
            GraphicProductsSource products(repo);
            // Original partial graph updates retain the previously prepared
            // envelope grid, so initial preparation must use the same width.
            const int preparationWidth = waveformSurface.getWindowWidthPixels();
            REQUIRE(preparationWidth > 0);
            REQUIRE(products.prepare(preparationWidth).status == GraphicProductsSource::Status::Ready);
            REQUIRE(source.prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            interactor.performUpdate(Update);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        interactor.clearSelectedAndCurrent();
        interactor.resetFinalSelection();
        interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
        auto& texture = panel.*TextureAccess::member();
        previousTexture = texture;
        if (texture == nullptr) {
            texture = &handle;
        }
        rasterizer.addListener(&raw);
        auto& graphicUpdater = repo.get<VisualDspUpdater>("VisualDspUpdater");
        graphicUpdater.getTimeProcessor()->addListener(&time);
        graphicUpdater.getEnvProcessor()->addListener(&envelopes);
        graphicUpdater.getFFTProcessor()->addListener(&spectrum);
        graphicUpdater.getFXProcessor()->addListener(&effects);
        watcher.reset();
    }

    ~Fixture() {
        auto& texture = panel.*TextureAccess::member();
        if (texture == &handle) {
            texture = previousTexture;
        }
    }

    juce::Point<int> pixel(float phase, float amplitude) {
        return { juce::roundToInt(panel.sx(phase)), juce::roundToInt(panel.sy(amplitude)) };
    }

    std::vector<Hit> hits() {
        std::vector<Hit> result;
        for (float amplitude : { 0.03f, 0.97f }) {
            for (int index = 0; index <= 16; ++index) {
                const auto position = pixel(float(index) / 16.f, amplitude);
                interactor.mouseMove(pointer(*canvas, position, position, false));
                auto& state = interactor.state;
                if (state.currentCube == nullptr || state.currentVertex == nullptr
                        || state.mouseFlags[PanelState::WithinReshapeThresh]) {
                    continue;
                }
                const auto found = std::find_if(result.begin(), result.end(), [&](const Hit& hit) {
                    return hit.vertex == state.currentVertex;
                });
                if (found == result.end()) {
                    result.push_back({ position, state.currentVertex, state.currentCube });
                }
            }
        }
        REQUIRE(result.size() >= 2);
        return result;
    }

    Mesh& mesh() { return *library.getCurrentMesh(group); }

    // Updateable has no unsubscribe: these observers outlive repository teardown.
    Updates raw, time, envelopes, spectrum, effects;
    Texture handle;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    MeshLibrary& library;
    WaveformInter2D& interactor;
    Waveform2D& panel;
    TimeRasterizer& rasterizer;
    GuideCurveRuntime& guides;
    EditWatcher& watcher;
    TimeGraphicSource source;
    juce::Component* canvas {};
    Texture* previousTexture {};
};

std::vector<Values> values(const Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

void requireValues(const Mesh& mesh, const std::vector<Values>& expected) {
    const auto actual = values(mesh);
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        if (actual[index] != expected[index]) {
            CAPTURE(index, actual[index], expected[index]);
            FAIL("Original Time drag restored different authored coordinates");
        }
    }
}

std::vector<float> waveform(Fixture& fixture) {
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    std::vector<float> result;
    result.reserve(static_cast<std::size_t>(snapshot.waveX().size() + snapshot.waveY().size()));
    for (auto buffer : { snapshot.waveX(), snapshot.waveY() }) {
        result.insert(result.end(), buffer.begin(), buffer.end());
    }
    return result;
}

int indexOf(const Mesh& mesh, Vertex* vertex) {
    const auto found = std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex);
    return found == mesh.getVerts().end() ? -1 : static_cast<int>(found - mesh.getVerts().begin());
}

void evidence(Fixture& fixture, const juce::String& name) {
    juce::MemoryOutputStream bytes;
    bytes.writeInt(2);
    const auto current = values(fixture.mesh());
    bytes.writeInt(static_cast<int>(current.size()));
    for (const auto& vertex : current) {
        for (float value : vertex) {
            bytes.writeFloat(value);
        }
    }
    for (const auto* frame : { &fixture.interactor.state.singleXY, &fixture.interactor.state.singleHorz,
                              &fixture.interactor.state.singleAll, &fixture.interactor.state.selectedFrame }) {
        bytes.writeInt(static_cast<int>(frame->size()));
        for (const auto& value : *frame) {
            bytes.writeInt(indexOf(fixture.mesh(), value.vert));
            bytes.writeFloat(value.origin.x);
            bytes.writeFloat(value.origin.y);
            bytes.writeFloat(value.lastValid.x);
            bytes.writeFloat(value.lastValid.y);
        }
    }
    const auto samples = waveform(fixture);
    bytes.writeInt(static_cast<int>(samples.size()));
    for (float value : samples) {
        bytes.writeFloat(value);
    }
    const auto rawMorph = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interactionMorph = (fixture.interactor.*InteractionAccess::morph())(true);
    const auto& graphicMorph = fixture.rasterizer.getMorphPosition();
    for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        for (const auto* morph : { &rawMorph, &interactionMorph, &graphicMorph }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
        }
    }
    std::array<bool, 5> reduced { fixture.rasterizer.isDetailReduced() };
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    std::size_t stageIndex = 1;
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        reduced[stageIndex++] = detail->isDetailReduced();
    }
    for (bool value : reduced) {
        bytes.writeInt(value ? 1 : 0);
    }
    int columnCount {};
    {
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        const juce::ScopedLock lock(visual.getCalculationLock());
        const auto& columns = visual.getTimeColumns();
        columnCount = static_cast<int>(columns.size());
        bytes.writeInt(columnCount);
        for (const auto& column : columns) {
            bytes.writeInt(column.size());
            bytes.writeFloat(column.x);
            bytes.writeFloat(column.averagePower);
            bytes.writeInt(column.latency);
            bytes.writeInt(column.midiKey);
            for (int index = 0; index < column.size(); ++index) {
                bytes.writeFloat(column[index]);
            }
        }
    }
    OriginalTimePointDrag::requirePayload(name, bytes.getData(), bytes.getDataSize());
    const auto digest = juce::SHA256(bytes.getData(), bytes.getDataSize()).toHexString();
    const auto waveDigest = juce::SHA256(samples.data(), samples.size() * sizeof(float)).toHexString();
    const auto counts = MeshOperationDiagnostics::counts();
    std::cout << "OriginalTimePointDrag phase=" << name << " sha256=" << digest
              << " waveSha256=" << waveDigest
              << " current=" << indexOf(fixture.mesh(), fixture.interactor.state.currentVertex)
              << " xy=" << fixture.interactor.state.singleXY.size()
              << " all=" << fixture.interactor.state.singleAll.size()
              << " selected=" << fixture.interactor.getSelected().size()
              << " selectedFrame=" << fixture.interactor.state.selectedFrame.size()
              << " rawPreHook=" << fixture.raw.updates << " rawReducePreHook=" << fixture.raw.reductions
              << " rawRestorePreHook=" << fixture.raw.restores << " time=" << fixture.time.updates
              << " timeReduce=" << fixture.time.reductions << " timeRestore=" << fixture.time.restores
              << " rawDetail=" << reduced[0] << " timeDetail=" << reduced[1]
              << " envDetail=" << reduced[2] << " spectrumDetail=" << reduced[3]
              << " fxDetail=" << reduced[4] << " timeColumns=" << columnCount
              << " env=" << fixture.envelopes.updates << " spectrum=" << fixture.spectrum.updates
              << " fx=" << fixture.effects.updates << " guides=" << fixture.guides.preparationCount()
              << " bakes=" << fixture.guides.waveformPreparationCount() << " vertexCopies=" << counts.vertexCopies
              << " ownersCopied=" << counts.ownerEntriesCopied << " seed=" << fixture.rasterizer.getNoiseSeed()
              << " changed=" << fixture.interactor.state.flags[PanelState::DidMeshChange]
              << " lowered=" << fixture.interactor.state.flags[PanelState::LoweredRes] << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DRAG_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
}

ResponsiveUndoableAction& recordedAction(EditWatcher& watcher) {
    juce::Array<const juce::UndoableAction*> actions;
    watcher.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* action = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(action != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(action);
}

void complete(Fixture& fixture, const juce::String& name, juce::Point<int> pressed,
              const std::array<juce::Point<int>, 2>& positions, const std::vector<Values>& before,
              const std::vector<float>& beforeWave, int keys = 0, bool requireLiveWave = false) {
    const auto diagnostics = MeshOperationDiagnostics::counts();
    const auto fills = fixture.guides.preparationCount();
    const auto bakes = fixture.guides.waveformPreparationCount();
    for (std::size_t index = 0; index < positions.size(); ++index) {
        const auto previousWave = requireLiveWave ? waveform(fixture) : std::vector<float>();
        fixture.interactor.mouseDrag(pointer(*fixture.canvas, positions[index], pressed, true, true, keys));
        REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingVertex);
        if (requireLiveWave) {
            // Local performUpdate bypasses Updateable's graph pre-hook. The
            // prepared owning samples prove the synchronous authored update.
            const bool samplesChanged = waveform(fixture) != previousWave;
            REQUIRE(samplesChanged);
        }
        evidence(fixture, name + "-move" + juce::String(static_cast<int>(index) + 1) + "-sync");
        fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
        evidence(fixture, name + "-move" + juce::String(static_cast<int>(index) + 1) + "-ui");
    }
    const auto moved = values(fixture.mesh());
    for (std::size_t index = 0; index < moved.size(); ++index) {
        for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue, Vertex::Curve }) {
            REQUIRE(moved[index][dimension] == before[index][dimension]);
        }
    }
    fixture.interactor.mouseUp(pointer(*fixture.canvas, positions.back(), pressed, false, true, keys));
    evidence(fixture, name + "-release-sync");
    fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
    evidence(fixture, name + "-release-ui");
    REQUIRE(fixture.guides.preparationCount() == fills);
    REQUIRE(fixture.guides.waveformPreparationCount() == bakes);
    if (moved == before) {
        REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
        return;
    }
    REQUIRE(fixture.watcher.getUndoManager().canUndo());
    auto& action = recordedAction(fixture.watcher);
    action.handleUpdateNowIfNeeded();
    evidence(fixture, name + "-release-action");
    const auto movedWave = waveform(fixture);
    fixture.watcher.undo();
    requireValues(fixture.mesh(), before);
    evidence(fixture, name + "-undo-sync");
    action.handleUpdateNowIfNeeded();
    evidence(fixture, name + "-undo-action");
    REQUIRE(waveform(fixture) == beforeWave);
    fixture.watcher.redo();
    requireValues(fixture.mesh(), moved);
    action.handleUpdateNowIfNeeded();
    evidence(fixture, name + "-redo-action");
    REQUIRE(waveform(fixture) == movedWave);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(after.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(after.xmlWrites == diagnostics.xmlWrites);
    REQUIRE(fixture.guides.preparationCount() == fills);
    REQUIRE(fixture.guides.waveformPreparationCount() == bakes);
}

void requireFrames(const std::vector<VertexFrame>& actual, const juce::Array<Vertex*>& expected) {
    REQUIRE(actual.size() == static_cast<std::size_t>(expected.size()));
    for (int index = 0; index < expected.size(); ++index) {
        REQUIRE(actual[static_cast<std::size_t>(index)].vert == expected[index]);
    }
}

}

TEST_CASE("Original Time drag preserves cached press and first-move linked frame retargeting",
          "[cycle][time-point-drag][original-time-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        const auto hits = fixture.hits();
        const auto first = hits.front();
        const auto second = hits[1];
        fixture.interactor.mouseMove(pointer(*fixture.canvas, first.pixel, first.pixel, false));
        REQUIRE(fixture.interactor.state.currentVertex == first.vertex);
        const auto expected = fixture.interactor.getVerticesToMove(first.cube, first.vertex);
        const auto before = values(fixture.mesh());
        const auto beforeWave = waveform(fixture);
        const auto name = juce::String("cached-rt") + juce::String(int(realtime));
        evidence(fixture, name + "-before");
        fixture.interactor.mouseDown(pointer(*fixture.canvas, second.pixel, second.pixel, true));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.getSelected() == std::vector<Vertex*> { first.vertex });
        REQUIRE(fixture.interactor.state.currentVertex == second.vertex);
        requireFrames(fixture.interactor.state.singleXY, expected);
        requireFrames(fixture.interactor.state.singleAll, expected);
        REQUIRE(fixture.interactor.state.singleHorz.empty());
        requireValues(fixture.mesh(), before);
        evidence(fixture, name + "-press");
        complete(fixture, name, second.pixel,
                { second.pixel.translated(13, -9), second.pixel.translated(24, -17) }, before, beforeWave, 0, true);
        REQUIRE(fixture.interactor.getSelected() == std::vector<Vertex*> { first.vertex, second.vertex });
        const auto retargeted = fixture.interactor.getVerticesToMove(second.cube, second.vertex);
        requireFrames(fixture.interactor.state.singleXY, retargeted);
        requireFrames(fixture.interactor.state.singleAll, retargeted);
    }
}

TEST_CASE("Original Time drag records separate link axes and large collision and cyclic phase requests",
          "[cycle][time-point-drag][original-time-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (int linkMask : { 1, 2, 4, 7 }) {
        CAPTURE(linkMask);
        Fixture fixture(false, linkMask);
        const auto hits = fixture.hits();
        const auto hit = *std::max_element(hits.begin(), hits.end(), [](const Hit& first, const Hit& second) {
            return first.vertex->values[Vertex::Phase] < second.vertex->values[Vertex::Phase];
        });
        fixture.interactor.mouseMove(pointer(*fixture.canvas, hit.pixel, hit.pixel, false));
        const auto before = values(fixture.mesh());
        const auto beforeWave = waveform(fixture);
        const auto name = juce::String("pressure-links") + juce::String(linkMask);
        evidence(fixture, name + "-before");
        fixture.interactor.mouseDown(pointer(*fixture.canvas, hit.pixel, hit.pixel, true));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE(fixture.interactor.getSelected() == std::vector<Vertex*> { hit.vertex });
        const auto expected = fixture.interactor.getVerticesToMove(hit.cube, hit.vertex);
        requireFrames(fixture.interactor.state.singleXY, expected);
        REQUIRE(expected.size() == (linkMask == 7 ? 8 : 2));
        evidence(fixture, name + "-press");
        const int direction = linkMask == 7 ? 1 : -1;
        complete(fixture, name, hit.pixel,
                { hit.pixel.translated(direction * 240, -19), hit.pixel.translated(direction * 480, -31) },
                before, beforeWave);
    }
}

TEST_CASE("Original Time drag records hidden fallback and snapped Alt Shift movement",
          "[cycle][time-point-drag][original-time-drag]") {
    for (bool hovered : { false, true }) {
        CAPTURE(hovered);
        const int keys = hovered ? juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier : 0;
        const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
                juce::ModifierKeys::currentModifiers, juce::ModifierKeys(keys));
        Fixture fixture(false, 0);
        const auto hits = fixture.hits();
        const auto hit = hits[1];
        if (hovered) {
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SnapMode) = 1;
            fixture.interactor.mouseMove(pointer(*fixture.canvas, hit.pixel, hit.pixel, false));
        } else {
            fixture.interactor.mouseExit(pointer(*fixture.canvas, hit.pixel, hit.pixel, false));
            fixture.interactor.clearSelectedAndCurrent();
            fixture.interactor.mouseEnter(pointer(*fixture.canvas, hit.pixel, hit.pixel, false));
        }
        const auto before = values(fixture.mesh());
        const auto beforeWave = waveform(fixture);
        const auto name = juce::String(hovered ? "snap-alt-shift" : "no-hover");
        evidence(fixture, name + "-before");
        fixture.interactor.mouseDown(pointer(*fixture.canvas, hit.pixel, hit.pixel, true, false, keys));
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        REQUIRE_FALSE(fixture.interactor.getSelected().empty());
        evidence(fixture, name + "-press");
        complete(fixture, name, hit.pixel,
                { hit.pixel.translated(23, -16), hit.pixel.translated(47, -29) }, before, beforeWave, keys);
    }
}

namespace {

juce::Point<int> reshapeProbe(Fixture& fixture, bool command) {
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    auto waveX = snapshot.waveX();
    auto waveY = snapshot.waveY();
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    for (int index = 1; index < waveX.size() - 1; index += 3) {
        if (waveX[index] < 0.05f || waveX[index] > 0.95f) {
            continue;
        }
        const auto point = fixture.pixel(waveX[index], waveY[index]).translated(0, command ? 24 : 0);
        fixture.interactor.mouseMove(pointer(*fixture.canvas, point, point, false, false, keys));
        const auto& state = fixture.interactor.state;
        if (state.currentVertex != nullptr && state.currentCube != nullptr
                && !fixture.interactor.isCurrentVertexHit(point)
                && (command || state.mouseFlags[PanelState::WithinReshapeThresh])
                && state.currentVertex->values[Vertex::Curve] > 0.1f
                && state.currentVertex->values[Vertex::Curve] < 0.9f
                && CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(), state.currentIcpt,
                        snapshot.paddingSize(), state.currentVertex->values[Vertex::Phase],
                        state.currentVertex->values[Vertex::Amp])) {
            return point;
        }
    }
    FAIL("Real Cello must expose a non-vertex Time curve reshape entry");
    return {};
}

float liveScale(Fixture& fixture, VertCube* cube, const Vertex2& pointerWorld, Vertex*& near) {
    near = (fixture.interactor.*InteractionAccess::corner())(cube, pointerWorld);
    REQUIRE(near != nullptr);
    float result = 1.f;
    for (int dimension : fixture.interactor.dims.hidden) {
        auto* far = cube->getOtherVertexAlong(dimension, near);
        REQUIRE(far != nullptr);
        const bool linked = (fixture.interactor.*InteractionAccess::linked())(dimension);
        result *= CurveReshapeStrategy::hiddenDimensionScale(linked,
                fixture.repo.getMorphPosition().getValue(dimension), near->values[dimension], far->values[dimension]);
    }
    return result;
}

ResponsiveUndoableAction& priorDelayAction(Fixture& fixture) {
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double value = knob->getValue() < 0.5 ? 0.73 : 0.21;
    parameters.sliderDragStarted(knob);
    knob->setValue(value, juce::dontSendNotification);
    parameters.sliderValueChanged(knob);
    parameters.sliderDragEnded(knob);
    parameters.handleUpdateNowIfNeeded();
    auto& action = recordedAction(fixture.watcher);
    action.handleUpdateNowIfNeeded();
    return action;
}

void reshapeTwice(Fixture& fixture, const juce::String& name, bool command, bool horizontalOnly = false) {
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys(keys));
    const auto start = reshapeProbe(fixture, command);
    auto expected = values(fixture.mesh());
    const auto before = expected;
    const auto diagnostics = MeshOperationDiagnostics::counts();
    const auto fills = fixture.guides.preparationCount();
    const auto bakes = fixture.guides.waveformPreparationCount();
    const auto stages = fixture.time.updates;
    const auto reductions = fixture.raw.reductions;
    const auto restores = fixture.raw.restores;
    const bool dirty = fixture.watcher.getHaveEdited();
    juce::Array<const juce::UndoableAction*> prior;
    fixture.watcher.getUndoManager().getActionsInCurrentTransaction(prior);
    evidence(fixture, name + "-before");
    fixture.interactor.mouseDown(pointer(*fixture.canvas, start, start, true, false, keys));
    REQUIRE(fixture.interactor.state.actionState == PanelState::ReshapingCurve);
    auto* written = fixture.interactor.state.currentVertex;
    auto* cube = fixture.interactor.state.currentCube;
    REQUIRE(written != nullptr);
    REQUIRE(cube != nullptr);
    const auto targets = fixture.interactor.getVerticesToMove(cube, written);
    const float startY = fixture.panel.invertScaleY(start.y);
    const auto initial = fixture.interactor.rasterizerSnapshot();
    const auto initialFrame = CurveReshapeStrategy::frame(initial.curves(), initial.intercepts(),
            fixture.interactor.state.currentIcpt, initial.paddingSize(), written->values[Vertex::Phase], written->values[Vertex::Amp]);
    REQUIRE(initialFrame);
    const float toward = startY < initialFrame->controlY ? 1.f : -1.f;
    const int direction = toward > 0.f ? -1 : 1;
    requireValues(fixture.mesh(), before);
    evidence(fixture, name + "-press");
    auto previous = start;
    int move {};
    for (int distance : { 2, 5 }) {
        const auto position = horizontalOnly ? start.translated(distance, 0) : start.translated(0, direction * distance);
        const auto current = fixture.interactor.rasterizerSnapshot();
        const auto frame = CurveReshapeStrategy::frame(current.curves(), current.intercepts(),
                fixture.interactor.state.currentIcpt, current.paddingSize(), written->values[Vertex::Phase], written->values[Vertex::Amp]);
        REQUIRE(frame);
        const Vertex2 world(fixture.panel.invertScaleX(position.x), fixture.panel.invertScaleY(position.y));
        Vertex* scaleCorner {};
        const float scale = liveScale(fixture, cube, world, scaleCorner);
        const float delta = CurveReshapeStrategy::sharpnessDelta(startY, fixture.panel.invertScaleY(previous.y),
                world.y, frame->controlY, fixture.panel.getZoomPanel()->rect.h, scale, frame->scaleY);
        bool changed = false;
        for (auto* vertex : targets) {
            const int index = indexOf(fixture.mesh(), vertex);
            REQUIRE(index >= 0);
            auto& weight = expected[static_cast<std::size_t>(index)][Vertex::Curve];
            const float next = CurveReshapeStrategy::applySharpnessDelta(weight, delta);
            changed |= next != weight;
            weight = next;
        }
        REQUIRE(changed == !horizontalOnly);
        std::cout << "OriginalTimeReshape name=" << name << " move=" << move + 1
                  << " written=" << indexOf(fixture.mesh(), written) << " scaleCorner=" << indexOf(fixture.mesh(), scaleCorner)
                  << " targets=" << targets.size() << " intercept=" << fixture.interactor.state.currentIcpt
                  << " curve=" << frame->curveIndex << " liveScale=" << scale << " scaleBits=" << OriginalTimePointDrag::bits(scale)
                  << " curveScale=" << frame->scaleY << " controlY=" << frame->controlY << " delta=" << delta << '\n';
        fixture.interactor.mouseDrag(pointer(*fixture.canvas, position, start, true, true, keys));
        REQUIRE(fixture.interactor.state.currentVertex == written);
        REQUIRE(fixture.interactor.state.currentCube == cube);
        OriginalTimePointDrag::requireScalar(fixture.interactor.getDragMovementScale(cube), scale);
        REQUIRE(fixture.interactor.getSelected() == std::vector<Vertex*> { written });
        requireValues(fixture.mesh(), expected);
        evidence(fixture, name + "-move" + juce::String(++move) + "-sync");
        fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
        evidence(fixture, name + "-move" + juce::String(move) + "-ui");
        previous = position;
    }
    fixture.interactor.mouseUp(pointer(*fixture.canvas, previous, start, false, true, keys));
    requireValues(fixture.mesh(), expected);
    evidence(fixture, name + "-release-sync");
    fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
    evidence(fixture, name + "-release-ui");
    juce::Array<const juce::UndoableAction*> after;
    fixture.watcher.getUndoManager().getActionsInCurrentTransaction(after);
    REQUIRE(after == prior);
    REQUIRE(fixture.watcher.getHaveEdited() == dirty);
    const bool realtime = fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0;
    // Reduce alone dispatches detail state, not an Update; only changed intent
    // requests a refresh from AsyncUIUpdater's separate doRefresh flag.
    REQUIRE(fixture.time.updates == stages + (horizontalOnly ? 0 : (realtime ? 3 : 1)));
    REQUIRE(fixture.raw.reductions == reductions + (realtime ? 1 : 0));
    REQUIRE(fixture.raw.restores == restores + (horizontalOnly ? 0 : 1));
    REQUIRE(fixture.rasterizer.isDetailReduced() == (horizontalOnly && realtime));
    REQUIRE(fixture.guides.preparationCount() == fills);
    REQUIRE(fixture.guides.waveformPreparationCount() == bakes);
    const auto counts = MeshOperationDiagnostics::counts();
    REQUIRE(counts.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(counts.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(counts.xmlWrites == diagnostics.xmlWrites);
    std::cout << "OriginalTimeReshapeHistory name=" << name << " actions=" << after.size()
              << " modified=" << fixture.watcher.getHaveEdited() << " rawDetail=" << fixture.rasterizer.isDetailReduced() << '\n';
}

}

TEST_CASE("Original Time near-curve reshape uses linked and live unlinked scale without undo",
          "[cycle][time-curve-reshape][original-time-reshape]") {
    for (bool realtime : { false, true }) {
        for (int links : { 0, 7 }) {
            CAPTURE(realtime, links);
            Fixture fixture(realtime, links);
            const auto name = juce::String("reshape-near-rt") + juce::String(int(realtime)) + "-links" + juce::String(links);
            reshapeTwice(fixture, name, false);
            REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
        }
    }
    SECTION("horizontal-only reshape reduces detail without Curve writes or release restoration") {
        Fixture fixture(true, 7);
        reshapeTwice(fixture, "reshape-horizontal-noop-rt1-links7", false, true);
        REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
    }
}

TEST_CASE("Original Time Command reshape preserves an existing independent effect action",
          "[cycle][time-curve-reshape][original-time-reshape]") {
    for (bool realtime : { false, true }) {
        for (int links : { 0, 7 }) {
            CAPTURE(realtime, links);
            Fixture fixture(realtime, links);
            auto& feedback = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
            const double original = feedback.commandValue(CycDelay::Feedback);
            auto& action = priorDelayAction(fixture);
            const double edited = feedback.commandValue(CycDelay::Feedback);
            REQUIRE(edited != original);
            const auto name = juce::String("reshape-command-rt") + juce::String(int(realtime)) + "-links" + juce::String(links);
            reshapeTwice(fixture, name, true);
            const auto shaped = values(fixture.mesh());
            REQUIRE(&recordedAction(fixture.watcher) == &action);
            fixture.watcher.undo();
            auto* knob = fixture.repo.get<DelayUI>("DelayUI").getParamGroup().getKnob<juce::Slider>(CycDelay::Feedback);
            REQUIRE(knob->getValue() == original);
            // SliderValueChangedAction uses Slider's default asynchronous
            // notification; drain that original callback before reading DSP.
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            action.handleUpdateNowIfNeeded();
            REQUIRE(feedback.commandValue(CycDelay::Feedback) == original);
            requireValues(fixture.mesh(), shaped);
            fixture.watcher.redo();
            REQUIRE(knob->getValue() == edited);
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            action.handleUpdateNowIfNeeded();
            REQUIRE(feedback.commandValue(CycDelay::Feedback) == edited);
            requireValues(fixture.mesh(), shaped);
        }
    }
}
