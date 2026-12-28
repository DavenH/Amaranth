#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>

#include "CycleTestHarness.h"
#include "OriginalSurfaceAuthoring.h"
#include "../../CycleMeshLibraryConfig.h"
#include "../../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../../Inter/SpectrumInter2D.h"
#include "../../../Inter/SpectrumInter3D.h"
#include "../../../Inter/WaveformInter2D.h"
#include "../../../Inter/WaveformInter3D.h"
#include "../../../UI/Panels/MainPanel.h"
#include "../../../UI/VertexPanels/Spectrum3D.h"
#include "../../../UI/VertexPanels/Spectrum2D.h"
#include "../../../UI/VertexPanels/Waveform3D.h"
#include "../../../UI/VertexPanels/Waveform2D.h"
#include "../../../UI/VisualDsp.h"
#include "../../../Updating/VisualDspUpdater.h"
#include "../../../Util/CycleEnums.h"

namespace OriginalSurfaceAuthoring {

enum class Domain { Time, Magnitude, Phase };

struct InteractionAccess : Interactor {
    static auto morph() { return &InteractionAccess::getModPosition; }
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
    Fixture(const char* preset, Domain domain, int axis) :
            repo    (harness.getRepo())
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   wave    (repo.get<Waveform3D>("Waveform3D"))
        ,   spectrum(repo.get<Spectrum3D>("Spectrum3D"))
        ,   surface (domain == Domain::Time ? static_cast<Panel3D&>(wave) : static_cast<Panel3D&>(spectrum))
        ,   input   (domain == Domain::Time ? static_cast<Interactor3D&>(repo.get<WaveformInter3D>("WaveformInter3D"))
                                          : static_cast<Interactor3D&>(repo.get<SpectrumInter3D>("SpectrumInter3D")))
        ,   domain  (domain) {
        CycleMeshLibraryConfig::configure(library);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + preset + ".cyc"));
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::DrawScales) = 1;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 0;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
            for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                library.setCurrentIndex(group, 0);
            }
            wave.Panel::getComponent()->setSize(320, 220);
            spectrum.Panel::getComponent()->setSize(320, 220);
            repo.get<Waveform2D>("Waveform2D").Panel::getComponent()->setSize(600, 260);
            repo.get<Spectrum2D>("Spectrum2D").Panel::getComponent()->setSize(600, 260);
            for (const auto* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
                repo.get<GraphicRasterizer>(name).setNoiseSeed(713);
            }
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        spectrum.modeChanged(domain != Domain::Phase, true);
        // Exercise the normal host's primary switch AND full canonical graph.
        // No performUpdate=false or outer-width GraphicProductsSource substitute.
        auto& main = repo.get<MainPanel>("MainPanel");
        main.setPrimaryDimension(axis == Vertex::Time ? Vertex::Red : Vertex::Time, true);
        main.setPrimaryDimension(axis, true);
        REQUIRE(wave.getWindowWidthPixels() > 0);
        REQUIRE(repo.get<VisualDsp>("VisualDsp").getEnvelopeResolution() == wave.getWindowWidthPixels());
        input.performUpdate(Update);
        input.clearSelectedAndCurrent();
        opposite().clearSelectedAndCurrent();
        oldRenderer = surface.getPanelRenderer();
        surface.setPanelRenderer(&recorder);
        resources = std::make_unique<Resources>(surface, recorder);
        oppositeResources = std::make_unique<Resources>(*opposite().panel, unusedRecorder);
        auto& updater = repo.get<VisualDspUpdater>("VisualDspUpdater");
        const std::array<Updateable*, 7> observed {
            &repo.get<TimeRasterizer>("TimeRasterizer"), &repo.get<SpectRasterizer>("SpectRasterizer"),
            &repo.get<PhaseRasterizer>("PhaseRasterizer"), updater.getTimeProcessor(), updater.getEnvProcessor(),
            updater.getFFTProcessor(), updater.getFXProcessor()
        };
        for (std::size_t index = 0; index < observed.size(); ++index) {
            observed[index]->addListener(&work[index]);
        }
        repo.get<EditWatcher>("EditWatcher").reset();
        MeshOperationDiagnostics::reset();
    }

    ~Fixture() { surface.setPanelRenderer(oldRenderer); }
    Interactor& opposite() { return *input.getOppositeInteractor(); }
    Mesh& mesh() {
        auto* result = input.getMesh();
        REQUIRE(result != nullptr);
        return *result;
    }
    juce::MouseEvent pointer(Vertex2 point) {
        auto* canvas = surface.getComponent();
        REQUIRE(canvas != nullptr);
        const juce::Point<float> pixel(float(juce::roundToInt(surface.sx(point.x))),
                                       float(juce::roundToInt(surface.sy(point.y))));
        return { juce::Desktop::getInstance().getMainMouseSource(), pixel, juce::ModifierKeys(),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), pixel, juce::Time(1), 1, false };
    }
    juce::MouseEvent pointer(Interactor& owner, Vertex2 point, int flags) {
        auto* canvas = owner.panel->getComponent();
        REQUIRE(canvas != nullptr);
        const juce::Point<float> pixel(float(juce::roundToInt(owner.panel->sx(point.x))),
                                       float(juce::roundToInt(owner.panel->sy(point.y))));
        const juce::ModifierKeys modifiers(flags);
        juce::ModifierKeys::currentModifiers = modifiers;
        return { juce::Desktop::getInstance().getMainMouseSource(), pixel, modifiers,
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), pixel, juce::Time(1), 1, false };
    }
    void settle() {
        input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        opposite().AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    void paint() {
        recorder.commands.clear();
        const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
        const juce::ScopedLock calculation(repo.get<VisualDsp>("VisualDsp").getCalculationLock());
        const GuideCurveProvider::ScopedAccess access(&repo.get<GuideCurveRuntime>("GuideCurveRuntime"));
        surface.render();
    }

    // Toolkit recorder and Updateable registrations outlive repository teardown.
    Recorder recorder;
    Recorder unusedRecorder;
    std::array<Updates, 7> work;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    MeshLibrary& library;
    Waveform3D& wave;
    Spectrum3D& spectrum;
    Panel3D& surface;
    Interactor3D& input;
    Domain domain;
    PanelRenderer* oldRenderer {};
    std::unique_ptr<Resources> resources;
    std::unique_ptr<Resources> oppositeResources;
};

inline void point(juce::MemoryOutputStream& out, const Vertex2& value) {
    out.writeFloat(value.x);
    out.writeFloat(value.y);
}

inline void rectangle(juce::MemoryOutputStream& out, const juce::Rectangle<float>& value) {
    for (const float coordinate : { value.getX(), value.getY(), value.getWidth(), value.getHeight() }) {
        out.writeFloat(coordinate);
    }
}

inline void morph(juce::MemoryOutputStream& out, const MorphPosition& value) {
    for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        out.writeFloat(value[axis].getCurrentValue());
        out.writeFloat(value[axis].getTargetValue());
        out.writeFloat(value.depthAt(axis));
    }
}

struct Identities {
    explicit Identities(Mesh& mesh, Mesh* candidate = nullptr) {
        append(mesh);
        if (candidate != nullptr && candidate != &mesh) {
            append(*candidate);
        }
    }
    void append(Mesh& mesh) {
        for (auto* vertex : mesh.getVerts()) {
            vertices.emplace(vertex, int(vertices.size()));
        }
        for (auto* cube : mesh.getCubes()) {
            cubes.emplace(cube, int(cubes.size()));
        }
    }
    int vertex(Vertex* value) const {
        if (value == nullptr) {
            return -1;
        }
        const auto found = vertices.find(value);
        REQUIRE(found != vertices.end());
        return found->second;
    }
    int cube(VertCube* value) const {
        if (value == nullptr) {
            return -1;
        }
        const auto found = cubes.find(value);
        REQUIRE(found != cubes.end());
        return found->second;
    }
    std::unordered_map<Vertex*, int> vertices;
    std::unordered_map<VertCube*, int> cubes;
};

inline void writeMesh(juce::MemoryOutputStream& out, Mesh& mesh, const Identities& ids) {
    out.writeInt(int(mesh.getVerts().size()));
    for (auto* vertex : mesh.getVerts()) {
        for (const float value : vertex->values) {
            out.writeFloat(value);
        }
        out.writeInt(vertex->owners.size());
        for (auto* owner : vertex->owners) {
            out.writeInt(ids.cube(owner));
        }
    }
    out.writeInt(int(mesh.getCubes().size()));
    for (auto* cube : mesh.getCubes()) {
        for (int corner = 0; corner < VertCube::numVerts; ++corner) {
            out.writeInt(ids.vertex(cube->lineVerts[corner]));
        }
        for (const int guide : cube->guideCurveChans) {
            out.writeInt(guide);
        }
    }
}

inline void interaction(juce::MemoryOutputStream& out, Interactor& input, const Identities& ids) {
    out.writeInt(ids.vertex(input.state.currentVertex));
    out.writeInt(ids.cube(input.state.currentCube));
    out.writeInt(input.state.currentIcpt);
    out.writeInt(input.state.currentFreeVert);
    out.writeInt(input.state.mouseFlags[PanelState::MouseOver]);
    out.writeInt(input.state.flags[PanelState::SimpleRepaint]);
    point(out, input.state.currentMouse);
    point(out, input.state.lastMouse);
    out.writeInt(int(input.getSelected().size()));
    for (auto* vertex : input.getSelected()) {
        out.writeInt(ids.vertex(vertex));
    }
    out.writeInt(int(input.getSelectedMovingVerts().size()));
    for (const auto& frame : input.getSelectedMovingVerts()) {
        out.writeInt(ids.vertex(frame.vert));
        point(out, frame.origin);
        point(out, frame.lastValid);
    }
}

}
