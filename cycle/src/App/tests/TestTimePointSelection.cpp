#include <array>
#include <cstring>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Inter/MeshSelectionGeometry.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>

#include "Support/CycleTestHarness.h"
#include "../CycleLayerGroups.h"
#include "../CycleMorphDocument.h"
#include "../TimeGraphicSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Util/CycleEnums.h"

namespace {

constexpr int group = LayerGroups::GroupTime;
using Values = std::array<float, Vertex::numElements>;

struct TextureAccess : Panel {
    static auto member() { return &TextureAccess::grabTex; }
};

juce::MouseEvent pointer(juce::Component& component, juce::Point<int> position, bool down, int keys = 0) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
             juce::ModifierKeys(keys | (down ? juce::ModifierKeys::leftButtonModifier : 0)),
             1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, juce::Time(1), position.toFloat(),
             juce::Time(1), 1, false };
}

struct RawUpdates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        if (type == Update) {
            ++updates;
        }
    }
    std::size_t updates {};
};

struct Fixture {
    Fixture() :
            repo       (harness.getRepo())
        ,   library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   interactor (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   panel      (repo.get<Waveform2D>("Waveform2D"))
        ,   source     (repo) {
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(group, 0);
        }
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
        settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
        settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 1;
        canvas = panel.getComponent();
        REQUIRE(canvas != nullptr);
        canvas->setSize(600, 260);
        const auto prepared = source.prepareCrossSection();
        REQUIRE(prepared.status == TimeGraphicSource::Status::Ready);
        interactor.performUpdate(Update);
        interactor.clearSelectedAndCurrent();
        interactor.resetFinalSelection();
        auto& texture = panel.*TextureAccess::member();
        previous = texture;
        if (texture == nullptr) {
            texture = &handle;
        }
        repo.get<TimeRasterizer>("TimeRasterizer").addListener(&raw);
        repo.get<EditWatcher>("EditWatcher").reset();
    }

    ~Fixture() {
        auto& texture = panel.*TextureAccess::member();
        if (texture == &handle) {
            texture = previous;
        }
    }

    juce::Point<int> pixel(float phase, float amplitude) {
        return { juce::roundToInt(panel.sx(phase)), juce::roundToInt(panel.sy(amplitude)) };
    }

    // The observer outlives the repository-owned original Time rasterizer.
    RawUpdates raw;
    Texture handle;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    MeshLibrary& library;
    WaveformInter2D& interactor;
    Waveform2D& panel;
    TimeGraphicSource source;
    juce::Component* canvas {};
    Texture* previous {};
};

}

TEST_CASE("Original Time 2D cached hover selects before its trailing corner hit and preserves linked Shift frames",
          "[cycle][time-point-selection][original-time-selection]") {
    Fixture fixture;
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    auto& interactor = fixture.interactor;
    auto* mesh = fixture.library.getCurrentMesh(group);
    REQUIRE(mesh != nullptr);
    std::vector<Values> before(mesh->getVerts().size());
    for (std::size_t index = 0; index < before.size(); ++index) {
        std::memcpy(before[index].data(), mesh->getVerts()[index]->values, sizeof(Values));
    }
    std::optional<juce::Point<int>> first;
    std::optional<juce::Point<int>> second;
    Vertex* firstVertex {};
    Vertex* secondVertex {};
    for (float amplitude : { 0.03f, 0.97f }) {
        for (int index = 0; index <= 8; ++index) {
            const auto position = fixture.pixel(float(index) / 8.f, amplitude);
            interactor.mouseMove(pointer(*fixture.canvas, position, false));
            if (interactor.state.currentCube == nullptr || interactor.state.currentVertex == nullptr
                    || interactor.state.mouseFlags[PanelState::WithinReshapeThresh]) {
                continue;
            }
            if (!first) {
                first = position;
                firstVertex = interactor.state.currentVertex;
            } else if (interactor.state.currentVertex != firstVertex) {
                second = position;
                secondVertex = interactor.state.currentVertex;
                break;
            }
        }
        if (second) {
            break;
        }
    }
    REQUIRE(first);
    REQUIRE(second);
    const auto beforeSnapshot = interactor.rasterizerSnapshot();
    const auto rawUpdates = fixture.raw.updates;
    const auto fills = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    const auto diagnostics = MeshOperationDiagnostics::counts();
    interactor.mouseMove(pointer(*fixture.canvas, *first, false));
    REQUIRE(interactor.state.currentVertex == firstVertex);
    interactor.mouseDown(pointer(*fixture.canvas, *second, true));
    REQUIRE(interactor.state.actionState == PanelState::ClickSelecting);
    REQUIRE(fixture.library.getSelectedByType(group) == std::vector<Vertex*> { firstVertex });
    REQUIRE(interactor.state.currentVertex == secondVertex);
    REQUIRE(interactor.state.currentCube != nullptr);
    REQUIRE(secondVertex->owners.contains(interactor.state.currentCube));
    interactor.mouseUp(pointer(*fixture.canvas, *second, false));
    interactor.mouseMove(pointer(*fixture.canvas, *second, false));
    interactor.mouseDown(pointer(*fixture.canvas, *second, true, juce::ModifierKeys::shiftModifier));
    REQUIRE(interactor.state.actionState == PanelState::ClickSelecting);
    REQUIRE(fixture.library.getSelectedByType(group) == std::vector<Vertex*> { firstVertex, secondVertex });
    interactor.mouseUp(pointer(*fixture.canvas, *second, false));

    std::vector<Vertex*> frameTargets;
    for (auto* selected : fixture.library.getSelectedByType(group)) {
        const auto linked = interactor.getVerticesToMove(interactor.getClosestLine(selected), selected);
        frameTargets.insert(frameTargets.end(), linked.begin(), linked.end());
    }
    REQUIRE(interactor.state.selectedFrame.size() == frameTargets.size());
    for (std::size_t index = 0; index < frameTargets.size(); ++index) {
        const auto& frame = interactor.state.selectedFrame[index];
        REQUIRE(frame.vert == frameTargets[index]);
        REQUIRE(frame.origin.x == frame.vert->values[Vertex::Phase]);
        REQUIRE(frame.origin.y == frame.vert->values[Vertex::Amp]);
        REQUIRE(frame.lastValid == frame.origin);
    }
    REQUIRE(fixture.raw.updates == rawUpdates);
    const auto afterSnapshot = interactor.rasterizerSnapshot();
    REQUIRE(&afterSnapshot.intercepts() == &beforeSnapshot.intercepts());
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == fills);
    for (std::size_t index = 0; index < before.size(); ++index) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            REQUIRE(mesh->getVerts()[index]->values[dimension] == before[index][dimension]);
        }
    }
    auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
    REQUIRE_FALSE(watcher.getUndoManager().canUndo());
    REQUIRE_FALSE(watcher.getHaveEdited());
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(after.vertexCopies == diagnostics.vertexCopies);
    REQUIRE(after.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(after.xmlWrites == diagnostics.xmlWrites);

    interactor.mouseMove(pointer(*fixture.canvas, fixture.pixel(0.9f, 0.03f), false));
    const int retainedIntercept = interactor.state.currentIcpt;
    const int retainedFree = interactor.state.currentFreeVert;
    REQUIRE(retainedIntercept > 0);
    fixture.repo.get<Waveform3D>("Waveform3D").layerChanged();
    REQUIRE(interactor.state.currentVertex == nullptr);
    REQUIRE(interactor.state.currentCube == nullptr);
    REQUIRE(interactor.state.currentIcpt == retainedIntercept);
    REQUIRE(interactor.state.currentFreeVert == retainedFree);

    interactor.mouseMove(pointer(*fixture.canvas, *first, false));
    auto* retainedVertex = interactor.state.currentVertex;
    auto* retainedCube = interactor.state.currentCube;
    const int preparedIntercept = interactor.state.currentIcpt;
    const int preparedFree = interactor.state.currentFreeVert;
    REQUIRE(retainedVertex != nullptr);
    auto& morph = fixture.repo.get<CycleMorphDocument>("CycleMorphDocument");
    REQUIRE(morph.setValue(Vertex::Red, morph.getRed() < 0.5f ? 0.73f : 0.21f));
    fixture.source.prepareCrossSection();
    interactor.performUpdate(Update);
    REQUIRE(interactor.state.currentVertex == retainedVertex);
    REQUIRE(interactor.state.currentCube == retainedCube);
    REQUIRE(interactor.state.currentIcpt == preparedIntercept);
    REQUIRE(interactor.state.currentFreeVert == preparedFree);
}
