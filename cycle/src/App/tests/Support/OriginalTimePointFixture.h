#pragma once

#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/VisualDsp.h>

#include "CycleTestHarness.h"
#include "../../CycleMeshLibraryConfig.h"
#include "../../GraphicProductsSource.h"
#include "../../TimeGraphicSource.h"
#include "../../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../../Inter/WaveformInter2D.h"
#include "../../../UI/VertexPanels/Spectrum3D.h"
#include "../../../UI/VertexPanels/Waveform2D.h"
#include "../../../UI/VertexPanels/Waveform3D.h"
#include "../../../Updating/DynamicDetailUpdater.h"
#include "../../../Updating/VisualDspUpdater.h"
#include "../../../Util/CycleEnums.h"

namespace OriginalTimePoint {

using Values = std::array<float, Vertex::numElements>;

struct InteractionAccess : Interactor {
    static auto morph() { return &InteractionAccess::getModPosition; }
    static auto box() { return &InteractionAccess::getCube; }
};

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        updates += type == Update;
        reductions += type == ReduceDetail;
        restores += type == RestoreDetail;
    }
    std::uint64_t updates {};
    std::uint64_t reductions {};
    std::uint64_t restores {};
};

struct Fixture {
    explicit Fixture(bool realtime) :
            repo  (harness.getRepo())
        ,   input (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   panel (repo.get<Waveform2D>("Waveform2D"))
        ,   watch (repo.get<EditWatcher>("EditWatcher")) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        CycleMeshLibraryConfig::configure(library);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(LayerGroups::GroupTime, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(key) = 1;
            }
            canvas = panel.getComponent();
            REQUIRE(canvas != nullptr);
            canvas->setSize(600, 260);
            auto& surface = repo.get<Waveform3D>("Waveform3D");
            surface.Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
            panel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            repo.get<TimeRasterizer>("TimeRasterizer").setNoiseSeed(713);
            REQUIRE(GraphicProductsSource(repo).prepare(surface.getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            REQUIRE(TimeGraphicSource(repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            input.performUpdate(Update);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        input.clearSelectedAndCurrent();
        input.resetFinalSelection();
        input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        repo.get<TimeRasterizer>("TimeRasterizer").addListener(&work[0]);
        auto& updater = repo.get<VisualDspUpdater>("VisualDspUpdater");
        const std::array<Updateable*, 4> stages { updater.getTimeProcessor(), updater.getEnvProcessor(),
                                                 updater.getFFTProcessor(), updater.getFXProcessor() };
        for (std::size_t index = 0; index < stages.size(); ++index) {
            stages[index]->addListener(&work[index + 1]);
        }
        watch.reset();
        remember();
    }

    Mesh& mesh() { return *input.getMesh(); }
    void remember() {
        for (auto* vertex : mesh().getVerts()) {
            vertices.emplace(vertex, int(vertices.size()));
        }
        for (auto* cube : mesh().getCubes()) {
            cubes.emplace(cube, int(cubes.size()));
        }
    }
    int vertexId(const Vertex* vertex) const {
        const auto found = vertices.find(vertex);
        return found == vertices.end() ? -1 : found->second;
    }
    int cubeId(const VertCube* cube) const {
        const auto found = cubes.find(cube);
        return found == cubes.end() ? -1 : found->second;
    }
    juce::Point<int> pixel(float x, float y) {
        return { juce::roundToInt(panel.sx(x)), juce::roundToInt(panel.sy(y)) };
    }
    juce::MouseEvent pointer(juce::Point<int> position, juce::Point<int> start, bool right) {
        const int buttons = right ? juce::ModifierKeys::rightButtonModifier : 0;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(buttons);
        return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), juce::ModifierKeys(buttons),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), start.toFloat(), juce::Time(1), 1,
                 right && position != start };
    }

    std::array<Updates, 5> work;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    WaveformInter2D& input;
    Waveform2D& panel;
    EditWatcher& watch;
    juce::Component* canvas {};
    std::unordered_map<const Vertex*, int> vertices;
    std::unordered_map<const VertCube*, int> cubes;
};

inline std::vector<Values> values(Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

inline std::vector<ResponsiveUndoableAction*> actions(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> recorded;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(recorded);
    std::vector<ResponsiveUndoableAction*> result;
    for (const auto* item : recorded) {
        auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(item));
        REQUIRE(action != nullptr);
        result.push_back(action);
    }
    return result;
}

inline void drain(Fixture& fixture, const std::vector<ResponsiveUndoableAction*>& recorded, bool reverse = false) {
    fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    if (reverse) {
        for (auto action = recorded.rbegin(); action != recorded.rend(); ++action) {
            (*action)->handleUpdateNowIfNeeded();
        }
    } else {
        for (auto* action : recorded) {
            action->handleUpdateNowIfNeeded();
        }
    }
}

// Frozen creation V1 payload; the deletion fixture appends its own state.
inline int writeState(Fixture& fixture, juce::MemoryOutputStream& bytes, const std::vector<Values>& before) {
    fixture.remember();
    bytes.writeInt(1);
    const auto& vertices = fixture.mesh().getVerts();
    bytes.writeInt(int(vertices.size()));
    for (const auto* vertex : vertices) {
        bytes.writeInt(fixture.vertexId(vertex));
        for (const float value : vertex->values) {
            bytes.writeFloat(value);
        }
        bytes.writeInt(vertex->owners.size());
        for (const auto* owner : vertex->owners) {
            bytes.writeInt(fixture.cubeId(owner));
        }
    }
    bytes.writeInt(fixture.mesh().getNumCubes());
    for (const auto* cube : fixture.mesh().getCubes()) {
        bytes.writeInt(fixture.cubeId(cube));
        for (int corner = 0; corner < VertCube::numVerts; ++corner) {
            bytes.writeInt(fixture.vertexId(cube->getVertex(corner)));
        }
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            bytes.writeInt(cube->guideCurveChans[dimension]);
            bytes.writeFloat(cube->guideCurveGains[dimension]);
        }
    }
    bytes.writeInt(fixture.vertexId(fixture.input.state.currentVertex));
    bytes.writeInt(fixture.cubeId(fixture.input.state.currentCube));
    bytes.writeInt(int(fixture.input.getSelected().size()));
    for (const auto* selected : fixture.input.getSelected()) {
        bytes.writeInt(fixture.vertexId(selected));
    }
    for (const auto* frames : { &fixture.input.state.singleXY, &fixture.input.state.singleHorz,
                               &fixture.input.state.singleAll, &fixture.input.state.selectedFrame }) {
        bytes.writeInt(int(frames->size()));
        for (const auto& frame : *frames) {
            bytes.writeInt(fixture.vertexId(frame.vert));
            for (const float value : { frame.origin.x, frame.origin.y, frame.lastValid.x, frame.lastValid.y }) {
                bytes.writeFloat(value);
            }
        }
    }
    int normalized {};
    for (std::size_t index = 0; index < before.size() && index < vertices.size(); ++index) {
        normalized += vertices[index]->values[Vertex::Phase] != before[index][Vertex::Phase];
    }
    bytes.writeInt(normalized);
    for (std::size_t index = 0; index < before.size() && index < vertices.size(); ++index) {
        if (vertices[index]->values[Vertex::Phase] != before[index][Vertex::Phase]) {
            bytes.writeInt(fixture.vertexId(vertices[index]));
            bytes.writeFloat(before[index][Vertex::Phase]);
            bytes.writeFloat(vertices[index]->values[Vertex::Phase]);
        }
    }
    for (const auto* point : { &fixture.input.state.currentMouse, &fixture.input.state.start }) {
        bytes.writeFloat(point->x);
        bytes.writeFloat(point->y);
    }
    const auto morph = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (fixture.input.*InteractionAccess::morph())(true);
    const auto box = (fixture.input.*InteractionAccess::box())();
    const auto& graphical = fixture.repo.get<TimeRasterizer>("TimeRasterizer").getMorphPosition();
    for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        for (const auto* position : { &morph, &interaction, &graphical }) {
            bytes.writeFloat((*position)[dimension].getCurrentValue());
            bytes.writeFloat((*position)[dimension].getTargetValue());
        }
    }
    for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        bytes.writeFloat(box[dimension].getCurrentValue());
        bytes.writeFloat(box[dimension].getTargetValue());
        bytes.writeFloat(box.depthAt(dimension));
    }
    auto& rasterizer = fixture.repo.get<TimeRasterizer>("TimeRasterizer");
    bytes.writeInt(rasterizer.getNoiseSeed());
    bytes.writeBool(rasterizer.isDetailReduced());
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeBool(detail->isDetailReduced());
    }
    const auto snapshot = fixture.input.rasterizerSnapshot();
    for (const auto buffer : { snapshot.waveX(), snapshot.waveY() }) {
        bytes.writeInt(buffer.size());
        for (int index = 0; index < buffer.size(); ++index) {
            bytes.writeFloat(buffer[index]);
        }
    }
    {
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        const juce::ScopedLock gate(visual.getCalculationLock());
        const auto& columns = visual.getTimeColumns();
        bytes.writeInt(int(columns.size()));
        for (const auto& column : columns) {
            bytes.writeInt(column.size());
            for (int index = 0; index < column.size(); ++index) {
                bytes.writeFloat(column[index]);
            }
        }
    }
    for (const auto& work : fixture.work) {
        bytes.writeInt64(work.updates);
        bytes.writeInt64(work.reductions);
        bytes.writeInt64(work.restores);
    }
    const auto copies = MeshOperationDiagnostics::counts();
    auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    const std::array<std::uint64_t, 7> counts { copies.deepMeshCopies, copies.vertexCopies,
        copies.ownerEntriesCopied, copies.jsonWrites, copies.xmlWrites,
        guides.preparationCount(), guides.waveformPreparationCount() };
    for (const auto count : counts) {
        bytes.writeInt64(static_cast<juce::int64>(count));
    }
    bytes.writeBool(fixture.watch.getHaveEdited());
    bytes.writeBool(fixture.watch.getUndoManager().canUndo());
    bytes.writeBool(fixture.watch.getUndoManager().canRedo());
    return normalized;
}

}
