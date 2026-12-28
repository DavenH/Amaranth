#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Nodes/Guide/GuideGraphEditor.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Graph/NodeParameterMap.h"
#include "Graph/InteractionComplexityDiagnostics.h"
#include "TrimeshAuthoringTestSupport.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Guide/GuideCurveSnapshotProvider.h"
#include "Nodes/Control/ModulationSource.h"
#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"
#include "Nodes/Trimesh/Dsp/TrimeshGuidePreparation.h"
#include "Nodes/Trimesh/Editor/TrimeshControlsComponent.h"
#include "Nodes/Trimesh/Dsp/TrimeshGridwiseDsp.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentMenu.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentTarget.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Nodes/Trimesh/Model/TrimeshMeshDeltaOverlay.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshNodeModel.h"
#include "Nodes/Trimesh/Model/TrimeshVertexEditCore.h"
#include "Nodes/Trimesh/Panel/TrimeshPanelBridge.h"
#include "Nodes/Trimesh/Panel/TrimeshPanel3D.h"
#include "Nodes/Trimesh/Panel/TrimeshPanelDataSource.h"
#include "Nodes/Trimesh/Panel/TrimeshPanelEnvironment.h"
#include "Nodes/Trimesh/Panel/TrimeshInteractor2D.h"
#include "Nodes/Trimesh/Panel/TrimeshInteractor3D.h"
#include "Nodes/Trimesh/Rendering/TrimeshGuideRailRenderService.h"
#include "Nodes/Trimesh/Rendering/TrimeshGridRenderService.h"
#include "Nodes/Trimesh/Rendering/TrimeshRenderProfile.h"
#include "Nodes/Trimesh/Rendering/TrimeshSidePanelRenderer.h"
#include "Nodes/Trimesh/Rendering/OutputScaleControlRenderer.h"
#include "Nodes/Trimesh/Rendering/TrimeshSurfaceRenderer.h"
#include "Nodes/Trimesh/Editor/TrimeshWidget.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/Editors/PropertyControls.h"

#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>
#include <Audio/CycleDsp/SpectralLayerCore.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/VertexValueEdit.h>
#include <Curve/Curve.h>
#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>
#include <Curve/Rasterization/GuideCurveOffsetSeeds.h>
#include <UI/AmaranthLookAndFeel.h>
#include <Util/Arithmetic.h>
#include <Util/LogRegionMapping.h>
#include <Util/LogRegions.h>
#include <UI/Panels/ZoomPanel.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

using namespace CycleV2;

TEST_CASE("Snarky blue guides agree across Trimesh view axes at an interior morph",
        "[cycle-v2][nodes][trimesh][guide][axis]") {
    ScopedJuceInitialiser_GUI juce;
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content/presets/snarky.cyclegraph");
    const auto loaded = GraphSerializer().readJSON(JSON::parse(preset.loadFileAsString()));
    REQUIRE(loaded.succeeded());
    const Node* node = loaded.graph.findNode("timeLayer1");
    REQUIRE(node != nullptr);
    const auto model = std::dynamic_pointer_cast<const TrimeshNodeModelState>(node->model);
    REQUIRE(model != nullptr);
    const auto prepared = TrimeshGuidePreparation::prepare(loaded.graph, *node, model->mesh());
    REQUIRE(prepared.assignmentCount > 0);

    Rasterization::TrilinearMeshRasterizer rasterizer;
    rasterizer.setGuideCurveProvider(prepared.provider.get());
    Rasterization::RasterizationRequest request;
    request.cyclic = false;
    request.calcDepthDimensions = false;
    for (float time : { 0.2f, 0.5f, 0.8f }) {
        for (float blue : { 0.2f, 0.5f, 0.8f }) {
            request.morph = MorphPosition(time, 0.5f, blue);
            request.primaryViewDimension = Vertex::Time;
            const auto timeIntercepts = rasterizer.renderGeometry({ *prepared.mesh, request, 0.f }).intercepts;
            request.primaryViewDimension = Vertex::Blue;
            const auto blueIntercepts = rasterizer.renderGeometry({ *prepared.mesh, request, 0.f }).intercepts;
            REQUIRE(timeIntercepts.size() == blueIntercepts.size());
            for (size_t index = 0; index < timeIntercepts.size(); ++index) {
                REQUIRE(timeIntercepts[index].x == Catch::Approx(blueIntercepts[index].x).margin(0.002f));
                REQUIRE(timeIntercepts[index].y == Catch::Approx(blueIntercepts[index].y).margin(0.002f));
            }
        }
    }

    class RailPanel final : public TrimeshPanel3D {
    public:
        RailPanel(SingletonRepo* repo, TrimeshPanelDataSource& source) :
                SingletonAccessor(repo, "SnarkyRailPanel")
            ,   TrimeshPanel3D(repo, source) {}

        bool sampleMidpoint(Vertex2 first, Vertex2 second, VertCube* cube, float& result) {
            if (!createLinePath(first, second, cube, Vertex::Time, false)) {
                return false;
            }
            result = xy.y[linestripRes / 2];
            return true;
        }
    };

    TrimeshPanelEnvironment environment;
    TrimeshPanelDataSource source;
    TrimeshInteractor3D interactor(&environment.getRepo(), "SnarkyRailInteractor");
    RailPanel panel(&environment.getRepo(), source);
    interactor.init();
    panel.setInteractor(&interactor);
    panel.setLineGuideTables(TrimeshGuideRailRenderService::prepareTables(
            *prepared.provider,
            GuideCurveSnapshotProvider::visualizationSeed(PortDomain::TimeSignal)));
    const MorphPosition morph(0.5f, 0.5f, 0.5f);
    environment.setMorphPosition(morph, Vertex::Time);

    bool sampled = false;
    for (VertCube* cube : prepared.mesh->getCubes()) {
        if (cube->guideCurveAt(Vertex::Blue) < 0
                || cube->guideCurveAt(Vertex::Phase) >= 0) {
            continue;
        }
        VertCube::ReductionData reduction;
        Rasterization::TrilinearMeshSlicer().slice(*cube, Vertex::Time, reduction, morph);
        if (!reduction.lineOverlaps) {
            continue;
        }

        const Vertex2 first(reduction.v0.values[Vertex::Time], reduction.v0.values[Vertex::Phase]);
        const Vertex2 second(reduction.v1.values[Vertex::Time], reduction.v1.values[Vertex::Phase]);
        float midpoint {};
        REQUIRE(panel.sampleMidpoint(first, second, cube, midpoint));
        const float progress = (float) (Panel::linestripRes / 2)
                / (float) (Panel::linestripRes - 0.5f);
        const float base = first.y + progress * (second.y - first.y);
        REQUIRE(std::abs(midpoint - base) > 0.001f);

        request.morph = MorphPosition(
                first.x + (second.x - first.x) * 0.5f,
                0.5f,
                0.5f);
        request.primaryViewDimension = Vertex::Time;
        request.xMinimum = -100.f;
        request.xMaximum = 100.f;
        const auto& guided = rasterizer.renderGeometry({ *prepared.mesh, request, 0.f }).intercepts;
        const auto matching = std::find_if(guided.begin(), guided.end(),
                [cube](const Intercept& intercept) { return intercept.cube == cube; });
        REQUIRE(matching != guided.end());
        REQUIRE(midpoint == Catch::Approx(matching->x).margin(0.01f));
        sampled = true;
        break;
    }
    REQUIRE(sampled);
    panel.setInteractor(nullptr);
    interactor.stopTimer();
}

namespace {

var selectedVertexEditorState(int vertexId) {
    auto state = std::make_unique<DynamicObject>();
    state->setProperty("selectedVertexId", vertexId);
    return var(state.release());
}

class RecordingTrimeshControlsDelegate final : public TrimeshControlsDelegate {
public:
    void setTrimeshPrimaryAxis(const String& axis) override { primaryAxis = axis; }
    void toggleTrimeshLinkAxis(const String& axis) override { linkedAxis = axis; }
    float trimeshMorphControlValue(const String&) const override { return morphValue; }

    void beginTrimeshMorphControlEdit(const String& id, float value) override {
        activeParameter = id;
        beginValue = value;
        morphValue = value;
        ++morphBeginCount;
    }

    void updateTrimeshMorphControlEdit(float value) override {
        updateValue = value;
        morphValue = value;
    }
    void endTrimeshMorphControlEdit() override { ++morphEndCount; }

    void beginTrimeshOutputScaleControlEdit(const String& id, float value) override {
        activeParameter = id;
        beginValue = value;
        ++rangeBeginCount;
    }

    void updateTrimeshOutputScaleControlEdit(float value) override { updateValue = value; }
    void endTrimeshOutputScaleControlEdit() override { ++rangeEndCount; }

    void beginTrimeshVertexControlEdit(const String& id, float value) override {
        activeParameter = id;
        beginValue = value;
        ++vertexBeginCount;
    }

    void updateTrimeshVertexControlEdit(float value) override { updateValue = value; }
    void endTrimeshVertexControlEdit() override { ++vertexEndCount; }

    void showTrimeshVertexGuideMenu(const String& id, Rectangle<int>) override {
        guideParameter = id;
    }

    void selectTrimeshVertex(int index) override { selectedVertex = index; }

    int morphBeginCount {};
    int morphEndCount {};
    int rangeBeginCount {};
    int rangeEndCount {};
    int vertexBeginCount {};
    int vertexEndCount {};
    int selectedVertex { -1 };
    float beginValue {};
    float updateValue {};
    float morphValue { 0.5f };
    String activeParameter;
    String primaryAxis;
    String linkedAxis;
    String guideParameter;
};

class RecordingTrimeshPanelHostDelegate final : public TrimeshPanelHostDelegate {
public:
    void requestTrimeshPanelRepaint() override { ++repaintCount; }
    void setTrimeshPanelCursor(
            TrimeshPanelHostKind host,
            const MouseCursor& cursor) override {
        lastHost = host;
        lastCursor = cursor;
    }

    int repaintCount {};
    TrimeshPanelHostKind lastHost { TrimeshPanelHostKind::Panel2D };
    MouseCursor lastCursor { MouseCursor::NormalCursor };
};

MouseEvent panelMouseEvent(
        Component& component,
        Point<float> position,
        ModifierKeys modifiers,
        Point<float> mouseDownPosition,
        bool dragged) {
    const Time now = Time::getCurrentTime();
    return {
            Desktop::getInstance().getMainMouseSource(),
            position,
            modifiers,
            1.f,
            0.f,
            0.f,
            0.f,
            0.f,
            &component,
            &component,
            now,
            mouseDownPosition,
            now,
            1,
            dragged
    };
}

}

TEST_CASE("New Trimesh nodes begin without authored mesh content",
        "[cycle-v2][nodes][trimesh][authoring]") {
    const Node node = GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh, "mesh", {});
    const auto model = std::dynamic_pointer_cast<const TrimeshNodeModelState>(
            node.model);

    REQUIRE(model != nullptr);
    REQUIRE(model->mesh().getNumVerts() == 0);
    REQUIRE(model->mesh().getNumCubes() == 0);
}

TEST_CASE("First Trimesh point is created at the requested phase",
        "[cycle-v2][nodes][trimesh][authoring][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    Component* host = bridge.getPanel2DHostComponent();
    host->setBounds(0, 0, 640, 280);
    bridge.syncFromNode(node, 320, 96);
    const Point<float> position(
            bridge.getPanel2D().sx(0.65f),
            bridge.getPanel2D().sy(0.4f));
    auto down = panelMouseEvent(
            *host,
            position,
            ModifierKeys::rightButtonModifier,
            position,
            false);
    bridge.getInteractor2D().mouseDown(down);
    auto up = panelMouseEvent(*host, position, {}, position, false);
    bridge.getInteractor2D().mouseUp(up);

    const Mesh& mesh = bridge.getModel().getMeshForPanel();
    const auto target = bridge.getInteractor2D().captureMeshMembershipTarget();
    REQUIRE(target.resolve() == &mesh);
    REQUIRE(target.current());
    REQUIRE(target.effective());
    REQUIRE(mesh.getNumCubes() == 1);
    REQUIRE(mesh.getNumVerts() == VertCube::numVerts);
    for (const Vertex* vertex : mesh.getVerts()) {
        REQUIRE(vertex->values[Vertex::Phase] == Catch::Approx(0.65f).margin(0.002f));
    }
    const int selected = bridge.selectedVertexIndexForPanel();
    REQUIRE(selected >= 0);
    const auto parameters = bridge.getModel().getVertexParametersForIndex(selected);
    REQUIRE(parameters[3].id == "vertex.phase");
    REQUIRE(parameters[3].value == Catch::Approx(0.65f).margin(0.002f));
}

TEST_CASE("Trimesh vertex controls reject a line collision",
        "[cycle-v2][nodes][trimesh][collision]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    auto sourceMesh = TrimeshMeshFactory::createDefaultMesh("collision-test");
    node.model = TrimeshNodeModelState::copyOf(*sourceMesh, 2);
    sourceMesh->destroy();
    TrimeshWidget widget;
    widget.syncFromNode(node);
    Mesh& mesh = widget.currentMesh();
    Vertex* vertex = mesh.getVerts().front();
    const float original = vertex->values[Vertex::Phase];
    const float crossingPhase = 0.5f;
    CollisionDetector detector(nullptr, CollisionDetector::Time);

    vertex->values[Vertex::Phase] = crossingPhase;
    detector.setCurrentSelection(&mesh, vertex);
    REQUIRE_FALSE(detector.validate());
    vertex->values[Vertex::Phase] = original;

    REQUIRE_FALSE(widget.setVertexParameter(0, "vertex.phase", crossingPhase));
    REQUIRE(vertex->values[Vertex::Phase] == original);

    const float safePhase = original + 0.01f;
    vertex->values[Vertex::Phase] = safePhase;
    detector.setCurrentSelection(&mesh, vertex);
    REQUIRE(detector.validate());
    vertex->values[Vertex::Phase] = original;
    REQUIRE(widget.setVertexParameter(0, "vertex.phase", safePhase));
    REQUIRE(vertex->values[Vertex::Phase] == safePhase);
}

TEST_CASE("Trimesh vertex edit deltas apply and invert across matching meshes",
        "[cycle-v2][nodes][trimesh][gesture][delta]") {
    auto verify = [](int unrelatedCubeCount) {
        auto edited = TrimeshMeshFactory::createDefaultMesh("vertex-delta");
        for (int index = 0; index < unrelatedCubeCount; ++index) {
            TrimeshMeshFactory::addVoiceCube(
                    *edited, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f);
        }
        Mesh mirror;
        mirror.deepCopy(edited.get());
        InteractionComplexityDiagnostics::reset();

        const auto vertex = TrimeshVertexEditCore::prepareVertexValue(
                *edited, 0, "vertex.phase", 0.73f);
        REQUIRE(vertex.has_value());
        REQUIRE(vertex->changed());
        REQUIRE(TrimeshVertexEditCore::apply(*edited, *vertex));
        REQUIRE(TrimeshVertexEditCore::apply(mirror, *vertex));
        REQUIRE(edited->equals(mirror));

        const auto guide = TrimeshVertexEditCore::prepareGuideGain(
                *edited, 0, "guideGain.amp", 0.8f);
        REQUIRE(guide.has_value());
        REQUIRE(guide->changed());
        REQUIRE(TrimeshVertexEditCore::apply(*edited, *guide));
        REQUIRE(TrimeshVertexEditCore::apply(mirror, *guide));
        REQUIRE(edited->equals(mirror));

        auto invalid = guide->inverse();
        invalid.changes.front().before = -1.f;
        REQUIRE_FALSE(TrimeshVertexEditCore::apply(mirror, invalid));
        REQUIRE(edited->equals(mirror));

        REQUIRE(TrimeshVertexEditCore::apply(*edited, guide->inverse()));
        REQUIRE(TrimeshVertexEditCore::apply(mirror, guide->inverse()));
        REQUIRE(TrimeshVertexEditCore::apply(*edited, vertex->inverse()));
        REQUIRE(TrimeshVertexEditCore::apply(mirror, vertex->inverse()));
        REQUIRE(edited->equals(mirror));

        const auto counts = InteractionComplexityDiagnostics::counts();
        REQUIRE(counts.graphCopies == 0);
        REQUIRE(counts.meshCopies == 0);
        REQUIRE(counts.modelSerializations == 0);
        REQUIRE(counts.nodeLinearScans == 0);
        const auto ownerVisits = counts.meshEditOwnerVisits;
        mirror.destroy();
        edited->destroy();
        return ownerVisits;
    };

    REQUIRE(verify(0) == verify(128));
}

TEST_CASE("Trimesh scalar deltas match shared vertex edits and explicitly reject nonfinite values",
        "[cycle-v2][nodes][trimesh][gesture][delta][shared-core]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("shared-scalar-parity");
    Vertex& vertex = *mesh->getVerts().front();
    const char* fields[] { "time", "phase", "amp", "red", "blue", "curve" };
    InteractionComplexityDiagnostics::reset();

    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        const String parameterId = String("vertex.") + fields[dimension];
        const float original = vertex.values[dimension];
        for (float requested : { -0.2f, original, 0.73f, 1.2f }) {
            const auto scalar = VertexValueEdit::prepareAbsolute(
                    vertex, dimension, requested, { 0.f, 1.f });
            const auto delta = TrimeshVertexEditCore::prepareVertexValue(
                    *mesh, 0, parameterId, requested);
            REQUIRE(scalar.has_value());
            REQUIRE(delta.has_value());
            REQUIRE(delta->changed() == scalar->changed());
            REQUIRE(TrimeshVertexEditCore::canApply(*mesh, *delta));
            REQUIRE(TrimeshVertexEditCore::apply(*mesh, *delta));
            REQUIRE(vertex.values[dimension] == scalar->after);
            REQUIRE(TrimeshVertexEditCore::apply(*mesh, delta->inverse()));
            REQUIRE(vertex.values[dimension] == original);
        }
    }

    const float original = vertex.values[Vertex::Amp];
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    // The former inline jlimit propagated NaN and clamped infinities.
    REQUIRE(std::isnan(jlimit(0.f, 1.f, nan)));
    for (float requested : { nan, infinity, -infinity }) {
        REQUIRE_FALSE(TrimeshVertexEditCore::prepareVertexValue(
                *mesh, 0, "vertex.amp", requested).has_value());
        TrimeshVertexEditDelta forged;
        forged.vertexIndex = 0;
        forged.valueIndex = Vertex::Amp;
        forged.changes.push_back({ -1, original, requested });
        REQUIRE_FALSE(TrimeshVertexEditCore::canApply(*mesh, forged));
        REQUIRE_FALSE(TrimeshVertexEditCore::apply(*mesh, forged));
        REQUIRE(vertex.values[Vertex::Amp] == original);
    }

    const auto counts = InteractionComplexityDiagnostics::counts();
    REQUIRE(counts.graphCopies == 0);
    REQUIRE(counts.meshCopies == 0);
    REQUIRE(counts.modelSerializations == 0);
    REQUIRE(counts.nodeLinearScans == 0);
    REQUIRE(counts.meshEditOwnerVisits == 0);
    mesh->destroy();
}

TEST_CASE("Trimesh Curve control edits the displayed cube average",
        "[cycle-v2][nodes][trimesh][curve-average]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("curve-average");
    VertCube* cube = mesh->getCubes().front();
    for (int index = 0; index < VertCube::numVerts; ++index) {
        cube->getVertex(index)->values[Vertex::Curve] = index < 4 ? 0.f : 1.f;
    }

    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    node.model = TrimeshNodeModelState::copyOf(*mesh, 1);
    node.editorState = selectedVertexEditorState(0);
    TrimeshNodeModel model;
    REQUIRE(model.syncFromNode(node));
    REQUIRE(model.getSelectedVertexParameters()[5].value == Catch::Approx(0.5f));
    CollisionDetector detector(nullptr, CollisionDetector::Time);

    const auto zeroEdit = TrimeshVertexEditCore::prepareCubeCurve(
            *model.getMeshForPanel().getCubes().front(), 0.f);
    REQUIRE(zeroEdit.has_value());
    REQUIRE(zeroEdit->changed());
    REQUIRE(model.setVertexParameter(0, "vertex.curve", 0.f, detector));
    REQUIRE(model.getSelectedVertexParameters()[5].value == 0.f);
    for (int index = 0; index < VertCube::numVerts; ++index) {
        REQUIRE(model.getMeshForPanel().getCubes().front()
                ->getVertex(index)->values[Vertex::Curve] == 0.f);
    }

    REQUIRE(TrimeshVertexEditCore::apply(
            *model.getMeshForPanel().getCubes().front(), zeroEdit->inverse()));
    REQUIRE(model.getSelectedVertexParameters()[5].value == Catch::Approx(0.5f));
    REQUIRE(model.setVertexParameter(0, "vertex.curve", 1.f, detector));
    REQUIRE(model.getSelectedVertexParameters()[5].value == 1.f);
    mesh->destroy();
}

TEST_CASE("Zero Curve average removes the rendered component Guide contribution",
        "[cycle-v2][nodes][trimesh][curve-average][guide]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("zero-component-guide");
    VertCube* cube = mesh->getCubes().front();
    cube->guideCurveAt(Vertex::Time) = 0;
    cube->guideCurveGainAt(Vertex::Time) = 1.f;
    for (int index = 0; index < VertCube::numVerts; ++index) {
        cube->getVertex(index)->values[Vertex::Curve] = index < 4 ? 0.f : 1.f;
    }

    GuideCurveResource guide;
    guide.id = "componentGuide";
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 0.1f, 1.f },
            { 2, 0.95f, 0.9f, 1.f }
    }));
    guide.model = CurveNodeModelState::copyOf(curve, 2);
    GuideCurveSnapshotProvider provider;
    REQUIRE(provider.addGuide(guide));

    constexpr int sampleCount = 256;
    std::vector<float> plainSamples(sampleCount);
    std::vector<float> guidedSamples(sampleCount);
    TrimeshBlockwiseDsp plain;
    plain.setMesh(mesh.get());
    plain.setCyclic(true);
    TrimeshBlockwiseDsp guided;
    guided.setMesh(mesh.get());
    guided.setCyclic(true);
    guided.setGuideCurveProvider(&provider);
    guided.renderCycleInto(
            Buffer<float>(guidedSamples.data(), sampleCount),
            PortDomain::TimeSignal);
    plain.renderCycleInto(
            Buffer<float>(plainSamples.data(), sampleCount),
            PortDomain::TimeSignal);
    REQUIRE(guidedSamples != plainSamples);

    TrimeshNodeModel model;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    node.model = TrimeshNodeModelState::copyOf(*mesh, 2);
    node.editorState = selectedVertexEditorState(0);
    REQUIRE(model.syncFromNode(node));
    CollisionDetector detector(nullptr, CollisionDetector::Time);
    REQUIRE(model.setVertexParameter(0, "vertex.curve", 0.f, detector));
    REQUIRE(model.getSelectedVertexParameters()[5].value == 0.f);
    Mesh& zeroed = model.getMeshForPanel();
    guided.setMesh(&zeroed);
    plain.setMesh(&zeroed);
    guided.renderCycleInto(
            Buffer<float>(guidedSamples.data(), sampleCount),
            PortDomain::TimeSignal);
    plain.renderCycleInto(
            Buffer<float>(plainSamples.data(), sampleCount),
            PortDomain::TimeSignal);
    REQUIRE(Buffer<float>(guidedSamples.data(), sampleCount).normDiffL2(
            Buffer<float>(plainSamples.data(), sampleCount)) < 0.0001f);
    mesh->destroy();
}

TEST_CASE("Trimesh delta overlay reuses mature waveform slicing",
        "[cycle-v2][nodes][trimesh][gesture][delta]") {
    struct CurveTableLease {
        bool ownsTable { Curve::table == nullptr };

        CurveTableLease() { Curve::calcTable(); }
        ~CurveTableLease() {
            if (ownsTable) {
                Curve::deleteTable();
            }
        }
    } curveTables;
    auto created = TrimeshMeshFactory::createDefaultMesh("overlay-preview");
    std::shared_ptr<const Mesh> base(created.release(), [](const Mesh* value) {
        auto* mesh = const_cast<Mesh*>(value);
        mesh->destroy();
        delete mesh;
    });
    const auto delta = TrimeshVertexEditCore::prepareVertexValue(
            *base, 0, "vertex.phase", 0.73f);
    REQUIRE(delta.has_value());
    auto overlay = TrimeshMeshDeltaOverlay::create(base, *delta);
    REQUIRE(overlay != nullptr);

    Mesh reference;
    reference.deepCopy(base.get());
    REQUIRE(TrimeshVertexEditCore::apply(reference, *delta));

    Rasterization::RasterizationRequest request;
    request.morph = MorphPosition(0.f, 0.f, 0.f);
    request.primaryViewDimension = Vertex::Time;
    Rasterization::TrilinearMeshRasterizer referenceRasterizer;
    const auto& expected = referenceRasterizer.renderWaveform({ reference, request, 0.f });
    Rasterization::TrilinearMeshRasterizer overlayRasterizer;
    const auto& actual = overlayRasterizer.renderWaveform(
            { overlay->rasterizerMesh(), request, 0.f },
            [&](VertCube* cube) { return overlay->resolve(cube); });
    REQUIRE_FALSE(expected.intercepts.empty());
    REQUIRE(actual.intercepts.size() == expected.intercepts.size());
    for (size_t index = 0; index < actual.intercepts.size(); ++index) {
        REQUIRE(actual.intercepts[index].x
                == Catch::Approx(expected.intercepts[index].x));
        REQUIRE(actual.intercepts[index].y
                == Catch::Approx(expected.intercepts[index].y));
        REQUIRE(actual.intercepts[index].shp
                == Catch::Approx(expected.intercepts[index].shp));
    }

    TrimeshBlockwiseDsp referenceSlice;
    referenceSlice.prepare(&reference, request.morph, Vertex::Time, true,
            PortDomain::TimeSignal);
    SignalPayload expectedSlice;
    referenceSlice.renderPrepared(
            128, PortDomain::TimeSignal, ChannelLayout::Mono, expectedSlice);
    TrimeshBlockwiseDsp overlaySlice;
    overlaySlice.setDeltaOverlay(overlay);
    overlaySlice.prepare(&overlay->rasterizerMesh(), request.morph, Vertex::Time,
            true, PortDomain::TimeSignal);
    SignalPayload actualSlice;
    overlaySlice.renderPrepared(
            128, PortDomain::TimeSignal, ChannelLayout::Mono, actualSlice);
    REQUIRE(actualSlice.block.samples == expectedSlice.block.samples);

    std::vector<float> expectedGrid(8 * 64);
    std::vector<float> actualGrid(8 * 64);
    TrimeshGridwiseDsp referenceGrid;
    TrimeshGridwiseDsp overlayGrid;
    overlayGrid.setDeltaOverlay(overlay);
    REQUIRE(referenceGrid.renderColumnsInto(
            reference, request.morph, Vertex::Time, 8,
            Buffer<float>(expectedGrid.data(), (int) expectedGrid.size()),
            PortDomain::TimeSignal));
    REQUIRE(overlayGrid.renderColumnsInto(
            overlay->rasterizerMesh(), request.morph, Vertex::Time, 8,
            Buffer<float>(actualGrid.data(), (int) actualGrid.size()),
            PortDomain::TimeSignal));
    REQUIRE(actualGrid == expectedGrid);

    Rasterization::VoiceCycleState referenceVoiceState;
    Rasterization::VoiceCycleState overlayVoiceState;
    Rasterization::VoiceRasterizer referenceVoice;
    Rasterization::VoiceRasterizer overlayVoice;
    const auto voicePreparation = Rasterization::VoiceRasterizerPreparation::forMesh(*base);
    referenceVoice.prepare(voicePreparation, { &referenceVoiceState });
    overlayVoice.prepare(voicePreparation, { &overlayVoiceState });
    overlayVoice.setCubeResolver(
            overlay.get(), &TrimeshMeshDeltaOverlay::resolveFromContext);
    std::array<float, 128> referenceFrame {};
    std::array<float, 128> overlayFrame {};
    REQUIRE(CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
            referenceVoice,
            { &reference, request.morph, 0.f, 0 },
            Buffer<float>(referenceFrame.data(), (int) referenceFrame.size())));
    REQUIRE(CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
            overlayVoice,
            { &overlay->rasterizerMesh(), request.morph, 0.f, 0 },
            Buffer<float>(overlayFrame.data(), (int) overlayFrame.size())));
    REQUIRE(overlayFrame == referenceFrame);

    referenceVoice.setState(&referenceVoiceState);
    overlayVoice.setState(&overlayVoiceState);
    referenceVoice.setMesh(&reference);
    overlayVoice.setMesh(&overlay->rasterizerMesh());
    referenceVoice.setMorphPosition(request.morph);
    overlayVoice.setMorphPosition(request.morph);
    for (int update = 0; update < 2; ++update) {
        const auto& expectedVoice = referenceVoice.renderChained(0.f);
        const auto& actualVoice = overlayVoice.renderChained(0.f);
        REQUIRE(actualVoice.intercepts.size() == expectedVoice.intercepts.size());
        for (size_t index = 0; index < actualVoice.intercepts.size(); ++index) {
            REQUIRE(actualVoice.intercepts[index].x
                    == Catch::Approx(expectedVoice.intercepts[index].x));
            REQUIRE(actualVoice.intercepts[index].y
                    == Catch::Approx(expectedVoice.intercepts[index].y));
        }
    }

    const auto gainDelta = TrimeshVertexEditCore::prepareGuideGain(
            *base, 0, "vertex.guideGain.time", 0.82f);
    REQUIRE(gainDelta.has_value());
    auto gainOverlay = TrimeshMeshDeltaOverlay::create(base, *gainDelta);
    REQUIRE(gainOverlay != nullptr);
    const Vertex* editedVertex = base->getVerts()[0];
    for (int ordinal = 0; ordinal < editedVertex->owners.size(); ++ordinal) {
        VertCube* source = editedVertex->owners[ordinal];
        VertCube* resolved = gainOverlay->resolve(source);
        const auto change = std::find_if(
                gainDelta->changes.begin(),
                gainDelta->changes.end(),
                [ordinal](const auto& item) { return item.ownerOrdinal == ordinal; });
        if (change == gainDelta->changes.end()) {
            REQUIRE(resolved == source);
        } else {
            REQUIRE(resolved != source);
            REQUIRE(resolved->guideCurveGainAt(Vertex::Time) == change->after);
        }
    }
    reference.destroy();
}

TEST_CASE("Trimesh gesture deltas retain their initial value across movements",
        "[cycle-v2][nodes][trimesh][gesture][delta]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("gesture-delta");
    const float initial = mesh->getVerts()[0]->values[Vertex::Phase];
    const auto first = TrimeshVertexEditCore::prepareVertexValue(
            *mesh, 0, "vertex.phase", 0.73f);
    REQUIRE(first.has_value());
    REQUIRE(TrimeshVertexEditCore::apply(*mesh, *first));
    const auto second = TrimeshVertexEditCore::prepareVertexValue(
            *mesh, 0, "vertex.phase", 0.41f);
    REQUIRE(second.has_value());
    const auto combined = TrimeshVertexEditCore::compose(*first, *second);
    REQUIRE(combined.has_value());
    REQUIRE(combined->changes.front().before == initial);
    REQUIRE(combined->changes.front().after == 0.41f);
    REQUIRE(TrimeshVertexEditCore::apply(*mesh, *second));

    const auto returnToBase = TrimeshVertexEditCore::prepareVertexValue(
            *mesh, 0, "vertex.phase", initial);
    REQUIRE(returnToBase.has_value());
    const auto cancelled = TrimeshVertexEditCore::compose(*combined, *returnToBase);
    REQUIRE(cancelled.has_value());
    REQUIRE_FALSE(cancelled->changed());
    auto stale = *second;
    stale.changes.front().before = -1.f;
    REQUIRE_FALSE(TrimeshVertexEditCore::compose(*first, stale).has_value());
    mesh->destroy();
}

TEST_CASE("Trimesh topology snapshots preserve the authoritative Mesh contract",
        "[cycle-v2][nodes][trimesh][topology]") {
    auto source = TrimeshMeshFactory::createDefaultMesh("AuthoredTrimesh");
    REQUIRE(source != nullptr);
    source->getVerts()[3]->values[Vertex::Amp] = 0.137f;
    source->getCubes()[1]->guideCurveChans[Vertex::Amp] = 7;
    source->getCubes()[1]->guideCurveGains[Vertex::Amp] = 0.73f;
    const var snapshot = source->writeJSON();

    Mesh restored("RestoredTrimesh");
    REQUIRE(restored.readJSON(snapshot));
    REQUIRE(restored.getNumVerts() == source->getNumVerts());
    REQUIRE(restored.getNumCubes() == source->getNumCubes());
    REQUIRE(restored.getVerts()[3]->values[Vertex::Amp] == Catch::Approx(0.137f));
    REQUIRE(restored.getCubes()[1]->guideCurveChans[Vertex::Amp] == 7);
    REQUIRE(restored.getCubes()[1]->guideCurveGains[Vertex::Amp] == Catch::Approx(0.73f));
    REQUIRE(JSON::toString(restored.writeJSON(), false) == JSON::toString(snapshot, false));

    restored.destroy();
    source->destroy();
}

TEST_CASE("Guide snapshots preserve Cycle 1 padded bipolar tables",
        "[cycle-v2][nodes][guide][parity]") {
    GuideCurveResource guide;
    guide.id = "guide";
    std::vector<FlatCurveVertex> vertices {
            { 1, 0.05f, 0.25f, 1.f },
            { 2, 0.95f, 0.75f, 1.f }
    };
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices(std::move(vertices)));
    guide.model = CurveNodeModelState::copyOf(curve, 2);
    guide.noise = 0.f;
    guide.dcOffset = 0.f;
    guide.phase = 0.f;

    GuideCurveSnapshotProvider provider;
    REQUIRE(provider.addGuide(guide));
    REQUIRE(provider.size() == 1);
    REQUIRE(provider.getTableDensity(0) == 2);
    REQUIRE(provider.getTable(0).size() == GuideCurveProvider::tableSize);

    GuideCurveProvider::NoiseContext context;
    REQUIRE(provider.getTableValue(0, 0.f, context) == Catch::Approx(-0.25f).margin(1e-4f));
    REQUIRE(provider.getTableValue(0, 0.5f, context) == Catch::Approx(0.f).margin(1e-4f));
    REQUIRE(provider.getTableValue(0, 1.f, context) == Catch::Approx(0.25f).margin(1e-4f));
}

TEST_CASE("Guide snapshot noise and offsets are deterministic",
        "[cycle-v2][nodes][guide][parity]") {
    GuideCurveResource guide;
    guide.id = "guide";
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 0.2f, 1.f },
            { 2, 0.95f, 0.8f, 1.f }
    }));
    guide.model = CurveNodeModelState::copyOf(curve, 2);
    guide.noise = 0.4f;
    guide.dcOffset = 0.3f;
    guide.phase = 0.2f;

    GuideCurveSnapshotProvider first;
    GuideCurveSnapshotProvider repeated;
    REQUIRE(first.addGuide(guide));
    REQUIRE(repeated.addGuide(guide));

    GuideCurveProvider::NoiseContext context;
    context.noiseSeed = 127;
    context.vertOffset = 521;
    context.phaseOffset = 913;
    REQUIRE(first.getTableValue(0, 0.37f, context)
            == Catch::Approx(repeated.getTableValue(0, 0.37f, context)));

    std::array<float, 64> firstSamples {};
    std::array<float, 64> repeatedSamples {};
    first.sampleDownAddNoise(0, { firstSamples.data(), (int) firstSamples.size() }, context);
    repeated.sampleDownAddNoise(
            0,
            { repeatedSamples.data(), (int) repeatedSamples.size() },
            context);
    REQUIRE(firstSamples == repeatedSamples);

    Buffer<float>(firstSamples.data(), (int) firstSamples.size()).mul(-0.375f);
    repeated.sampleScaled(
            0, { repeatedSamples.data(), (int) repeatedSamples.size() }, context, -0.375f);
    REQUIRE(firstSamples == repeatedSamples);
    REQUIRE(GuideCurveSnapshotProvider::visualizationSeed(PortDomain::TimeSignal)
            == 0x54494d45u);
    REQUIRE(GuideCurveSnapshotProvider::visualizationSeed(PortDomain::SpectralPhaseSignal)
            == 0x50484153u);
    REQUIRE(GuideCurveSnapshotProvider::visualizationSeed(
            PortDomain::SpectralMagnitudeSignal) == 0x53504543u);
}

TEST_CASE("Prepared Trimesh guides affect blockwise and gridwise rendering",
        "[cycle-v2][nodes][trimesh][guide][parity]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("GuidedTrimesh");
    REQUIRE(mesh != nullptr);
    mesh->getCubes().front()->guideCurveGainAt(Vertex::Amp) = 1.f;

    NodeGraph graph;
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 1.f, 1.f },
            { 2, 0.95f, 1.f, 1.f }
    }));
    GuideCurveResource guide;
    guide.id = "guide";
    guide.shortLabel = "G1";
    guide.model = CurveNodeModelState::copyOf(curve, 2);
    guide.noise = 0.4f;
    guide.dcOffset = 0.3f;
    guide.phase = 0.2f;
    Node trimesh = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    trimesh.model = TrimeshNodeModelState::copyOf(*mesh, 2);
    graph.addNode(std::move(trimesh));
    REQUIRE(graph.addGuideCurve(std::move(guide)));
    REQUIRE(graph.assignGuideCurve({ "guide", "mesh", { 0, GuideCurveField::Amplitude } }));
    REQUIRE(graph.assignGuideCurve({ "guide", "mesh", { 0, GuideCurveField::Time } }));

    const GraphCompileResult compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    const auto step = std::find_if(
            compiled.plan.steps.begin(),
            compiled.plan.steps.end(),
            [](const GraphExecutionStep& candidate) {
                return candidate.nodeId == "mesh";
            });
    REQUIRE(step != compiled.plan.steps.end());
    const auto configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(
            step->configuration.value);
    REQUIRE(configuration != nullptr);
    REQUIRE(configuration->guideAssignmentCount == 2);
    REQUIRE(configuration->guideCurveProvider != nullptr);
    Mesh& preparedMesh = *const_cast<Mesh*>(configuration->mesh.get());
    REQUIRE(preparedMesh.getCubes().front()->guideCurveAt(Vertex::Amp) == 0);
    REQUIRE(preparedMesh.getCubes().front()->guideCurveAt(Vertex::Time) == 0);

    Rasterization::TrilinearMeshRasterizer componentRasterizer;
    componentRasterizer.setMesh(&preparedMesh);
    componentRasterizer.setGuideCurveProvider(configuration->guideCurveProvider.get());
    Rasterization::RasterizationRequest componentRequest;
    componentRequest.cyclic = true;
    componentRequest.morph = configuration->morph;
    componentRequest.primaryViewDimension = configuration->primaryViewAxis;
    componentRequest.scalingMode = Rasterization::PointScalingMode::Bipolar;
    componentRequest.decoupleComponentDeforms = true;
    const auto& componentResult = componentRasterizer.renderWaveform({
            preparedMesh,
            componentRequest,
            0.f
    });
    REQUIRE_FALSE(componentResult.guideCurveRegions.empty());

    constexpr int sampleCount = 128;
    std::vector<float> plainSamples(sampleCount);
    std::vector<float> guidedSamples(sampleCount);
    TrimeshBlockwiseDsp plain;
    plain.setMesh(mesh.get());
    plain.setMorphPosition(configuration->morph);
    plain.setPrimaryViewAxis(configuration->primaryViewAxis);
    plain.setCyclic(true);
    plain.renderCycleInto(Buffer<float>(plainSamples.data(), sampleCount), PortDomain::TimeSignal);

    TrimeshBlockwiseDsp guided;
    guided.setMesh(&preparedMesh);
    guided.setGuideCurveProvider(configuration->guideCurveProvider.get());
    guided.setMorphPosition(configuration->morph);
    guided.setPrimaryViewAxis(configuration->primaryViewAxis);
    guided.setCyclic(true);
    guided.renderCycleInto(Buffer<float>(guidedSamples.data(), sampleCount), PortDomain::TimeSignal);

    double blockDifference {};
    for (int i = 0; i < sampleCount; ++i) {
        blockDifference += std::abs(guidedSamples[(size_t) i] - plainSamples[(size_t) i]);
    }
    REQUIRE(blockDifference > 0.1);

    std::vector<float> firstLifecycle(sampleCount);
    std::vector<float> repeatedLifecycle(sampleCount);
    std::vector<float> nextLifecycle(sampleCount);
    guided.setVoiceLifecycleSeed(0x12345678u);
    guided.renderCycleInto(
            Buffer<float>(firstLifecycle.data(), sampleCount),
            PortDomain::TimeSignal);
    guided.renderCycleInto(
            Buffer<float>(repeatedLifecycle.data(), sampleCount),
            PortDomain::TimeSignal);
    guided.setVoiceLifecycleSeed(0x87654321u);
    guided.renderCycleInto(
            Buffer<float>(nextLifecycle.data(), sampleCount),
            PortDomain::TimeSignal);
    REQUIRE(firstLifecycle == repeatedLifecycle);
    REQUIRE(firstLifecycle != nextLifecycle);

    constexpr int columnCount = 8;
    std::vector<float> plainGrid(columnCount * sampleCount);
    std::vector<float> guidedGrid(columnCount * sampleCount);
    TrimeshGridwiseDsp plainGridDsp;
    TrimeshGridwiseDsp guidedGridDsp;
    guidedGridDsp.setGuideCurveProvider(configuration->guideCurveProvider.get());
    REQUIRE(plainGridDsp.renderColumnsInto(
            *mesh,
            configuration->morph,
            configuration->primaryViewAxis,
            columnCount,
            Buffer<float>(plainGrid.data(), (int) plainGrid.size()),
            PortDomain::TimeSignal));
    REQUIRE(guidedGridDsp.renderColumnsInto(
            preparedMesh,
            configuration->morph,
            configuration->primaryViewAxis,
            columnCount,
            Buffer<float>(guidedGrid.data(), (int) guidedGrid.size()),
            PortDomain::TimeSignal));

    double gridDifference {};
    for (size_t i = 0; i < guidedGrid.size(); ++i) {
        gridDifference += std::abs(guidedGrid[i] - plainGrid[i]);
    }
    REQUIRE(gridDifference > 0.5);

    mesh->destroy();
}

TEST_CASE("Prepared Trimesh guides retain graph Guide slot identity",
        "[cycle-v2][nodes][trimesh][guide][parity]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("SparseGuidedTrimesh");
    REQUIRE(mesh != nullptr);

    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 0.25f, 1.f },
            { 2, 0.95f, 0.75f, 1.f }
    }));
    NodeGraph graph;
    for (int index = 0; index < 2; ++index) {
        GuideCurveResource guide;
        guide.id = "guide" + String(index + 1);
        guide.shortLabel = "G" + String(index + 1);
        guide.model = CurveNodeModelState::copyOf(curve, 2);
        REQUIRE(graph.addGuideCurve(std::move(guide)));
    }
    Node trimesh = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    graph.addNode(std::move(trimesh));
    REQUIRE(graph.assignGuideCurve({
            "guide2",
            "mesh",
            { 0, GuideCurveField::Amplitude }
    }));
    const Node* stored = graph.findNode("mesh");
    REQUIRE(stored != nullptr);

    const auto prepared = TrimeshGuidePreparation::prepare(graph, *stored, *mesh);

    REQUIRE(prepared.provider != nullptr);
    REQUIRE(prepared.provider->size() == 2);
    REQUIRE(prepared.mesh->getCubes().front()->guideCurveAt(Vertex::Amp) == 1);
    mesh->destroy();
}

TEST_CASE("Trimesh phase rail samples the same offset Guide as the grid",
        "[cycle-v2][nodes][trimesh][guide][rail]") {
    ScopedJuceInitialiser_GUI juce;
    auto mesh = TrimeshMeshFactory::createDefaultMesh("OffsetGuideRail");
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 0.15f, 1.f },
            { 2, 0.95f, 0.85f, 1.f }
    }));

    NodeGraph graph;
    GuideCurveResource guide;
    guide.id = "phaseGuide";
    guide.model = CurveNodeModelState::copyOf(curve, 2);
    guide.phase = 0.49f;
    REQUIRE(graph.addGuideCurve(std::move(guide)));
    graph.addNode(GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {}));
    REQUIRE(graph.assignGuideCurve({
            "phaseGuide", "mesh", { 0, GuideCurveField::Phase }
    }));
    const Node* node = graph.findNode("mesh");
    REQUIRE(node != nullptr);

    auto prepared = TrimeshGuidePreparation::prepare(graph, *node, *mesh);
    auto provider = prepared.provider;
    TrimeshPanelBridge bridge;
    bridge.setDisplayDomain(PortDomain::SpectralMagnitudeSignal);
    bridge.syncFromNode(*node, 64, 8);
    REQUIRE(bridge.applyPreparedGuides(std::move(prepared)));

    const auto rail = bridge.getPanel3D().getLineGuideTable(0);
    const auto raw = provider->getTable(0);
    REQUIRE(rail.size() == GuideCurveProvider::tableSize);
    constexpr int sampleIndex = GuideCurveProvider::tableSize / 4;
    Rasterization::GuideCurveOffsetSeeds offsets;
    const uint32_t seed = GuideCurveSnapshotProvider::visualizationSeed(
            PortDomain::SpectralMagnitudeSignal);
    offsets.derive(1, GuideCurveProvider::tableSize,
            Rasterization::GuideCurveSeed::visualization(seed));
    GuideCurveProvider::NoiseContext context;
    context.noiseSeed = (int) (seed % GuideCurveProvider::tableSize);
    context.phaseOffset = offsets.phaseAt(0);
    context.vertOffset = offsets.verticalAt(0);
    const float expected = provider->getTableValue(
            0,
            (float) sampleIndex / (float) (GuideCurveProvider::tableSize - 1),
            context);
    REQUIRE(rail[sampleIndex] == Catch::Approx(expected).margin(0.001f));
    REQUIRE(rail[sampleIndex] != Catch::Approx(raw[sampleIndex]).margin(0.01f));
    mesh->destroy();
}

TEST_CASE("Invalid Trimesh topology snapshots do not partially mutate the mesh",
        "[cycle-v2][nodes][trimesh][topology]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("StableTrimesh");
    REQUIRE(mesh != nullptr);
    const var before = mesh->writeJSON();
    const var invalid = JSON::parse(R"({"name":"invalid","version":2,"vertices":[],"cubes":[{"vertexIds":[99]}]})");

    auto wrapper = std::make_unique<DynamicObject>();
    wrapper->setProperty("schema", "trimesh");
    wrapper->setProperty("version", 2);
    wrapper->setProperty("revision", 2);
    wrapper->setProperty("mesh", invalid);
    String error;
    REQUIRE(TrimeshNodeModelCodec().readJSON(var(wrapper.release()), error) == nullptr);
    REQUIRE(error.isNotEmpty());
    REQUIRE(JSON::toString(mesh->writeJSON(), false) == JSON::toString(before, false));
    mesh->destroy();
}

TEST_CASE("Trimesh surface profiles colour time and spectral domains distinctly", "[cycle-v2][nodes][trimesh]") {
    const TrimeshRenderProfile timeProfile =
            TrimeshRenderProfile::fromDomain(PortDomain::TimeSignal);
    const TrimeshRenderProfile magProfile =
            TrimeshRenderProfile::fromDomain(PortDomain::SpectralMagnitudeSignal);
    const TrimeshRenderProfile phaseProfile =
            TrimeshRenderProfile::fromDomain(PortDomain::SpectralPhaseSignal);
    const auto& timeSurfaceStyle = timeProfile.getSurfaceStyle();
    const auto& magSurfaceStyle = magProfile.getSurfaceStyle();
    const auto& phaseSurfaceStyle = phaseProfile.getSurfaceStyle();
    const auto& timeCurveStyle = timeProfile.getCurveStyle();
    const auto& magCurveStyle = magProfile.getCurveStyle();
    const auto& phaseCurveStyle = phaseProfile.getCurveStyle();
    const auto& timeSliceStyle = timeProfile.getSliceStyle();
    const auto& magSliceStyle = magProfile.getSliceStyle();
    const auto& phaseSliceStyle = phaseProfile.getSliceStyle();
    const Colour timeMid = timeSurfaceStyle.colourForValue(0.55f);
    const Colour magMid = magSurfaceStyle.colourForValue(0.55f);
    const Colour phaseMid = phaseSurfaceStyle.colourForValue(0.55f);
    const Colour magLow = magSurfaceStyle.colourForValue(0.01f);
    const Colour magHigh = magSurfaceStyle.colourForValue(0.90f);

    REQUIRE(timeMid != magMid);
    REQUIRE(magMid != phaseMid);
    REQUIRE(timeMid.getFloatAlpha() == Catch::Approx(1.f));
    REQUIRE(magLow.getFloatAlpha() < 0.01f);
    REQUIRE(magHigh.getFloatAlpha() == Catch::Approx(1.f));
    REQUIRE_FALSE(timeSurfaceStyle.textureUsesAlpha);
    REQUIRE(magSurfaceStyle.textureUsesAlpha);
    REQUIRE(phaseSurfaceStyle.textureUsesAlpha);
    REQUIRE(timeSliceStyle.background == TrimeshSliceBackground::Waveform);
    REQUIRE(magSliceStyle.background == TrimeshSliceBackground::SpectrumMagnitude);
    REQUIRE(phaseSliceStyle.background == TrimeshSliceBackground::SpectrumPhase);
    REQUIRE_FALSE(timeSliceStyle.isSpectral());
    REQUIRE(magSliceStyle.isSpectral());
    REQUIRE(phaseSliceStyle.isSpectral());
    REQUIRE(timeSliceStyle.fillColour != magSliceStyle.fillColour);
    REQUIRE(timeSliceStyle.minorGridColour != magSliceStyle.minorGridColour);
    REQUIRE(timeSliceStyle.majorGridColour != magSliceStyle.majorGridColour);
    REQUIRE(magSliceStyle.fillColour == phaseSliceStyle.fillColour);
    REQUIRE(timeSurfaceStyle.minorGridColour != magSurfaceStyle.minorGridColour);
    REQUIRE(timeSurfaceStyle.majorGridColour != magSurfaceStyle.majorGridColour);
    REQUIRE(magSurfaceStyle.minorGridColour == phaseSurfaceStyle.minorGridColour);
    REQUIRE(timeCurveStyle.bipolar);
    REQUIRE_FALSE(magCurveStyle.bipolar);
    REQUIRE(phaseCurveStyle.bipolar);
    REQUIRE(timeCurveStyle.cyclic);
    REQUIRE_FALSE(magCurveStyle.cyclic);
    REQUIRE_FALSE(phaseCurveStyle.cyclic);
    REQUIRE(timeCurveStyle.xMinimum == Catch::Approx(-0.05f));
    REQUIRE(timeCurveStyle.xMaximum == Catch::Approx(1.05f));
    REQUIRE(magCurveStyle.xMinimum == Catch::Approx(0.f));
    REQUIRE(magCurveStyle.xMaximum == Catch::Approx(1.f));
    REQUIRE(timeCurveStyle.positiveColour == timeCurveStyle.negativeColour);
    REQUIRE(magCurveStyle.positiveColour == magCurveStyle.negativeColour);
    REQUIRE_FALSE(phaseCurveStyle.positiveColour == phaseCurveStyle.negativeColour);
    REQUIRE(phaseCurveStyle.positiveColour.toColour() == colourForDomain(PortDomain::SpectralPhaseSignal).withAlpha(0.84f));
    REQUIRE_FALSE(phaseCurveStyle.negativeColour == magCurveStyle.negativeColour);
    REQUIRE_FALSE(phaseCurveStyle.negativeColour == magCurveStyle.positiveColour);

    const Image phaseGradient = phaseSurfaceStyle.gradientImage();
    REQUIRE(phaseGradient.isValid());
    REQUIRE(phaseGradient.getWidth() == 512);
    REQUIRE(phaseGradient.getWidth() == magSurfaceStyle.gradientImage().getWidth());
    for (const int index : { 102, 256, 408 }) {
        const float value = (float) index / (float) phaseGradient.getWidth();
        const Colour textureColour = phaseGradient.getPixelAt(index, 0);
        const Colour compactColour = phaseSurfaceStyle.colourForValue(value);

        REQUIRE(textureColour.getFloatRed()
                == Catch::Approx(compactColour.getFloatRed()).margin(0.01f));
        REQUIRE(textureColour.getFloatGreen()
                == Catch::Approx(compactColour.getFloatGreen()).margin(0.01f));
        REQUIRE(textureColour.getFloatBlue()
                == Catch::Approx(compactColour.getFloatBlue()).margin(0.01f));
        REQUIRE(textureColour.getFloatAlpha()
                == Catch::Approx(compactColour.getFloatAlpha()).margin(0.01f));
    }
}

TEST_CASE("Bipolar spectral magnitude has a signed surface gradient", "[cycle-v2][nodes][trimesh][surface]") {
    const TrimeshRenderProfile unipolar = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);
    const TrimeshRenderProfile bipolar = TrimeshRenderProfile::fromSemantic({
            PortDomain::SpectralMagnitudeSignal,
            RenderScalePolicy::Bipolar,
            RenderSemanticRole::SpectralMagnitudeBipolar
    });
    const auto& unipolarStyle = unipolar.getSurfaceStyle();
    const auto& bipolarStyle = bipolar.getSurfaceStyle();
    const Colour negative = bipolarStyle.colourForValue(0.f);
    const Colour neutral = bipolarStyle.colourForValue(0.5f);
    const Colour positive = bipolarStyle.colourForValue(1.f);

    REQUIRE(unipolarStyle.surfaceMaterial().palette
            == ScalarSurfacePalette::UnipolarMagnitude);
    REQUIRE(bipolarStyle.surfaceMaterial().palette
            == ScalarSurfacePalette::BipolarMagnitude);
    REQUIRE(unipolarStyle.colourForValue(0.f)
            != bipolarStyle.colourForValue(0.f));
    REQUIRE(negative.getFloatBlue() > negative.getFloatRed());
    REQUIRE(positive.getFloatRed() > positive.getFloatBlue());
    REQUIRE(neutral.getBrightness() < negative.getBrightness());
    REQUIRE(neutral.getBrightness() < positive.getBrightness());
    REQUIRE(negative.getFloatAlpha() == Catch::Approx(positive.getFloatAlpha()));
}

TEST_CASE("Bipolar spectral curves use yellow for high values and blue for low values",
        "[cycle-v2][nodes][trimesh][surface]") {
    const TrimeshRenderProfile bipolar = TrimeshRenderProfile::fromSemantic({
            PortDomain::SpectralMagnitudeSignal,
            RenderScalePolicy::Bipolar,
            RenderSemanticRole::SpectralMagnitudeBipolar
    });
    const TrimeshRenderProfile unipolar = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);
    const auto& bipolarCurve = bipolar.getCurveStyle();
    const auto& unipolarCurve = unipolar.getCurveStyle();

    REQUIRE(bipolarCurve.bipolar);
    REQUIRE(bipolarCurve.positiveColour.toColour().getFloatRed()
            > bipolarCurve.positiveColour.toColour().getFloatBlue());
    REQUIRE(bipolarCurve.negativeColour.toColour().getFloatBlue()
            > bipolarCurve.negativeColour.toColour().getFloatRed());
    REQUIRE_FALSE(unipolarCurve.bipolar);
    REQUIRE(unipolarCurve.positiveColour == unipolarCurve.negativeColour);
    REQUIRE(unipolarCurve.positiveColour == bipolarCurve.positiveColour);
}

TEST_CASE("Bipolar spectral magnitude can use time surface shaders without recolouring unipolar magnitude",
        "[cycle-v2][nodes][trimesh][surface]") {
    const int previousStyle = ScalarSurfaceMaterial::bipolarMagnitudeStyleIndex();
    const TrimeshRenderProfile bipolar = TrimeshRenderProfile::fromSemantic({
            PortDomain::SpectralMagnitudeSignal,
            RenderScalePolicy::Bipolar,
            RenderSemanticRole::SpectralMagnitudeBipolar
    });
    const TrimeshRenderProfile unipolar = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);

    ScalarSurfaceMaterial::setBipolarMagnitudeStyleIndex(-1);
    const Colour defaultColour = bipolar.getSurfaceStyle().colourForValue(0.2f);
    ScalarSurfaceMaterial::setBipolarMagnitudeStyleIndex(
            (int) ScalarSurfaceTimeStyle::IcyHot13);
    REQUIRE(bipolar.getSurfaceStyle().materialStyleSignature()
            == (int) ScalarSurfaceTimeStyle::IcyHot13);
    REQUIRE(bipolar.getSurfaceStyle().colourForValue(0.2f) != defaultColour);
    REQUIRE(unipolar.getSurfaceStyle().surfaceMaterial().palette
            == ScalarSurfacePalette::UnipolarMagnitude);
    REQUIRE(unipolar.getSurfaceStyle().materialStyleSignature() == -1);
    ScalarSurfaceMaterial::setBipolarMagnitudeStyleIndex(previousStyle);
}

TEST_CASE("Expanded Trimesh panel preserves compact spectral RGBA mapping",
        "[cycle-v2][nodes][trimesh][compact][expanded][spectral]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;

    const TrimeshRenderProfile profile =
            TrimeshRenderProfile::fromDomain(PortDomain::SpectralPhaseSignal);
    const auto& style = profile.getSurfaceStyle();
    bridge.setRenderProfile(profile);
    const auto& expandedColours = bridge.getPanel3D().getGradientColours();

    REQUIRE(expandedColours.size() == style.gradientImage().getWidth());
    for (const int index : { 102, 256, 408 }) {
        const float value = (float) index / (float) expandedColours.size();
        const Colour expandedColour = expandedColours[(size_t) index].toColour();
        const Colour compactColour = style.colourForValue(value);

        REQUIRE(expandedColour.getFloatRed()
                == Catch::Approx(compactColour.getFloatRed()).margin(0.01f));
        REQUIRE(expandedColour.getFloatGreen()
                == Catch::Approx(compactColour.getFloatGreen()).margin(0.01f));
        REQUIRE(expandedColour.getFloatBlue()
                == Catch::Approx(compactColour.getFloatBlue()).margin(0.01f));
        REQUIRE(expandedColour.getFloatAlpha()
                == Catch::Approx(compactColour.getFloatAlpha()).margin(0.01f));
    }
}

TEST_CASE("Expanded Trimesh surfaces use their complete layout rows", "[cycle-v2][nodes][trimesh][ui]") {
    const Rectangle<float> content { 10.f, 42.f, 880.f, 570.f };
    const Rectangle<float> grid = TrimeshWidget::expandedGridPanelContentBounds(content);
    const Rectangle<float> wave = TrimeshWidget::expandedWavePanelContentBounds(content);

    REQUIRE(grid.getY() == Catch::Approx(content.getY()));
    REQUIRE(grid.getHeight() == Catch::Approx(content.getHeight() * 0.54f));
    REQUIRE(grid.getWidth() == Catch::Approx(content.getWidth() * 0.50f));
    REQUIRE(TrimeshWidget::expandedColumnCount(content) >= roundToInt(grid.getWidth()));
    REQUIRE(TrimeshWidget::expandedColumnCount(
            content.withWidth(content.getWidth() * 1.5f))
            == TrimeshWidget::expandedColumnCount(content));
    REQUIRE(wave.getY() - grid.getBottom() == Catch::Approx(8.f));
    REQUIRE(wave.getBottom() == Catch::Approx(content.getBottom()));
}

TEST_CASE("Trimesh surface renderer creates vertically oriented heatmap images", "[cycle-v2][nodes][trimesh]") {
    TrimeshRenderData renderData;
    renderData.rows = 2;
    renderData.columns = 2;
    renderData.surface = {
            0.10f,
            0.30f,
            0.60f,
            0.90f
    };

    const TrimeshRenderProfile profile = TrimeshRenderProfile::fromDomain(PortDomain::TimeSignal);
    const Image image = TrimeshSurfaceRenderer::createHeatmapImage(renderData, profile);
    const auto requirePixelNear = [&image, &profile, &renderData](int x, int y, float value) {
        const Colour actual = image.getPixelAt(x, y);
        const int row = renderData.rows - 1 - y;
        const ScalarSurfaceDerivatives derivatives =
                ScalarSurfaceMaterialEvaluator::derivativesAt(
                        renderData.surface.data(),
                        renderData.columns,
                        renderData.rows,
                        x,
                        row);
        const Colour expected = ScalarSurfaceMaterialEvaluator::colourFor(
                value,
                derivatives,
                profile.getSurfaceStyle().surfaceMaterial());

        REQUIRE(actual.getFloatRed() == Catch::Approx(expected.getFloatRed()).margin(0.01f));
        REQUIRE(actual.getFloatGreen() == Catch::Approx(expected.getFloatGreen()).margin(0.01f));
        REQUIRE(actual.getFloatBlue() == Catch::Approx(expected.getFloatBlue()).margin(0.01f));
        REQUIRE(actual.getFloatAlpha() == Catch::Approx(expected.getFloatAlpha()).margin(0.01f));
    };

    REQUIRE(image.isValid());
    REQUIRE(image.getWidth() == 2);
    REQUIRE(image.getHeight() == 2);
    requirePixelNear(0, 1, 0.10f);
    requirePixelNear(0, 0, 0.30f);
    requirePixelNear(1, 1, 0.60f);
    requirePixelNear(1, 0, 0.90f);
}

TEST_CASE("Compact magnitude bands use expanded log intervals and source rows",
        "[cycle-v2][nodes][trimesh][spectral][compact]") {
    constexpr int midiNote = 105;
    constexpr int imageHeight = 200;
    const Buffer<float> ramp = LogRegions::getDefaultRegion(midiNote);
    TrimeshRenderData renderData;
    renderData.rows = ramp.size();
    renderData.columns = 2;
    renderData.midiNote = midiNote;
    renderData.surface.resize((size_t) renderData.rows * 2, 0.4f);
    renderData.linearFrequencySurface.resize((size_t) renderData.rows * 2, 0.2f);
    renderData.linearFrequencySurface[0] = 0.9f;
    renderData.linearFrequencySurface[1] = 0.1f;

    const auto profile = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);
    const Image image = TrimeshSurfaceRenderer::createTrimeshImage(
            renderData, profile, 1.f, imageHeight);
    REQUIRE(image.isValid());
    REQUIRE(image.getHeight() == imageHeight);

    const float displayHeightScale = (float) imageHeight / (1.f - ramp[0]);
    const int firstTop = roundToInt((1.f - ramp[1]) * displayHeightScale);
    const int firstBottom = roundToInt((1.f - ramp[0]) * displayHeightScale);
    const int secondTop = roundToInt((1.f - ramp[2]) * displayHeightScale);
    REQUIRE(firstBottom - firstTop > firstTop - secondTop);

    const Image gradient = profile.getSurfaceStyle().gradientImage();
    const int firstColourIndex = (int) (0.9f * (float) gradient.getWidth());
    const int secondColourIndex = (int) (0.1f * (float) gradient.getWidth());
    REQUIRE(image.getPixelAt(0, (firstTop + firstBottom) / 2)
            == gradient.getPixelAt(firstColourIndex, 0));
    REQUIRE(image.getPixelAt(0, (firstTop + secondTop) / 2)
            == gradient.getPixelAt(secondColourIndex, 0));
    REQUIRE(firstBottom == imageHeight);
    REQUIRE(image.getPixelAt(0, imageHeight - 1)
            == gradient.getPixelAt(firstColourIndex, 0));
}

TEST_CASE("Compact pitch columns use each key's harmonic range across the preview height",
        "[cycle-v2][nodes][trimesh][spectral][key-scale][compact]") {
    TrimeshRenderData renderData;
    renderData.rows = LogRegionMapping(Constants::LowestMidiNote).regionSize();
    renderData.columns = 3;
    renderData.pitchSpansColumns = true;
    renderData.surface.resize((size_t) renderData.rows * 3);
    const size_t highColumnOffset = (size_t) renderData.rows * 2;
    renderData.surface[highColumnOffset] = 1.f;
    renderData.linearFrequencySurface = renderData.surface;

    const TrimeshRenderProfile profile = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);
    const Image image = TrimeshSurfaceRenderer::createTrimeshImage(
            renderData, profile, 1.f, renderData.rows);
    REQUIRE(image.isValid());
    REQUIRE(image.getPixelAt(2, renderData.rows / 2)
            != TrimeshSurfaceRenderer::colourForProfile(0.f, profile));
}

TEST_CASE("Trimesh side panel renderer keeps vertex rails inside parameter rows", "[cycle-v2][nodes][trimesh]") {
    const Rectangle<float> parameterArea { 20.f, 40.f, 180.f, 140.f };

    for (int i = 0; i < 3; ++i) {
        const Rectangle<float> row = TrimeshSidePanelRenderer::vertexParameterRowBounds(parameterArea, i);
        const Rectangle<float> rail = TrimeshSidePanelRenderer::vertexParameterRailBounds(row);

        REQUIRE(parameterArea.contains(row));
        REQUIRE(row.contains(rail));
        REQUIRE(rail.getHeight() == Catch::Approx(8.f));
        REQUIRE(rail.getWidth() > 0.f);
    }
}

TEST_CASE("Trimesh vertex deformer controls cover every guide-capable dimension",
        "[cycle-v2][nodes][trimesh][geometry][guide]") {
    const Rectangle<float> parameterArea { 20.f, 40.f, 620.f, 150.f };

    const std::array<String, 6> ids { "guide.time", "vertex.red", "vertex.blue",
            "vertex.phase", "vertex.amp", "vertex.curve" };
    REQUIRE_FALSE(TrimeshSidePanelRenderer::showsGuideControlsForParameter("vertex.time"));
    for (int i = 0; i < 6; ++i) {
        const Rectangle<float> row =
                TrimeshSidePanelRenderer::vertexParameterRowBounds(parameterArea, i);
        const bool showsGuideControls =
                TrimeshSidePanelRenderer::showsGuideControlsForParameter(
                        ids[(size_t) i]);
        const Rectangle<float> rail = TrimeshSidePanelRenderer::vertexParameterRailBounds(
                row,
                showsGuideControls
                        ? TrimeshSidePanelRenderer::GuideControls::Visible
                        : TrimeshSidePanelRenderer::GuideControls::Hidden);

        REQUIRE(showsGuideControls);
        if (i < 3) {
            const Rectangle<float> pairedRow =
                    TrimeshSidePanelRenderer::vertexParameterRowBounds(parameterArea, i + 3);
            const Rectangle<float> pairedRail =
                    TrimeshSidePanelRenderer::vertexParameterRailBounds(pairedRow);
            REQUIRE(rail.getWidth() == Catch::Approx(pairedRail.getWidth()));
        }
    }
}

TEST_CASE("Envelope vertex rails reclaim unsupported Guide control space",
        "[cycle-v2][nodes][envelope][geometry][guide]") {
    const Rectangle<float> row { 0.f, 0.f, 260.f, 30.f };
    const Rectangle<float> trimeshRail =
            TrimeshSidePanelRenderer::vertexParameterRailBounds(
                    row,
                    TrimeshSidePanelRenderer::GuideControls::Visible);
    const Rectangle<float> envelopeRail =
            TrimeshSidePanelRenderer::vertexParameterRailBounds(
                    row,
                    TrimeshSidePanelRenderer::GuideControls::Hidden);
    const Rectangle<float> guide =
            TrimeshSidePanelRenderer::vertexParameterGuideBounds(row);

    REQUIRE(envelopeRail.getWidth() > trimeshRail.getWidth() + 40.f);
    REQUIRE(envelopeRail.getRight() > guide.getX());
    REQUIRE(trimeshRail.getRight() < guide.getX());
}

TEST_CASE("Trimesh side panel renderer keeps all control surfaces in panel bounds", "[cycle-v2][nodes][trimesh]") {
    const Rectangle<float> sideArea { 100.f, 50.f, 360.f, 420.f };

    const Rectangle<float> cube = TrimeshSidePanelRenderer::morphCubeBounds(sideArea, true);
    const Rectangle<float> parameterArea =
            TrimeshSidePanelRenderer::vertexParameterPanelBounds(sideArea, true);
    REQUIRE(sideArea.contains(cube));
    REQUIRE(sideArea.contains(parameterArea));
    REQUIRE_FALSE(cube.intersects(parameterArea));
    REQUIRE(cube.getWidth() >= 80.f);

    for (int i = 0; i < 3; ++i) {
        const Rectangle<float> morphRail =
                TrimeshSidePanelRenderer::morphRailBounds(sideArea, i, true);
        const Rectangle<float> primary =
                TrimeshSidePanelRenderer::primaryAxisBounds(sideArea, i, true);
        const Rectangle<float> link =
                TrimeshSidePanelRenderer::linkToggleBounds(sideArea, i, true);
        const Rectangle<float> focus =
                TrimeshSidePanelRenderer::keyboardFocusBounds(sideArea, i, true);
        const Rectangle<float> icon = keyboardFocusIndicatorBounds(focus);

        REQUIRE(sideArea.contains(morphRail));
        REQUIRE(morphRail.getWidth() >= 96.f);
        REQUIRE(sideArea.contains(primary));
        REQUIRE(sideArea.contains(link));
        REQUIRE(link.getWidth() == Catch::Approx(28.f));
        REQUIRE(link.getHeight() == Catch::Approx(28.f));
        REQUIRE(focus.contains(primary));
        REQUIRE(cube.contains(link));
        REQUIRE_FALSE(focus.intersects(link));
        REQUIRE(focus.getHeight() == Catch::Approx(
                PropertyControlMetrics::morphRowHeight - 2.f));
        REQUIRE(icon.getX() > primary.getRight());
        REQUIRE(icon.getRight() <= sideArea.getRight());
    }

    const Rectangle<float> yellowFocus =
            TrimeshSidePanelRenderer::keyboardFocusBounds(sideArea, 0, true);
    const Rectangle<float> redFocus =
            TrimeshSidePanelRenderer::keyboardFocusBounds(sideArea, 1, true);
    REQUIRE(redFocus.getY() - yellowFocus.getBottom() == Catch::Approx(
            PropertyControlMetrics::morphRowStride
                    - PropertyControlMetrics::morphRowHeight + 2.f));

    for (int i = 0; i < 3; ++i) {
        const Rectangle<float> row = TrimeshSidePanelRenderer::vertexParameterRowBounds(parameterArea, i);
        REQUIRE(parameterArea.contains(row));
        const Rectangle<float> rail = TrimeshSidePanelRenderer::vertexParameterRailBounds(row);
        REQUIRE(rail.getWidth() >= 72.f);
    }

    const Rectangle<float> rangeRow =
            TrimeshSidePanelRenderer::outputScaleRowBounds(sideArea);
    const Rectangle<float> rangeRail =
            TrimeshSidePanelRenderer::outputScaleRailBounds(sideArea);
    REQUIRE(sideArea.contains(rangeRow));
    REQUIRE(rangeRow.contains(rangeRail));
    REQUIRE(rangeRail.getWidth() >= 96.f);
    REQUIRE(rangeRow.getY()
            > TrimeshSidePanelRenderer::morphRailBounds(sideArea, 2, true).getBottom());
}

TEST_CASE("Production Trimesh controls place two-column vertex rows above morph and cube controls",
        "[cycle-v2][nodes][trimesh][geometry]") {
    const Rectangle<float> sideArea { 0.f, 0.f, 550.f, 370.f };
    const Rectangle<float> cube = TrimeshSidePanelRenderer::morphCubeBounds(sideArea, true);
    const Rectangle<float> vertex =
            TrimeshSidePanelRenderer::vertexParameterPanelBounds(sideArea, true);
    const Rectangle<float> morph =
            TrimeshSidePanelRenderer::morphRailBounds(sideArea, 0, true);
    const Rectangle<float> range =
            TrimeshSidePanelRenderer::outputScaleRailBounds(sideArea);

    const Rectangle<float> timeRow =
            TrimeshSidePanelRenderer::vertexParameterRowBounds(vertex, 0);
    const Rectangle<float> blueRow =
            TrimeshSidePanelRenderer::vertexParameterRowBounds(vertex, 2);
    const Rectangle<float> phaseRow =
            TrimeshSidePanelRenderer::vertexParameterRowBounds(vertex, 3);
    const Rectangle<float> curveRow =
            TrimeshSidePanelRenderer::vertexParameterRowBounds(vertex, 5);

    REQUIRE(TrimeshSidePanelRenderer::vertexParameterRailBounds(timeRow).getX()
            - timeRow.getX() >= 60.f);

    REQUIRE(vertex.getWidth() > sideArea.getWidth() * 0.9f);
    REQUIRE(timeRow.getX() == Catch::Approx(blueRow.getX()));
    REQUIRE(phaseRow.getX() == Catch::Approx(curveRow.getX()));
    REQUIRE(timeRow.getY() == Catch::Approx(phaseRow.getY()));
    REQUIRE(blueRow.getY() == Catch::Approx(curveRow.getY()));
    REQUIRE(timeRow.getRight() < phaseRow.getX());
    REQUIRE(vertex.getBottom() < morph.getY());
    REQUIRE(vertex.getBottom() < cube.getY());
    REQUIRE(morph.getRight() < cube.getX());
    REQUIRE(range.getRight() < cube.getX());
}

TEST_CASE("Spectral range display scales round-trip through DSP mappings",
        "[cycle-v2][nodes][trimesh][range]") {
    using CycleDsp::SpectralLayerCore;

    for (const float scale : { 0.1f, 1.f, 10.f, 100.f }) {
        const float range = SpectralLayerCore::rangeForMagnitudeScale(scale);
        REQUIRE(SpectralLayerCore::magnitudeRangeScale(range)
                == Catch::Approx(scale).epsilon(0.0001));
    }

    for (const float scale : { 1.f, 10.f, 100.f }) {
        const float range = SpectralLayerCore::rangeForPhaseOffsetScale(scale);
        REQUIRE(SpectralLayerCore::phaseOffsetScale(range)
                == Catch::Approx(scale).epsilon(0.0001));
    }
}

TEST_CASE("Wide Trimesh controls pair morph travel with a lower-right cube",
        "[cycle-v2][nodes][trimesh][geometry]") {
    const Rectangle<float> sideArea { 0.f, 0.f, 1080.f, 260.f };
    const Rectangle<float> cube = TrimeshSidePanelRenderer::morphCubeBounds(sideArea);
    const Rectangle<float> vertex =
            TrimeshSidePanelRenderer::vertexParameterPanelBounds(sideArea);
    const Rectangle<float> rail = TrimeshSidePanelRenderer::morphRailBounds(sideArea, 0);
    const Rectangle<float> axis = TrimeshSidePanelRenderer::primaryAxisBounds(sideArea, 0);

    REQUIRE(vertex.getRight() == Catch::Approx(sideArea.getRight() - 9.f));
    REQUIRE(vertex.getBottom() < cube.getY());
    REQUIRE(rail.getRight() < cube.getX());
    REQUIRE(rail.getWidth() > 400.f);
    REQUIRE(rail.getRight() < axis.getX());
    REQUIRE(axis.getX() - rail.getRight() <= 12.f);
}

TEST_CASE("Trimesh Guide dropdowns sit between slider bodies and gain knobs",
        "[cycle-v2][nodes][trimesh][geometry][guide]") {
    const Rectangle<float> row { 20.f, 40.f, 280.f, 29.f };
    const Rectangle<float> rail =
            TrimeshSidePanelRenderer::vertexParameterRailBounds(row);
    const Rectangle<float> guide =
            TrimeshSidePanelRenderer::vertexParameterGuideBounds(row);

    REQUIRE(guide.getHeight() == Catch::Approx(row.getHeight()));
    REQUIRE(guide.getRight() < row.getRight());
    REQUIRE(rail.getRight() < guide.getX());
    REQUIRE(guide.getX() - rail.getRight() >= 6.f);
}

TEST_CASE("Trimesh guide gain knobs are distinct controls after Guide targets",
        "[cycle-v2][nodes][trimesh][geometry][guide][gain]") {
    const Rectangle<float> row { 20.f, 40.f, 280.f, 29.f };
    const Rectangle<float> rail =
            TrimeshSidePanelRenderer::vertexParameterRailBounds(row);
    const Rectangle<float> gain =
            TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(row);
    const Rectangle<float> guide =
            TrimeshSidePanelRenderer::vertexParameterGuideBounds(row);

    REQUIRE(row.contains(gain));
    REQUIRE(gain.getWidth() == Catch::Approx(gain.getHeight()));
    REQUIRE(gain.getHeight() >= 20.f);
    REQUIRE(rail.getRight() < guide.getX());
    REQUIRE(guide.getRight() < gain.getX());
    REQUIRE_FALSE(rail.intersects(gain));
    REQUIRE_FALSE(gain.intersects(guide));
}

TEST_CASE("Trimesh output-scale label is vertically centred on its rail",
        "[cycle-v2][nodes][trimesh][geometry][range]") {
    const Rectangle<float> row { 20.f, 40.f, 280.f, 45.f };
    const Rectangle<float> rail { 92.f, 49.f, 196.f, 7.f };
    const Rectangle<float> label = OutputScaleControlRenderer::labelBounds(row, rail);

    REQUIRE(label.getCentreY() == Catch::Approx(rail.getCentreY()));
}

TEST_CASE("Shared morph controls expose precise markers and aligned group headers",
        "[cycle-v2][nodes][trimesh][envelope][geometry]") {
    const Rectangle<float> rail { 20.f, 40.f, 120.f, 7.f };
    const Rectangle<float> marker =
            TrimeshSidePanelRenderer::morphMarkerBounds(rail, 0.25f);

    REQUIRE(marker.getCentreX() == Catch::Approx(50.f));
    REQUIRE(marker.getWidth() <= 2.f);
    REQUIRE(marker.getHeight() >= 14.f);
    REQUIRE(marker.getHeight() > marker.getWidth() * 7.f);

    const Rectangle<float> firstRow { 100.f, 80.f, 180.f, 31.f };
    const Rectangle<float> axisButton { 218.f, 85.5f, 20.f, 20.f };
    const Rectangle<float> linkButton { 244.f, 85.5f, 20.f, 20.f };
    const Rectangle<float> axisHeader =
            TrimeshSidePanelRenderer::morphColumnHeaderBounds(axisButton, firstRow);
    const Rectangle<float> linkHeader =
            TrimeshSidePanelRenderer::morphColumnHeaderBounds(linkButton, firstRow);

    REQUIRE(axisHeader.getCentreX() == Catch::Approx(axisButton.getCentreX()));
    REQUIRE(linkHeader.getCentreX() == Catch::Approx(linkButton.getCentreX()));
    REQUIRE(axisHeader.getBottom() <= firstRow.getY());
    REQUIRE(linkHeader.getBottom() <= firstRow.getY());
    REQUIRE_FALSE(axisHeader.intersects(linkHeader));
}

TEST_CASE("Trimesh blockwise DSP renders a source cycle from a trilinear mesh", "[cycle-v2][nodes][trimesh]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    TrimeshBlockwiseDsp dsp;

    SignalPayload output;
    dsp.setMesh(mesh.get());
    dsp.setMorphPosition(MorphPosition(0.5f, 0.5f, 0.5f));
    dsp.renderCycle(8, PortDomain::TimeSignal, ChannelLayout::LinkedStereo, output);

    REQUIRE(output.domain == PortDomain::TimeSignal);
    REQUIRE(output.channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(output.block.samples.size() == 8);
    REQUIRE(output.block.samples[0] == Catch::Approx(0.f).margin(0.35f));
    REQUIRE(*std::min_element(output.block.samples.begin(), output.block.samples.end())
            < *std::max_element(output.block.samples.begin(), output.block.samples.end()));

    mesh->destroy();
}

TEST_CASE("Trimesh blockwise DSP initializes resolved linked-stereo channels",
        "[cycle-v2][nodes][trimesh][stereo]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    TrimeshBlockwiseDsp dsp;
    SignalPayload output;
    output.secondaryBlock.samples.assign(32, std::numeric_limits<float>::quiet_NaN());

    dsp.setMesh(mesh.get());
    dsp.setMorphPosition(MorphPosition(0.5f, 0.5f, 0.5f));
    dsp.renderCycle(32, PortDomain::SpectralPhaseSignal, ChannelLayout::StereoPair, output);

    REQUIRE(output.isStereo());
    REQUIRE(output.secondaryBlock.samples == output.block.samples);
    REQUIRE(std::all_of(
            output.secondaryBlock.samples.begin(),
            output.secondaryBlock.samples.end(),
            [](float sample) { return std::isfinite(sample); }));

    mesh->destroy();
}

TEST_CASE(
        "Trimesh DSP preserves spectral domain scaling and phase curve interpolation",
        "[cycle-v2][nodes][trimesh][dsp][domains]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    TrimeshBlockwiseDsp dsp;
    dsp.setMesh(mesh.get());
    dsp.setMorphPosition(MorphPosition(0.5f, 0.5f, 0.5f));
    dsp.setCyclic(false);
    dsp.setFrequencyMidiNote(48);

    SignalPayload magnitude;
    SignalPayload bipolarMagnitude;
    SignalPayload phase;
    SignalPayload time;
    SignalPayload c5Magnitude;
    dsp.renderCycle(
            32,
            PortDomain::SpectralMagnitudeSignal,
            ChannelLayout::Mono,
            magnitude);
    dsp.setBipolar(true);
    dsp.renderCycle(
            32,
            PortDomain::SpectralMagnitudeSignal,
            ChannelLayout::Mono,
            bipolarMagnitude);
    dsp.renderCycle(
            32,
            PortDomain::SpectralPhaseSignal,
            ChannelLayout::Mono,
            phase);
    dsp.renderCycle(32, PortDomain::TimeSignal, ChannelLayout::Mono, time);
    dsp.setBipolar(false);
    dsp.setFrequencyMidiNote(72);
    dsp.renderCycle(
            32,
            PortDomain::SpectralMagnitudeSignal,
            ChannelLayout::Mono,
            c5Magnitude);

    REQUIRE(magnitude.block.samples.size() == phase.block.samples.size());
    REQUIRE(magnitude.block.samples.size() == bipolarMagnitude.block.samples.size());
    REQUIRE(magnitude.block.samples.size() == time.block.samples.size());
    REQUIRE(magnitude.block.samples.size() == c5Magnitude.block.samples.size());
    float pitchDifference {};
    float uniformSamplingDifference {};
    float phaseInterpolationDifference {};
    for (size_t index = 0; index < magnitude.block.samples.size(); ++index) {
        REQUIRE(bipolarMagnitude.block.samples[index]
                == Catch::Approx(magnitude.block.samples[index] * 2.f - 1.f)
                        .margin(0.0001f));
        pitchDifference += std::abs(
                magnitude.block.samples[index]
                - c5Magnitude.block.samples[index]);
        uniformSamplingDifference += std::abs(
                magnitude.block.samples[index]
                - (time.block.samples[index] * 0.5f + 0.5f));
        phaseInterpolationDifference += std::abs(
                magnitude.block.samples[index]
                - (phase.block.samples[index] * 0.5f + 0.5f));
    }
    REQUIRE(*std::min_element(magnitude.block.samples.begin(), magnitude.block.samples.end()) >= 0.f);
    REQUIRE(*std::max_element(magnitude.block.samples.begin(), magnitude.block.samples.end()) <= 1.f);
    REQUIRE(*std::min_element(phase.block.samples.begin(), phase.block.samples.end()) >= -1.f);
    REQUIRE(*std::max_element(phase.block.samples.begin(), phase.block.samples.end()) <= 1.f);
    REQUIRE(pitchDifference > 0.01f);
    REQUIRE(uniformSamplingDifference > 0.01f);
    REQUIRE(phaseInterpolationDifference > 0.0001f);

    mesh->destroy();
}

TEST_CASE("Prepared spectral sampling clears bins beyond the legacy harmonic region",
        "[cycle-v2][nodes][trimesh][dsp][spectral]") {
    constexpr int midiNote = 72;
    constexpr int outputSize = 256;
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    TrimeshBlockwiseDsp dsp;
    std::vector<float> output(outputSize);

    dsp.prepare(
            mesh.get(),
            MorphPosition(0.5f, 0.5f, 0.5f),
            Vertex::Time,
            false,
            PortDomain::SpectralMagnitudeSignal);
    dsp.setFrequencyMidiNote(midiNote);
    dsp.renderPreparedHarmonicsInto({ output.data(), (int) output.size() });

    const int activeHarmonicCount = LogRegionMapping(midiNote).regionSize();
    REQUIRE(activeHarmonicCount < outputSize);
    REQUIRE(std::any_of(
            output.begin(),
            output.begin() + activeHarmonicCount,
            [](float value) { return value != 0.f; }));
    REQUIRE(std::all_of(
            output.begin() + activeHarmonicCount,
            output.end(),
            [](float value) { return value == 0.f; }));

    mesh->destroy();
}

TEST_CASE("Prepared spectral raster reuses Cycle 1 logarithmic regions",
        "[cycle-v2][nodes][trimesh][dsp][spectral][parity]") {
    constexpr int midiNote = 60;
    constexpr int outputSize = 256;
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    const MorphPosition morph(0.37f, 0.42f, 0.63f);

    TrimeshBlockwiseDsp prepared;
    prepared.prepare(
            mesh.get(),
            morph,
            Vertex::Time,
            false,
            PortDomain::SpectralMagnitudeSignal);
    prepared.prepareSampling(outputSize);
    prepared.setFrequencyMidiNote(midiNote);
    std::array<float, outputSize> actual {};
    prepared.renderPreparedHarmonicsInto({ actual.data(), outputSize });

    Rasterization::TrilinearMeshRasterizer legacy;
    legacy.setWrapsEnds(false);
    legacy.setCalcDepthDimensions(false);
    legacy.setXLimits(-0.05f, 1.05f);
    legacy.setScalingMode(Rasterization::PointScalingMode::Unipolar);
    legacy.setMorphPosition(morph);
    legacy.renderWaveformOnly(mesh.get());
    const int harmonicCount = LogRegionMapping(midiNote).regionSize();
    const Buffer<float> positions = LogRegions::getDefaultRegion(midiNote);
    REQUIRE(positions.size() == harmonicCount);
    std::array<float, outputSize> expected {};
    legacy.sampler().sampleAtIntervals(
            positions,
            { expected.data(), harmonicCount });

    REQUIRE(actual == expected);
    mesh->destroy();
}

TEST_CASE("Trimesh grid renderer uses current node parameters", "[cycle-v2][nodes][trimesh]") {
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {
                    { "yellow", "Yellow", "0.25" },
                    { "red", "Red", "0.50" },
                    { "blue", "Blue", "0.75" },
                    { "primaryAxis", "Primary Axis", "red" }
            },
            {},
            {}
    };
    TrimeshNodeModel model;

    model.syncFromNode(node);
    const auto renderData = TrimeshGridRenderService::renderGrid(model, 12, 6);
    const auto spectralRenderData = TrimeshGridRenderService::renderGrid(
            model,
            12,
            6,
            PortDomain::SpectralMagnitudeSignal);

    REQUIRE(model.getPrimaryViewAxis() == Vertex::Red);
    REQUIRE(model.getMorphPosition().time.getCurrentValue() == Catch::Approx(0.25f));
    REQUIRE(model.getMorphPosition().red.getCurrentValue() == Catch::Approx(0.50f));
    REQUIRE(model.getMorphPosition().blue.getCurrentValue() == Catch::Approx(0.75f));
    REQUIRE(renderData.rows == 12);
    REQUIRE(renderData.columns == 6);
    REQUIRE(renderData.slice.size() == 12);
    REQUIRE(renderData.surface.size() == 72);
    REQUIRE(renderData.canDrawSurface());
    REQUIRE(renderData.domain == PortDomain::TimeSignal);
    REQUIRE(renderData.cyclic);
    REQUIRE(spectralRenderData.domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE_FALSE(spectralRenderData.cyclic);

    const auto vertexParameters = model.getSelectedVertexParameters();
    const auto vertexMarkers = model.getVertexMarkers();
    REQUIRE(vertexParameters.size() == 6);
    REQUIRE(std::all_of(
            vertexParameters.begin(),
            vertexParameters.end(),
            [](const TrimeshVertexParameter& parameter) {
                return !parameter.enabled;
            }));
    REQUIRE_FALSE(vertexMarkers.empty());

    REQUIRE(model.selectVertex(model.currentMesh().getVerts().front()));
    const auto selectedVertexParameters = model.getSelectedVertexParameters();
    REQUIRE(selectedVertexParameters.size() == 6);
    REQUIRE(selectedVertexParameters[0].id == "vertex.time");
    REQUIRE(selectedVertexParameters[1].id == "vertex.red");
    REQUIRE(selectedVertexParameters[2].id == "vertex.blue");
    REQUIRE(selectedVertexParameters[3].id == "vertex.phase");
    REQUIRE(selectedVertexParameters[4].id == "vertex.amp");
    REQUIRE(selectedVertexParameters[5].id == "vertex.curve");

    for (const auto& parameter : selectedVertexParameters) {
        REQUIRE(parameter.enabled);
        REQUIRE(parameter.value >= parameter.minimum);
        REQUIRE(parameter.value <= parameter.maximum);
    }
}

TEST_CASE("Trimesh node model exposes selected cube vertices for the side panel preview", "[cycle-v2][nodes][trimesh]") {
    Node node = NodeGraph::createDemoGraph().getNodes().front();
    TrimeshNodeModel model;

    model.syncFromNode(node);

    auto previewVertices = model.getSelectedCubePreviewVertices();

    REQUIRE(previewVertices.size() == 8);
    REQUIRE(std::none_of(
            previewVertices.begin(),
            previewVertices.end(),
            [](const auto& vertex) { return vertex.selected; }));

    REQUIRE(model.selectVertex(model.currentMesh().getVerts().front()));
    previewVertices = model.getSelectedCubePreviewVertices();

    bool hasSelectedVertex {};
    bool hasLowTime {};
    bool hasHighTime {};
    bool hasLowRed {};
    bool hasHighRed {};
    bool hasLowBlue {};
    bool hasHighBlue {};

    for (const auto& vertex : previewVertices) {
        hasSelectedVertex = hasSelectedVertex || vertex.selected;
        hasLowTime = hasLowTime || vertex.time == Catch::Approx(0.f);
        hasHighTime = hasHighTime || vertex.time == Catch::Approx(1.f);
        hasLowRed = hasLowRed || vertex.red == Catch::Approx(0.f);
        hasHighRed = hasHighRed || vertex.red == Catch::Approx(1.f);
        hasLowBlue = hasLowBlue || vertex.blue == Catch::Approx(0.f);
        hasHighBlue = hasHighBlue || vertex.blue == Catch::Approx(1.f);
    }

    REQUIRE(hasSelectedVertex);
    REQUIRE(hasLowTime);
    REQUIRE(hasHighTime);
    REQUIRE(hasLowRed);
    REQUIRE(hasHighRed);
    REQUIRE(hasLowBlue);
    REQUIRE(hasHighBlue);
}

TEST_CASE("Trimesh selection remains empty or explicit while morph position changes",
        "[cycle-v2][nodes][trimesh][selection]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh,
            "mesh",
            {}));
    GraphEditor editor;
    TrimeshNodeModel model;

    model.syncFromNode(*graph.findNode("mesh"));
    REQUIRE(model.getSelectedVertexIndex() == -1);
    REQUIRE(model.getSelectedVertexParameters().size() == 6);
    REQUIRE_FALSE(model.getSelectedVertexParameters().front().enabled);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "yellow", "Yellow", "0.8").succeeded());
    model.syncFromNode(*graph.findNode("mesh"));
    REQUIRE(model.getSelectedVertexIndex() == -1);
    REQUIRE(model.getSelectedVertexParameters().size() == 6);
    REQUIRE_FALSE(model.getSelectedVertexParameters().front().enabled);

    Vertex* selected = model.currentMesh().getVerts().front();
    REQUIRE(model.selectVertex(selected));
    const int selectedIndex = model.getSelectedVertexIndex();
    REQUIRE(selectedIndex >= 0);
    auto selectedState = std::make_unique<DynamicObject>();
    selectedState->setProperty("selectedVertexId", selectedIndex);
    REQUIRE(GraphNodeStateEditor().setNodeEditorState(
            graph, "mesh", var(selectedState.release())).succeeded());

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "red", "Red", "0.2").succeeded());
    model.syncFromNode(*graph.findNode("mesh"));
    REQUIRE(model.getSelectedVertexIndex() == selectedIndex);
    REQUIRE(model.currentMesh().getVerts()[(size_t) selectedIndex] == selected);
}

TEST_CASE("Trimesh morph gesture ignores stale selection snapshots",
        "[cycle-v2][nodes][trimesh][selection][morph]") {
    ScopedJuceInitialiser_GUI juce;
    Node selectedNode = GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh,
            "mesh",
            {});
    selectedNode.editorState = selectedVertexEditorState(2);
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(selectedNode, 32, 8);

    const int selectedVertex = bridge.selectedVertexIndexForPanel();
    const auto selectedParameters = bridge.getModel().getSelectedVertexParameters();
    REQUIRE(selectedVertex == 2);
    REQUIRE(selectedParameters.size() == 6);

    Node stalePresentation = selectedNode;
    stalePresentation.editorState = var();
    bridge.setMorphEditGestureActive(true);
    for (const float value : { 0.35f, 0.75f }) {
        for (auto& parameter : stalePresentation.parameters) {
            if (parameter.id == "yellow") {
                parameter.value = String(value, 6);
            }
        }
        bridge.syncFromNode(stalePresentation, 32, 8);
        REQUIRE(bridge.selectedVertexIndexForPanel() == selectedVertex);

        const auto currentParameters = bridge.getModel().getSelectedVertexParameters();
        REQUIRE(currentParameters.size() == selectedParameters.size());
        for (size_t i = 0; i < selectedParameters.size(); ++i) {
            REQUIRE(currentParameters[i].id == selectedParameters[i].id);
            REQUIRE(currentParameters[i].value
                    == Catch::Approx(selectedParameters[i].value));
        }
    }
    bridge.setMorphEditGestureActive(false);
    bridge.syncFromNode(stalePresentation, 32, 8);
    REQUIRE(bridge.selectedVertexIndexForPanel() == -1);
}

TEST_CASE("Trimesh click selection survives a repaint before pointer up",
        "[cycle-v2][nodes][trimesh][selection][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    auto authoredMesh = TrimeshMeshFactory::createDefaultMesh("SelectionRepaint");
    node.model = TrimeshNodeModelState::copyOf(*authoredMesh, 2);
    authoredMesh->destroy();
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    Component* host = bridge.getPanel2DHostComponent();
    host->setBounds(0, 0, 640, 280);
    host->addToDesktop(ComponentPeer::windowIsTemporary);
    host->setVisible(true);
    bridge.syncFromNode(node, 320, 96);
    const auto snapshot = bridge.getInteractor2D().rasterizerSnapshot();
    REQUIRE(snapshot.intercepts().size() >= 2);
    const Intercept& intercept = snapshot.intercepts()[snapshot.intercepts().size() / 2];
    const Point<float> position(
            bridge.getPanel2D().sx(intercept.x),
            bridge.getPanel2D().sy(intercept.y));

    int completedSelections {};
    bridge.setMeshEditedCallback([&](TrimeshMeshEditEvent event) {
        if (event.selectionOnly && event.gestureComplete) {
            ++completedSelections;
        }
    });
    auto move = panelMouseEvent(*host, position, {}, position, false);
    host->mouseMove(move);
    auto down = panelMouseEvent(
            *host, position, ModifierKeys::leftButtonModifier, position, false);
    host->mouseDown(down);
    const int selected = bridge.selectedVertexIndexForPanel();
    REQUIRE(selected >= 0);
    const auto parameters = bridge.getModel().getSelectedVertexParameters();

    bridge.syncFromNode(node, 320, 96);
    REQUIRE(bridge.selectedVertexIndexForPanel() == selected);
    REQUIRE(bridge.getModel().getSelectedVertexParameters()[3].value
            == Catch::Approx(parameters[3].value));

    auto up = panelMouseEvent(*host, position, {}, position, false);
    host->mouseUp(up);
    REQUIRE(completedSelections == 1);
    REQUIRE(bridge.selectedVertexIndexForPanel() == selected);
}

TEST_CASE("Primary Trimesh morph rebuilds only the displayed slice",
        "[cycle-v2][nodes][trimesh][morph][complexity]") {
    ScopedJuceInitialiser_GUI juce;
    const auto graph = TestSupport::authoredTrimeshGraph();
    Node node = *graph.findNode("mesh");
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 128, 64);
    const auto initial = bridge.getDataSource().getRenderCounters();
    const std::vector<float> initialSurface = bridge.getRenderData().surface;

    for (auto& parameter : node.parameters) {
        if (parameter.id == "yellow") {
            parameter.value = "0.73";
        }
    }
    bridge.syncFromNode(node, 128, 64);
    const auto primaryMorph = bridge.getDataSource().getRenderCounters();

    REQUIRE(primaryMorph.sliceRebuilds == initial.sliceRebuilds + 1);
    REQUIRE(primaryMorph.surfaceRebuilds == initial.surfaceRebuilds);
    REQUIRE(bridge.getRenderData().surface == initialSurface);

    for (auto& parameter : node.parameters) {
        if (parameter.id == "red") {
            parameter.value = "0.27";
        }
    }
    bridge.syncFromNode(node, 128, 64);
    const auto depthMorph = bridge.getDataSource().getRenderCounters();

    REQUIRE(depthMorph.sliceRebuilds == primaryMorph.sliceRebuilds + 1);
    REQUIRE(depthMorph.surfaceRebuilds == primaryMorph.surfaceRebuilds + 1);
}

TEST_CASE("Playback cursor updates leave Trimesh geometry and surfaces untouched",
        "[cycle-v2][nodes][trimesh][playback-cursor][complexity]") {
    ScopedJuceInitialiser_GUI juce;
    const auto graph = TestSupport::authoredTrimeshGraph();
    const auto& node = *graph.findNode("mesh");
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 128, 64);
    const auto initial = bridge.getDataSource().getRenderCounters();
    const auto surface = bridge.getRenderData().surface;
    PlaybackCursorFrame frame;
    frame.count = 1;
    for (const float time : { 0.2f, 0.8f, 0.3f }) {
        frame.voices[0].setMorph({ time, 0.5f, 0.5f });
        bridge.getPanel3D().setPlaybackCursors(frame);
    }
    const auto after = bridge.getDataSource().getRenderCounters();
    REQUIRE(after.sliceRebuilds == initial.sliceRebuilds);
    REQUIRE(after.surfaceRebuilds == initial.surfaceRebuilds);
    REQUIRE(bridge.getRenderData().surface == surface);
}

TEST_CASE("Trimesh node model exposes explicit derived revisions", "[cycle-v2][nodes][trimesh]") {
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    TrimeshNodeModel model;

    model.syncFromNode(node);
    const TrimeshDerivedRevisions initial = model.getDerivedRevisions();

    node.editorState = selectedVertexEditorState(2);
    model.syncFromNode(node);
    const TrimeshDerivedRevisions selected = model.getDerivedRevisions();

    REQUIRE(selected.aggregate > initial.aggregate);
    REQUIRE(selected.selectedControl > initial.selectedControl);
    REQUIRE(selected.meshContent == initial.meshContent);
    REQUIRE(selected.sliceRasterization == initial.sliceRasterization);
    REQUIRE(selected.interceptsRails == initial.interceptsRails);
    REQUIRE(selected.columns3D == initial.columns3D);
    REQUIRE(selected.compactPreview == initial.compactPreview);
    REQUIRE(selected.dspPrep == initial.dspPrep);

    node.parameters.push_back({ "yellow", "Yellow", "0.72" });
    model.syncFromNode(node);
    const TrimeshDerivedRevisions morphed = model.getDerivedRevisions();

    REQUIRE(morphed.aggregate > selected.aggregate);
    REQUIRE(morphed.meshContent == selected.meshContent);
    REQUIRE(morphed.selectedControl == selected.selectedControl);
    REQUIRE(morphed.sliceRasterization > selected.sliceRasterization);
    REQUIRE(morphed.interceptsRails > selected.interceptsRails);
    REQUIRE(morphed.columns3D == selected.columns3D);
    REQUIRE(morphed.compactPreview == selected.compactPreview);
    REQUIRE(morphed.dspPrep == selected.dspPrep);

    node.parameters.push_back({ "red", "Red", "0.31" });
    model.syncFromNode(node);
    const TrimeshDerivedRevisions depthMorphed = model.getDerivedRevisions();

    REQUIRE(depthMorphed.sliceRasterization > morphed.sliceRasterization);
    REQUIRE(depthMorphed.interceptsRails > morphed.interceptsRails);
    REQUIRE(depthMorphed.columns3D > morphed.columns3D);
    REQUIRE(depthMorphed.compactPreview > morphed.compactPreview);
    REQUIRE(depthMorphed.dspPrep > morphed.dspPrep);

    auto editedMesh = TrimeshMeshFactory::createDefaultMesh("RevisionMesh");
    editedMesh->getVerts()[2]->values[Vertex::Amp] = 0.17f;
    node.model = TrimeshNodeModelState::copyOf(*editedMesh, 2);
    editedMesh->destroy();
    model.syncFromNode(node);
    const TrimeshDerivedRevisions edited = model.getDerivedRevisions();

    REQUIRE(edited.aggregate > depthMorphed.aggregate);
    REQUIRE(edited.meshContent > depthMorphed.meshContent);
    REQUIRE(edited.selectedControl > depthMorphed.selectedControl);
    REQUIRE(edited.sliceRasterization > depthMorphed.sliceRasterization);
    REQUIRE(edited.interceptsRails > depthMorphed.interceptsRails);
    REQUIRE(edited.columns3D > depthMorphed.columns3D);
    REQUIRE(edited.compactPreview > depthMorphed.compactPreview);
    REQUIRE(edited.dspPrep > depthMorphed.dspPrep);
}

TEST_CASE("Trimesh node model applies one complete topology snapshot", "[cycle-v2][nodes][trimesh]") {
    auto authored = TrimeshMeshFactory::createDefaultMesh("AuthoredNodeMesh");
    authored->getVerts()[0]->values[Vertex::Time] = 0.03f;
    authored->getVerts()[0]->values[Vertex::Red] = 0.04f;
    authored->getVerts()[0]->values[Vertex::Blue] = 0.05f;
    authored->getVerts()[0]->values[Vertex::Amp] = 0.11f;
    authored->getVerts()[0]->values[Vertex::Phase] = 0.22f;
    authored->getVerts()[2]->values[Vertex::Amp] = 0.77f;
    authored->getVerts()[2]->values[Vertex::Curve] = 0.88f;
    const auto topology = TrimeshNodeModelState::copyOf(*authored, 2);
    authored->destroy();
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {},
            topology,
            selectedVertexEditorState(0)
    };
    TrimeshNodeModel model;

    model.syncFromNode(node);
    const auto firstVertexParameters = model.getSelectedVertexParameters();

    REQUIRE(firstVertexParameters.size() == 6);
    REQUIRE(firstVertexParameters[0].value == Catch::Approx(0.03f));
    REQUIRE(firstVertexParameters[1].value == Catch::Approx(0.04f));
    REQUIRE(firstVertexParameters[2].value == Catch::Approx(0.05f));
    REQUIRE(firstVertexParameters[3].value == Catch::Approx(0.22f));
    REQUIRE(firstVertexParameters[4].value == Catch::Approx(0.11f));

    const auto explicitSecondVertexParameters = model.getVertexParametersForIndex(2);
    REQUIRE(explicitSecondVertexParameters.size() == 6);
    REQUIRE(explicitSecondVertexParameters[4].value == Catch::Approx(0.77f));
    REQUIRE(explicitSecondVertexParameters[5].value == Catch::Approx(0.88f));
    REQUIRE(model.getVertexParametersForIndex(-1).empty());
    REQUIRE(model.getVertexParametersForIndex(999).empty());

    node.editorState = selectedVertexEditorState(2);
    model.syncFromNode(node);
    const auto secondVertexParameters = model.getSelectedVertexParameters();

    REQUIRE(secondVertexParameters.size() == 6);
    REQUIRE(secondVertexParameters[4].value == Catch::Approx(0.77f));
    REQUIRE(secondVertexParameters[5].value == Catch::Approx(0.88f));
}

TEST_CASE("Trimesh node model replaces equal-revision snapshots from another document",
        "[cycle-v2][nodes][trimesh][presets]") {
    auto populated = TrimeshMeshFactory::createDefaultMesh("PopulatedPresetMesh");
    Mesh empty("EmptyPresetMesh");
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "phaseLayer1", {});
    node.model = TrimeshNodeModelState::copyOf(*populated, 1);
    TrimeshNodeModel model;

    model.syncFromNode(node);
    REQUIRE(model.getMeshForPanel().getNumVerts() == populated->getNumVerts());

    node.model = TrimeshNodeModelState::copyOf(empty, 1);
    model.syncFromNode(node);
    REQUIRE(model.getMeshForPanel().getNumVerts() == 0);

    empty.destroy();
    populated->destroy();
}

TEST_CASE("Trimesh node model preserves live mesh pointers for equivalent publications",
        "[cycle-v2][nodes][trimesh][interaction]") {
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshNodeModel model;

    model.syncFromNode(node);
    Vertex* liveVertex = model.getMeshForPanel().getVerts().front();
    liveVertex->values[Vertex::Amp] = 0.15441218f;
    model.markMeshEdited();
    node.model = TrimeshNodeModelState::copyOf(model.getMeshForPanel(), 2);

    REQUIRE_FALSE(model.syncFromNode(node));
    REQUIRE(model.getMeshForPanel().getVerts().front() == liveVertex);

    auto changedMesh = TrimeshMeshFactory::createDefaultMesh("Cycle2TrimeshNode");
    changedMesh->getVerts().front()->values[Vertex::Amp] = 0.17f;
    node.model = TrimeshNodeModelState::copyOf(*changedMesh, 3);
    changedMesh->destroy();

    REQUIRE(model.syncFromNode(node));
    REQUIRE(model.getMeshForPanel().getVerts().front()->values[Vertex::Amp]
            == Catch::Approx(0.17f));
}

TEST_CASE("Trimesh guide attachment menu lists document Guide resources", "[cycle-v2][nodes][trimesh]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    REQUIRE(GuideGraphEditor().createGuideCurve(graph).succeeded());
    REQUIRE(GuideGraphEditor().createGuideCurve(graph).succeeded());
    REQUIRE(GuideGraphEditor().assignGuideCurveToMeshComponent(
            graph,
            "guide2",
            "waveMesh",
            2,
            "amp").succeeded());

    const auto items = TrimeshGuideAttachmentMenu::itemsFor(
            graph,
            "waveMesh",
            2,
            "amp");

    REQUIRE(items.size() == 4);
    REQUIRE(items[0].label == "detach");
    REQUIRE(items[0].detach);
    REQUIRE(items[1].label == "new...");
    REQUIRE(items[1].createNew);
    REQUIRE(items[2].label == "G1");
    REQUIRE(items[2].guideId == "guide1");
    REQUIRE_FALSE(items[2].attached);
    REQUIRE(items[3].label == "G2");
    REQUIRE(items[3].guideId == "guide2");
    REQUIRE(items[3].attached);
    REQUIRE(GuideGraphEditor().detachGuideCurveFromMeshComponent(
            graph, "waveMesh", 2, "amp").succeeded());
    REQUIRE(graph.getGuideAssignments().empty());
}

TEST_CASE("Trimesh guide attachment target resolves vertex owners directly", "[cycle-v2][nodes][trimesh]") {
    const NodeGraph graph = NodeGraph::createDemoGraph();
    const Node* mesh = graph.findNode("waveMesh");
    REQUIRE(mesh != nullptr);

    const auto targets = TrimeshGuideAttachmentTarget::cubeTargetsForVertex(*mesh, 2, "phase");
    REQUIRE(targets.size() == 1);
    REQUIRE(targets.front().cubeIndex == 0);
    REQUIRE(targets.front().field == GuideCurveField::Phase);
    REQUIRE(TrimeshGuideAttachmentTarget::guideField("amp") == GuideCurveField::Amplitude);
    REQUIRE(TrimeshGuideAttachmentTarget::guideField("curve") == GuideCurveField::Curve);
}

TEST_CASE("Unknown Guide attachment fields cannot detach a Trimesh Curve guide",
        "[cycle-v2][nodes][trimesh][guide][validation]") {
    NodeGraph graph;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "waveMesh", {});
    auto authoredMesh = TrimeshMeshFactory::createDefaultMesh("GuideFieldValidation");
    node.model = TrimeshNodeModelState::copyOf(*authoredMesh, 1);
    authoredMesh->destroy();
    graph.addNode(std::move(node));
    GuideGraphEditor editor;
    REQUIRE(editor.createGuideCurve(graph).succeeded());
    REQUIRE(editor.assignGuideCurveToMeshComponent(
            graph, "guide1", "waveMesh", 2, "curve").succeeded());
    const Node* mesh = graph.findNode("waveMesh");
    REQUIRE(mesh != nullptr);
    REQUIRE(graph.getGuideAssignments().size() == 1);
    const uint64_t revision = graph.getRevision();

    for (const String field : { String(), String("unknown"), String("vertex.curve") }) {
        CAPTURE(field);
        REQUIRE(TrimeshGuideAttachmentTarget::cubeTargetsForVertex(*mesh, 2, field).empty());
        REQUIRE(MeshGuideAttachmentTarget::cubeTargetsForSelection(*mesh, 2, field).empty());
        REQUIRE_FALSE(editor.detachGuideCurveFromMeshComponent(
                graph, "waveMesh", 2, field).succeeded());
        REQUIRE(graph.getRevision() == revision);
        REQUIRE(graph.getGuideAssignments().size() == 1);
        REQUIRE(graph.getGuideAssignments().front().guideId == "guide1");
        REQUIRE(graph.getGuideAssignments().front().target.field == GuideCurveField::Curve);
    }
}

TEST_CASE("Trimesh node model selects vertices by phase and amplitude", "[cycle-v2][nodes][trimesh]") {
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    TrimeshNodeModel model;

    model.syncFromNode(node);
    const int vertexIndex = model.findNearestVertexIndexForPhaseAmp(0.18f, 0.82f);

    REQUIRE(vertexIndex >= 0);

    node.editorState = selectedVertexEditorState(vertexIndex);
    model.syncFromNode(node);
    REQUIRE(model.getSelectedVertexIndex() == vertexIndex);

    const auto vertexMarkers = model.getVertexMarkers();
    REQUIRE(vertexMarkers[(size_t) vertexIndex].selected);
}

TEST_CASE("Trimesh node model resolves a default selected vertex for parameter edits", "[cycle-v2][nodes][trimesh]") {
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {
                    { "yellow", "Yellow", "0.35" },
                    { "red", "Red", "0.55" },
                    { "blue", "Blue", "0.65" }
            },
            {},
            {}
    };
    TrimeshNodeModel model;

    model.syncFromNode(node);
    const int resolvedVertexIndex = model.getResolvedSelectedVertexIndex();

    REQUIRE(resolvedVertexIndex >= 0);
    REQUIRE(model.getSelectedVertexIndex() == -1);

    node.editorState = selectedVertexEditorState(resolvedVertexIndex);
    model.syncFromNode(node);

    REQUIRE(model.getResolvedSelectedVertexIndex() == resolvedVertexIndex);
    REQUIRE(model.getSelectedVertexIndex() == resolvedVertexIndex);
}

TEST_CASE("Trimesh gridwise DSP renders independent morph columns", "[cycle-v2][nodes][trimesh]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    TrimeshGridwiseDsp dsp;

    const auto columns = dsp.renderColumns(
            *mesh,
            MorphPosition(0.5f, 0.5f, 0.5f),
            Vertex::Time,
            4,
            8,
            PortDomain::SpectralMagnitudeSignal,
            ChannelLayout::Mono);

    REQUIRE(columns.size() == 4);
    REQUIRE(columns.front().signal.domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(columns.front().signal.block.samples.size() == 8);
    REQUIRE(columns.front().morph.time.getCurrentValue() == Catch::Approx(0.f));
    REQUIRE(columns.back().morph.time.getCurrentValue() == Catch::Approx(1.f));
    REQUIRE(columns.front().signal.block.samples != columns.back().signal.block.samples);

    mesh->destroy();
}

TEST_CASE("Trimesh spectral traversal columns receive deterministic distinct Guide noise",
        "[cycle-v2][nodes][trimesh][guide][grid]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("NoisyGuideGrid");
    REQUIRE(mesh != nullptr);
    mesh->getCubes().front()->guideCurveAt(Vertex::Amp) = 0;
    mesh->getCubes().front()->guideCurveGainAt(Vertex::Amp) = 0.25f;

    GuideCurveResource guide;
    guide.id = "noise";
    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({
            { 1, 0.05f, 0.5f, 1.f },
            { 2, 0.95f, 0.5f, 1.f }
    }));
    guide.model = CurveNodeModelState::copyOf(curve, 2);
    guide.noise = 0.4f;

    GuideCurveSnapshotProvider provider;
    REQUIRE(provider.addGuide(guide));

    constexpr int columnCount = 4;
    constexpr int rowCount = 64;
    std::vector<float> plainValues(columnCount * rowCount);
    std::vector<float> firstValues(columnCount * rowCount);
    std::vector<float> repeatedValues(columnCount * rowCount);
    TrimeshGridwiseDsp plain;
    TrimeshGridwiseDsp guided;
    guided.setGuideCurveProvider(&provider);

    const MorphPosition center(0.5f, 0.5f, 0.5f);
    REQUIRE(plain.renderColumnsInto(
            *mesh,
            center,
            Vertex::Red,
            columnCount,
            Buffer<float>(plainValues.data(), (int) plainValues.size()),
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE(guided.renderColumnsInto(
            *mesh,
            center,
            Vertex::Red,
            columnCount,
            Buffer<float>(firstValues.data(), (int) firstValues.size()),
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE(guided.renderColumnsInto(
            *mesh,
            center,
            Vertex::Red,
            columnCount,
            Buffer<float>(repeatedValues.data(), (int) repeatedValues.size()),
            PortDomain::SpectralMagnitudeSignal));

    REQUIRE(firstValues == repeatedValues);

    double adjacentNoiseDifference {};
    for (int row = 0; row < rowCount; ++row) {
        const float firstNoise = firstValues[(size_t) row] - plainValues[(size_t) row];
        const float secondNoise = firstValues[(size_t) rowCount + (size_t) row]
                - plainValues[(size_t) rowCount + (size_t) row];
        adjacentNoiseDifference += std::abs(firstNoise - secondNoise);
    }
    REQUIRE(adjacentNoiseDifference > 0.01);

    const std::array<MorphPosition, columnCount> heldMorphs {
            MorphPosition(1.f, 0.5f, 0.5f), MorphPosition(1.f, 0.5f, 0.5f),
            MorphPosition(1.f, 0.5f, 0.5f), MorphPosition(1.f, 0.5f, 0.5f)
    };
    REQUIRE(guided.renderMorphColumnsInto(*mesh, heldMorphs.data(), Vertex::Time,
            columnCount, Buffer<float>(firstValues.data(), (int) firstValues.size()),
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE_FALSE(std::equal(firstValues.begin(), firstValues.begin() + rowCount,
            firstValues.begin() + rowCount));

    mesh->destroy();
}

TEST_CASE(
        "Trimesh gridwise DSP renders directly into prepared traversal storage",
        "[cycle-v2][nodes][trimesh][complexity]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    const MorphPosition center(0.5f, 0.5f, 0.5f);
    TrimeshGridwiseDsp owningDsp;
    TrimeshGridwiseDsp directDsp;
    owningDsp.setCyclic(false);
    directDsp.setCyclic(false);

    const auto columns = owningDsp.renderColumns(
            *mesh,
            center,
            Vertex::Time,
            4,
            8,
            PortDomain::SpectralMagnitudeSignal,
            ChannelLayout::Mono);
    std::vector<float> directValues(32);
    directDsp.prepare(
            *mesh,
            center,
            Vertex::Time,
            4,
            8,
            PortDomain::SpectralMagnitudeSignal);
    REQUIRE(directDsp.counters().sliceCount == 0);
    REQUIRE(directDsp.renderColumnsInto(
            *mesh,
            center,
            Vertex::Time,
            4,
            Buffer<float>(directValues.data(), (int) directValues.size()),
            PortDomain::SpectralMagnitudeSignal));

    std::vector<float> owningValues;
    for (const auto& column : columns) {
        owningValues.insert(
                owningValues.end(),
                column.signal.block.samples.begin(),
                column.signal.block.samples.end());
    }

    REQUIRE(directValues == owningValues);
    REQUIRE(directDsp.counters().sliceCount == 4);
    REQUIRE(directDsp.counters().bakeCount == 4);
    mesh->destroy();
}

TEST_CASE("Diagnostic trimesh grids match prewarmed grids without preparation bakes",
        "[cycle-v2][nodes][trimesh][complexity][parity]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh();
    const MorphPosition center(0.37f, 0.42f, 0.63f);
    constexpr size_t columnCount = 64;
    constexpr size_t rowCount = 128;

    for (const PortDomain domain : {
            PortDomain::TimeSignal,
            PortDomain::SpectralMagnitudeSignal,
            PortDomain::SpectralPhaseSignal
    }) {
        TrimeshGridwiseDsp prewarmed;
        TrimeshGridwiseDsp diagnostic;
        prewarmed.prepare(
                *mesh, center, Vertex::Red, columnCount, rowCount, domain);
        diagnostic.prepare(
                *mesh, center, Vertex::Red, columnCount, rowCount, domain, false);
        REQUIRE(prewarmed.counters().warmupBakeCount == columnCount);
        REQUIRE(diagnostic.counters().warmupBakeCount == 0);

        std::vector<float> expected(columnCount * rowCount);
        std::vector<float> actual(columnCount * rowCount);
        REQUIRE(prewarmed.renderColumnsInto(
                *mesh,
                center,
                Vertex::Red,
                columnCount,
                { expected.data(), (int) expected.size() },
                domain));
        REQUIRE(diagnostic.renderColumnsInto(
                *mesh,
                center,
                Vertex::Red,
                columnCount,
                { actual.data(), (int) actual.size() },
                domain));
        REQUIRE(actual == expected);
        REQUIRE(prewarmed.counters().bakeCount == columnCount);
        REQUIRE(diagnostic.counters().bakeCount == columnCount);
    }

    mesh->destroy();
}

TEST_CASE("Trimesh panel data source adapts node grid data to Panel3D columns", "[cycle-v2][nodes][trimesh]") {
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {
                    { "yellow", "Yellow", "0.25" },
                    { "red", "Red", "0.50" },
                    { "blue", "Blue", "0.75" },
                    { "primaryAxis", "Primary Axis", "yellow" }
            },
            {},
            {}
    };
    TrimeshNodeModel model;
    TrimeshPanelDataSource source;

    model.syncFromNode(node);
    source.rebuild(model, 16, 5);

    const auto& columns = source.getColumns();
    Buffer<float> columnArray = source.getColumnArray();

    REQUIRE(columns.size() == 5);
    REQUIRE(columnArray.size() == 80);
    REQUIRE(columns.front().size() == 16);
    REQUIRE(columns.front().x == Catch::Approx(0.f));
    REQUIRE(columns.back().x == Catch::Approx(1.f));
    REQUIRE(columns.front().get() == columnArray.get());
    REQUIRE(columns.back().get() == columnArray.get() + 64);
}

TEST_CASE("Spectral partials sample the 3D grid column at the morph position",
        "[cycle-v2][nodes][trimesh][expanded][spectral]") {
    Node node { "mesh", NodeKind::TrilinearMesh, {}, {}, {}, {}, {} };
    TrimeshNodeModel model;
    TrimeshPanelDataSource source;
    model.syncFromNode(node);
    for (const PortDomain domain : {
            PortDomain::SpectralMagnitudeSignal,
            PortDomain::SpectralPhaseSignal }) {
        source.rebuild(
                model,
                16,
                5,
                TrimeshRenderProfile::fromDomain(domain),
                48,
                model.getPrimaryViewAxis());

        std::vector<float> partials;
        int midiNote {};
        REQUIRE(source.copyColumnAtMorph(0.49f, partials, midiNote));
        const Column& middle = source.getColumns()[2];
        REQUIRE(midiNote == middle.midiKey);
        REQUIRE(partials.size() == (size_t) middle.size());
        REQUIRE(std::equal(partials.begin(), partials.end(), middle.get()));

        REQUIRE(source.copyColumnAtMorph(1.f, partials, midiNote));
        const Column& last = source.getColumns().back();
        REQUIRE(midiNote == last.midiKey);
        REQUIRE(midiNote != middle.midiKey);
        REQUIRE(std::equal(partials.begin(), partials.end(), last.get()));
    }
    REQUIRE(source.getRenderCounters().surfaceRebuilds == 2);
}

TEST_CASE("Trimesh Panel3D reads node-backed columns through lib data retriever", "[cycle-v2][nodes][trimesh]") {
    ScopedJuceInitialiser_GUI juce;
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 12, 4);
    auto& panel = bridge.getPanel3D();
    auto& source = bridge.getDataSource();

    REQUIRE(panel.shouldDrawGrid());
    REQUIRE(panel.getColumns().size() == 4);
    REQUIRE(panel.getColumns().front().size() == 12);
    REQUIRE(&panel.getGridLock() == &source.getGridLock());
}

TEST_CASE("Expanded spectral magnitude uses only stepped Panel3D rows",
        "[cycle-v2][nodes][trimesh][surface]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    TrimeshPanel3D& panel = bridge.getPanel3D();
    ScalarSurfaceMaterial material;

    bridge.setDisplayDomain(PortDomain::SpectralMagnitudeSignal);
    REQUIRE(panel.shouldStepSurfaceRows());
    REQUIRE_FALSE(panel.getScalarSurfaceMaterial(material));

    bridge.setDisplayDomain(PortDomain::SpectralPhaseSignal);
    REQUIRE_FALSE(panel.shouldStepSurfaceRows());
    REQUIRE(panel.getScalarSurfaceMaterial(material));
}

TEST_CASE("Trimesh panel bridge binds Panel3D interactor and rasterizer", "[cycle-v2][nodes][trimesh]") {
    ScopedJuceInitialiser_GUI juce;
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {
                    { "yellow", "Yellow", "0.15" },
                    { "red", "Red", "0.35" },
                    { "blue", "Blue", "0.65" },
                    { "primaryAxis", "Primary Axis", "blue" }
            },
            {},
            {}
    };
    TrimeshPanelBridge bridge;

    bridge.syncFromNode(node, 10, 3);

    REQUIRE(bridge.getPanel3D().getInteractor().get() == &bridge.getInteractor3D());
    REQUIRE(bridge.getInteractor3D().hasRasterizer());
    REQUIRE(bridge.getDataSource().getColumns().size() == 3);
    REQUIRE(bridge.getDataSource().getColumns().front().size() == 10);
}

TEST_CASE("Trimesh panel bridge clears interaction pointers only for mesh replacement",
        "[cycle-v2][nodes][trimesh][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;

    bridge.syncFromNode(node, 10, 3);
    Vertex* liveVertex = bridge.getModel().getMeshForPanel().getVerts().front();
    bridge.getInteractor2D().getSelected().push_back(liveVertex);
    node.model = TrimeshNodeModelState::copyOf(bridge.getModel().getMeshForPanel(), 2);

    bridge.syncFromNode(node, 10, 3);
    REQUIRE(bridge.getInteractor2D().getSelected().size() == 1);
    REQUIRE(bridge.getInteractor2D().getSelected().front() == liveVertex);

    auto changedMesh = TrimeshMeshFactory::createDefaultMesh("Cycle2TrimeshNode");
    changedMesh->getVerts().front()->values[Vertex::Amp] = 0.17f;
    node.model = TrimeshNodeModelState::copyOf(*changedMesh, 3);
    changedMesh->destroy();

    bridge.syncFromNode(node, 10, 3);
    REQUIRE(bridge.getInteractor2D().getSelected().empty());
}

TEST_CASE("Hosted Trimesh point drag defers mesh replacement across publications",
        "[cycle-v2][nodes][trimesh][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    auto sourceMesh = TrimeshMeshFactory::createDefaultMesh("hosted-drag-test");
    node.model = TrimeshNodeModelState::copyOf(*sourceMesh, 2);
    sourceMesh->destroy();
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    Component* host = bridge.getPanel2DHostComponent();
    host->setBounds(0, 0, 640, 280);
    host->addToDesktop(ComponentPeer::windowIsTemporary);
    host->setVisible(true);
    bridge.syncFromNode(node, 320, 96);

    const auto preparedGuides = [&bridge] {
        PreparedTrimeshGuides guides;
        guides.mesh = std::shared_ptr<Mesh>(new Mesh(), [](Mesh* mesh) {
            mesh->destroy();
            delete mesh;
        });
        guides.mesh->deepCopy(&bridge.getModel().getMeshForPanel());
        guides.provider = std::make_shared<GuideCurveSnapshotProvider>();
        return guides;
    };
    int publicationCount = 0;
    int replacementCount = 0;
    bridge.setMeshEditedCallback([&](TrimeshMeshEditEvent) {
        ++publicationCount;
        replacementCount += bridge.applyPreparedGuides(preparedGuides()) ? 1 : 0;
    });

    auto snapshot = bridge.getInteractor2D().rasterizerSnapshot();
    REQUIRE(snapshot.intercepts().size() >= 2);
    const Intercept& intercept = snapshot.intercepts()[snapshot.intercepts().size() / 2];
    const Point<float> source(
            bridge.getPanel2D().sx(intercept.x),
            bridge.getPanel2D().sy(intercept.y));
    auto move = panelMouseEvent(*host, source, {}, source, false);
    host->mouseMove(move);
    auto down = panelMouseEvent(
            *host,
            source,
            ModifierKeys::leftButtonModifier,
            source,
            false);
    host->mouseDown(down);

    auto& selected = bridge.getInteractor2D().getSelected();
    REQUIRE(selected.size() == 1);
    Vertex* gestureVertex = selected.front();
    const float initialPhase = gestureVertex->values[Vertex::Phase];
    const int selectedVertexIndex = bridge.selectedVertexIndexForPanel();
    Point<float> destination = source;
    for (int step = 1; step <= 12; ++step) {
        destination = source.translated(3.f * step, -2.f * step);
        auto drag = panelMouseEvent(
                *host,
                destination,
                ModifierKeys::leftButtonModifier,
                source,
                true);
        host->mouseDrag(drag);
        MessageManager::getInstance()->runDispatchLoopUntil(40);

        REQUIRE(selected.size() == 1);
        REQUIRE(selected.front() == gestureVertex);
        REQUIRE(bridge.selectedVertexIndexForPanel() == selectedVertexIndex);
        REQUIRE(replacementCount == 0);
    }
    auto up = panelMouseEvent(*host, destination, {}, source, true);
    host->mouseUp(up);

    REQUIRE(publicationCount >= 3);
    REQUIRE(selected.size() == 1);
    REQUIRE(selected.front() == gestureVertex);
    REQUIRE(gestureVertex->values[Vertex::Phase] != Catch::Approx(initialPhase));
    REQUIRE(bridge.applyPreparedGuides(preparedGuides()));
}

TEST_CASE("Hosted Trimesh 2D point drag stops before the next line",
        "[cycle-v2][nodes][trimesh][collision][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    auto sourceMesh = TrimeshMeshFactory::createDefaultMesh("point-collision-test");
    node.model = TrimeshNodeModelState::copyOf(*sourceMesh, 2);
    sourceMesh->destroy();
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    Component* host = bridge.getPanel2DHostComponent();
    host->setBounds(0, 0, 640, 280);
    host->addToDesktop(ComponentPeer::windowIsTemporary);
    host->setVisible(true);
    bridge.syncFromNode(node, 320, 96);
    const auto snapshot = bridge.getInteractor2D().rasterizerSnapshot();
    REQUIRE(snapshot.intercepts().size() >= 4);
    const Intercept& intercept = snapshot.intercepts()[snapshot.intercepts().size() / 2];
    const Point<float> source(
            bridge.getPanel2D().sx(intercept.x),
            bridge.getPanel2D().sy(intercept.y));
    host->mouseMove(panelMouseEvent(*host, source, {}, source, false));
    host->mouseDown(panelMouseEvent(
            *host, source, ModifierKeys::leftButtonModifier, source, false));
    const auto& selected = bridge.getInteractor2D().getSelected();
    REQUIRE(selected.size() == 1);
    Vertex* movedVertex = selected.front();
    const float startingPhase = movedVertex->values[Vertex::Phase];
    const auto next = std::find_if(
            snapshot.intercepts().begin(),
            snapshot.intercepts().end(),
            [startingPhase](const Intercept& candidate) {
                return candidate.x > startingPhase + 0.02f;
            });
    REQUIRE(next != snapshot.intercepts().end());
    const float nextLinePhase = next->x;
    Point<float> destination = source;
    for (int step = 1; step <= 12; ++step) {
        const float phase = startingPhase
                + (nextLinePhase + 0.08f - startingPhase) * (float) step / 12.f;
        destination.x = bridge.getPanel2D().sx(phase);
        host->mouseDrag(panelMouseEvent(
                *host, destination, ModifierKeys::leftButtonModifier, source, true));
    }
    host->mouseUp(panelMouseEvent(*host, destination, {}, source, true));

    REQUIRE(movedVertex->values[Vertex::Phase] > startingPhase);
    REQUIRE(movedVertex->values[Vertex::Phase] < nextLinePhase);
}

TEST_CASE("Trimesh hover follows the closest intercept without changing selection",
        "[cycle-v2][nodes][trimesh][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    Component* host = bridge.getPanel2DHostComponent();
    host->setBounds(0, 0, 640, 280);
    bridge.syncFromNode(node, 320, 96);
    auto& interactor = bridge.getInteractor2D();
    const auto snapshot = interactor.rasterizerSnapshot();
    REQUIRE(snapshot.intercepts().size() >= 2);

    const auto hoverIntercept = [&] (const Intercept& intercept) {
        const Point<float> position(
                bridge.getPanel2D().sx(intercept.x),
                bridge.getPanel2D().sy(intercept.y));
        auto move = panelMouseEvent(*host, position, {}, position, false);
        interactor.mouseMove(move);
        return interactor.state.currentIcpt;
    };

    const int selectedVertexIndex = bridge.selectedVertexIndexForPanel();
    const int firstIntercept = hoverIntercept(snapshot.intercepts().front());
    const int lastIntercept = hoverIntercept(snapshot.intercepts().back());

    REQUIRE(firstIntercept != lastIntercept);
    REQUIRE(bridge.selectedVertexIndexForPanel() == selectedVertexIndex);
    REQUIRE(interactor.state.currentVertex != nullptr);
}

TEST_CASE("Trimesh highlighted curve wins gesture routing over a nearby intercept",
        "[cycle-v2][nodes][trimesh][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    Component* host = bridge.getPanel2DHostComponent();
    host->setBounds(0, 0, 640, 280);
    bridge.syncFromNode(node, 320, 96);
    auto& interactor = bridge.getInteractor2D();
    const auto snapshot = interactor.rasterizerSnapshot();
    REQUIRE(snapshot.intercepts().size() >= 2);
    const size_t leftIndex = snapshot.intercepts().size() / 2 - 1;
    const Intercept& left = snapshot.intercepts()[leftIndex];
    const Intercept& right = snapshot.intercepts()[leftIndex + 1];
    const float centreX = 0.5f * (left.x + right.x);
    const Buffer<Float32> waveX = snapshot.waveX();
    const Buffer<Float32> waveY = snapshot.waveY();
    const int centreIndex = Arithmetic::binarySearch(centreX, waveX);
    const Point<float> position(
            bridge.getPanel2D().sx(waveX[centreIndex]),
            bridge.getPanel2D().sy(waveY[centreIndex]));

    auto move = panelMouseEvent(*host, position, {}, position, false);
    interactor.mouseMove(move);
    REQUIRE(interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
    const Point<float> outsideCurve = position.translated(0.f, 12.f);
    interactor.mouseMove(panelMouseEvent(
            *host, outsideCurve, {}, outsideCurve, false));
    REQUIRE_FALSE(interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
    interactor.mouseMove(move);
    REQUIRE(interactor.state.mouseFlags[PanelState::WithinReshapeThresh]);
    auto down = panelMouseEvent(
            *host,
            position,
            ModifierKeys::leftButtonModifier,
            position,
            false);
    interactor.mouseDown(down);

    REQUIRE(interactor.state.actionState == PanelState::ReshapingCurve);

    Vertex* curveVertex = interactor.state.currentVertex;
    REQUIRE(curveVertex != nullptr);
    const float initialCurve = curveVertex->values[Vertex::Curve];
    const Point<float> destination = position.translated(0.f, -24.f);
    auto drag = panelMouseEvent(
            *host,
            destination,
            ModifierKeys::leftButtonModifier,
            position,
            true);
    interactor.mouseDrag(drag);
    auto up = panelMouseEvent(*host, destination, {}, position, true);
    interactor.mouseUp(up);

    REQUIRE(interactor.getSelected().size() == 1);
    REQUIRE(interactor.getSelected().front() == curveVertex);
    const int selectedVertexIndex = bridge.getModel().getResolvedSelectedVertexIndex();
    REQUIRE(selectedVertexIndex >= 0);
    REQUIRE(bridge.getModel().currentMesh().getVerts()[(size_t) selectedVertexIndex]
            == curveVertex);
    REQUIRE(curveVertex->values[Vertex::Curve] != Catch::Approx(initialCurve));
}

TEST_CASE("Trimesh shift-left drag remains a box selection in both editor views",
        "[cycle-v2][nodes][trimesh][interaction][box-selection]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);

    for (const bool view3D : { false, true }) {
        Component* host = view3D
                ? bridge.getPanel3DHostComponent()
                : bridge.getPanel2DHostComponent();
        host->setBounds(0, 0, 640, 280);
        bridge.syncFromNode(node, 320, 96);
        Interactor& interactor = view3D
                ? static_cast<Interactor&>(bridge.getInteractor3D())
                : static_cast<Interactor&>(bridge.getInteractor2D());
        const Point<float> origin(80.f, 80.f);
        const Point<float> destination(180.f, 160.f);
        const ModifierKeys modifiers = ModifierKeys::leftButtonModifier
                | ModifierKeys::shiftModifier;

        interactor.mouseDown(panelMouseEvent(
                *host, origin, modifiers, origin, false));
        REQUIRE(interactor.state.actionState == PanelState::BoxSelecting);

        interactor.mouseDrag(panelMouseEvent(
                *host, destination, modifiers, origin, true));
        REQUIRE(interactor.state.actionState == PanelState::BoxSelecting);

        interactor.mouseUp(panelMouseEvent(
                *host, destination, {}, origin, true));
    }
}

TEST_CASE("Spectral Trimesh panels share pitch-dependent LogRegions coordinates",
        "[cycle-v2][nodes][trimesh][spectral][integration]") {
    ScopedJuceInitialiser_GUI juce;
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    TrimeshPanelBridge bridge;
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));

    for (const int midiNote : { 48, 72 }) {
        bridge.setPreviewMidiNote(midiNote);
        bridge.syncFromNode(node, 10, 3);

        const auto& renderData = bridge.getRenderData();
        const auto& columns = bridge.getDataSource().getColumns();
        const int expectedRows = LogRegionMapping(midiNote).regionSize();

        CAPTURE(midiNote);
        REQUIRE(renderData.rows == expectedRows);
        REQUIRE(renderData.surface.size() == (size_t) expectedRows * 3);
        REQUIRE(renderData.linearFrequencySurface.size()
                == renderData.surface.size());
        REQUIRE(columns.size() == 3);
        REQUIRE(columns.front().size() == expectedRows);
        REQUIRE(columns.front().midiKey == midiNote);
    }
}

TEST_CASE("Trimesh mapped morph edits move the slider and spectral preview pitch",
        "[cycle-v2][nodes][trimesh][spectral][key-scale]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));
    bridge.setPreviewKeyScaleAxis(Vertex::Red);
    bridge.setPreviewMidiNote(72);

    for (const float value : { 0.2f, 0.8f }) {
        for (auto& parameter : node.parameters) {
            if (parameter.id == "red") {
                parameter.value = String(value, 6);
            }
        }
        bridge.syncFromNode(node, 10, 3);

        REQUIRE(bridge.getModel().getMorphPosition().red.getCurrentValue()
                == Catch::Approx(value));
        const int expectedNote = Arithmetic::getGraphicNoteForValue(
                value,
                Range<int>(Constants::LowestMidiNote, Constants::HighestMidiNote));
        REQUIRE((int) bridge.getDataSource().getColumns().front().midiKey
                == expectedNote);
        REQUIRE(bridge.getDataSource().getColumns().front().size()
                == LogRegionMapping(expectedNote).regionSize());
    }

    bridge.setPreviewKeyScaleAxis(Vertex::Blue);
    for (auto& parameter : node.parameters) {
        if (parameter.id == "blue") {
            parameter.value = "0.1";
        }
    }
    bridge.syncFromNode(node, 10, 3);
    REQUIRE(bridge.getModel().getMorphPosition().red.getCurrentValue()
            == Catch::Approx(0.8f));
    REQUIRE(bridge.getModel().getMorphPosition().blue.getCurrentValue()
            == Catch::Approx(0.1f));
    REQUIRE((int) bridge.getDataSource().getColumns().front().midiKey
            == Arithmetic::getGraphicNoteForValue(
                    0.1f,
                    Range<int>(Constants::LowestMidiNote, Constants::HighestMidiNote)));
}

TEST_CASE("Spectral Trimesh columns span pitch only on the key-scale primary axis",
        "[cycle-v2][nodes][trimesh][spectral][key-scale][grid]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    TrimeshPanelBridge bridge;
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));
    bridge.setPreviewMidiNote(72);
    bridge.setPreviewKeyScaleAxis(Vertex::Time);
    bridge.syncFromNode(node, 10, 5);

    const auto& yellowColumns = bridge.getDataSource().getColumns();
    REQUIRE(bridge.getPanel3D().willAdjustSurfaceColumns());
    REQUIRE((int) yellowColumns.front().midiKey == Constants::LowestMidiNote);
    REQUIRE((int) yellowColumns.back().midiKey == Constants::HighestMidiNote);
    REQUIRE(yellowColumns.front().size()
            == LogRegionMapping(Constants::LowestMidiNote).regionSize());
    REQUIRE(yellowColumns.back().size()
            == LogRegionMapping(Constants::HighestMidiNote).regionSize());

    bridge.setPreviewKeyScaleAxis(Vertex::Red);
    bridge.syncFromNode(node, 10, 5);
    const auto& nonKeyColumns = bridge.getDataSource().getColumns();
    const int redMorphNote = Arithmetic::getGraphicNoteForValue(
            NodeParameterMap(node).floatValue("red", 0.5f),
            Range<int>(Constants::LowestMidiNote, Constants::HighestMidiNote));
    REQUIRE_FALSE(bridge.getPanel3D().willAdjustSurfaceColumns());
    REQUIRE(std::all_of(
            nonKeyColumns.begin(),
            nonKeyColumns.end(),
            [redMorphNote](const Column& column) {
                return (int) column.midiKey == redMorphNote;
            }));

    for (auto& parameter : node.parameters) {
        if (parameter.id == "primaryAxis") {
            parameter.value = "red";
        }
    }
    bridge.syncFromNode(node, 10, 5);
    const auto& redColumns = bridge.getDataSource().getColumns();
    REQUIRE(bridge.getPanel3D().willAdjustSurfaceColumns());
    REQUIRE((int) redColumns.front().midiKey == Constants::LowestMidiNote);
    REQUIRE((int) redColumns.back().midiKey == Constants::HighestMidiNote);

    const std::vector<float> redSurface = bridge.getRenderData().linearFrequencySurface;
    REQUIRE(*std::max_element(redSurface.begin(), redSurface.end()) > 0.05f);
    const int sampledColumn = 3;
    const float columnPosition = (float) sampledColumn / 4.f;
    const int columnNote = Arithmetic::getGraphicNoteForValue(
            columnPosition,
            Range<int>(Constants::LowestMidiNote, Constants::HighestMidiNote));
    const int harmonicCount = LogRegionMapping(columnNote).regionSize();
    std::vector<float> directHarmonics((size_t) harmonicCount);
    TrimeshBlockwiseDsp directDsp;
    directDsp.setMesh(&bridge.getModel().getMeshForPanel());
    directDsp.setCyclic(false);
    directDsp.setPrimaryViewAxis(Vertex::Red);
    directDsp.setMorphPosition(TrimeshGridwiseDsp::morphForColumn(
            bridge.getModel().getMorphPosition(),
            Vertex::Red,
            (size_t) sampledColumn,
            5));
    directDsp.setFrequencyMidiNote(columnNote);
    directDsp.renderCycleInto(
            { directHarmonics.data(), harmonicCount },
            PortDomain::SpectralMagnitudeSignal);
    const size_t columnOffset = (size_t) sampledColumn
            * (size_t) bridge.getRenderData().rows;
    for (int harmonic = 0; harmonic < harmonicCount; ++harmonic) {
        REQUIRE(redSurface[columnOffset + (size_t) harmonic]
                == Catch::Approx(directHarmonics[(size_t) harmonic]));
    }

    for (const float value : { 0.2f, 0.8f }) {
        for (auto& parameter : node.parameters) {
            if (parameter.id == "red") {
                parameter.value = String(value, 6);
            }
        }
        bridge.syncFromNode(node, 10, 5);
        REQUIRE(bridge.getRenderData().linearFrequencySurface == redSurface);
        REQUIRE((int) bridge.getDataSource().getColumns().front().midiKey
                == Constants::LowestMidiNote);
        REQUIRE((int) bridge.getDataSource().getColumns().back().midiKey
                == Constants::HighestMidiNote);
    }
}

TEST_CASE("Trimesh panel bridge hosts panel cores without legacy OpenGL leaves", "[cycle-v2][nodes][trimesh]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;

    Component* panel3DHost = bridge.getPanel3DHostComponent();
    Component* panel2DHost = bridge.getPanel2DHostComponent();

    REQUIRE(panel3DHost != nullptr);
    REQUIRE(panel2DHost != nullptr);
    REQUIRE(bridge.getPanel3D().getComponent()->getParentComponent() == panel3DHost);
    REQUIRE(bridge.getPanel2D().getComponent()->getParentComponent() == panel2DHost);
    REQUIRE(bridge.getPanel3D().getOpenglPanel() == nullptr);
    REQUIRE(bridge.getPanel2D().getOpenglPanel() == nullptr);
}

TEST_CASE("Spectral Trimesh viewports expose the full editable frequency range",
        "[cycle-v2][nodes][trimesh][spectral][viewport]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    auto* grid = dynamic_cast<ZoomPanel*>(bridge.getPanel3DHostComponent());
    auto* slice = dynamic_cast<ZoomPanel*>(bridge.getPanel2DHostComponent());
    REQUIRE(grid != nullptr);
    REQUIRE(slice != nullptr);
    grid->setBounds(0, 0, 640, 320);
    slice->setBounds(0, 0, 640, 180);

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE(bridge.getInteractor3D().vertexLimits[Vertex::Phase]
            == Range<float>(-0.5f, 1.5f));
    REQUIRE(bridge.getInteractor2D().vertexLimits[Vertex::Phase]
            == Range<float>(-0.5f, 1.5f));
    REQUIRE(grid->getComponent(false)->isVisible());
    REQUIRE(grid->getComponent(true)->isVisible());
    REQUIRE(dynamic_cast<AmaranthLookAndFeel*>(
            &grid->getComponent(false)->getLookAndFeel()) != nullptr);
    REQUIRE(dynamic_cast<AmaranthLookAndFeel*>(
            &slice->getComponent(true)->getLookAndFeel()) != nullptr);
    REQUIRE(bridge.getPanel3D().getComponent()->getWidth() == 632);
    REQUIRE(bridge.getPanel3D().getComponent()->getHeight() == 312);
    REQUIRE(grid->rect.yMinimum == Catch::Approx(-0.5f));
    REQUIRE(grid->rect.yMaximum == Catch::Approx(1.5f));

    auto* vertical = dynamic_cast<ScrollBar*>(grid->getComponent(false));
    REQUIRE(vertical != nullptr);
    vertical->setCurrentRangeStart(-0.5);
    MessageManager::getInstance()->runDispatchLoopUntil(50);
    REQUIRE(grid->rect.y == Catch::Approx(-0.5f));
    REQUIRE(bridge.getPanel3D().sy(1.5f) == Catch::Approx(3.f));

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralPhaseSignal));
    REQUIRE(bridge.getInteractor3D().vertexLimits[Vertex::Phase]
            == Range<float>(-0.5f, 1.5f));
    REQUIRE(grid->rect.y == Catch::Approx(-0.5f));

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(PortDomain::TimeSignal));
    REQUIRE(bridge.getInteractor3D().vertexLimits[Vertex::Phase]
            == Range<float>(0.f, 1.f));
    REQUIRE(bridge.getInteractor2D().vertexLimits[Vertex::Phase]
            == Range<float>(0.f, 1.f));
    REQUIRE(grid->rect.yMinimum == Catch::Approx(0.f));
    REQUIRE(grid->rect.yMaximum == Catch::Approx(1.f));
}

TEST_CASE("Spectral magnitude zoom aligns the first harmonic and links the editor views",
        "[cycle-v2][nodes][trimesh][spectral][viewport][linked-zoom]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));

    auto* slice = dynamic_cast<ZoomPanel*>(bridge.getPanel2DHostComponent());
    auto* grid = dynamic_cast<ZoomPanel*>(bridge.getPanel3DHostComponent());
    REQUIRE(slice != nullptr);
    REQUIRE(grid != nullptr);
    slice->setBounds(0, 0, 640, 180);
    grid->setBounds(0, 0, 640, 320);

    const float firstHarmonic = LogRegionMapping(48).displayUnitForSourceUnit(0.f);
    REQUIRE(slice->rect.x == Catch::Approx(firstHarmonic));
    REQUIRE(slice->rect.w == Catch::Approx(1.f - firstHarmonic));
    REQUIRE(grid->rect.y == Catch::Approx(0.f));
    REQUIRE(grid->rect.h == Catch::Approx(1.f - firstHarmonic));
    REQUIRE(bridge.getPanel2D().sx(firstHarmonic) == Catch::Approx(3.f));
    REQUIRE(bridge.getPanel3D().sy(firstHarmonic)
            == Catch::Approx((float) bridge.getPanel3D().getHeight() - 3.f));

    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    bridge.syncFromNode(node, 32, 8);
    const auto renderCounts = bridge.getDataSource().getRenderCounters();
    REQUIRE(renderCounts.surfaceRebuilds > 0);

    auto* horizontal = dynamic_cast<ScrollBar*>(slice->getComponent(true));
    auto* vertical = dynamic_cast<ScrollBar*>(grid->getComponent(false));
    REQUIRE(horizontal != nullptr);
    REQUIRE(vertical != nullptr);
    horizontal->setCurrentRangeStart(0.2);
    REQUIRE(grid->rect.y == Catch::Approx(1.f - slice->rect.x - slice->rect.w));
    REQUIRE(grid->rect.h == Catch::Approx(slice->rect.w));

    vertical->setCurrentRangeStart(0.1);
    REQUIRE(slice->rect.x == Catch::Approx(1.f - grid->rect.y - grid->rect.h));
    REQUIRE(slice->rect.w == Catch::Approx(grid->rect.h));

    const auto wheelEvent = panelMouseEvent(
            *bridge.getPanel2D().getComponent(), { 320.f, 80.f }, {},
            { 320.f, 80.f }, false);
    MouseWheelDetails upward {};
    upward.deltaY = 0.2f;
    bridge.getPanel2D().getComponent()->mouseWheelMove(wheelEvent, upward);
    REQUIRE(slice->rect.w < 1.f - firstHarmonic);
    REQUIRE(grid->rect.y == Catch::Approx(1.f - slice->rect.x - slice->rect.w));
    REQUIRE(grid->rect.h == Catch::Approx(slice->rect.w));

    const float beforeGridWheel = grid->rect.h;
    const auto gridWheelEvent = panelMouseEvent(
            *bridge.getPanel3D().getComponent(), { 320.f, 150.f },
            ModifierKeys::commandModifier, { 320.f, 150.f }, false);
    bridge.getPanel3D().getComponent()->mouseWheelMove(gridWheelEvent, upward);
    REQUIRE(grid->rect.h < beforeGridWheel);
    REQUIRE(slice->rect.x == Catch::Approx(1.f - grid->rect.y - grid->rect.h));
    REQUIRE(slice->rect.w == Catch::Approx(grid->rect.h));
    const auto afterZoomCounts = bridge.getDataSource().getRenderCounters();
    REQUIRE(afterZoomCounts.sliceRebuilds == renderCounts.sliceRebuilds);
    REQUIRE(afterZoomCounts.surfaceRebuilds == renderCounts.surfaceRebuilds);

    const float customizedStart = slice->rect.x;
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralPhaseSignal));
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE(slice->rect.x == Catch::Approx(customizedStart));
    REQUIRE(grid->rect.y == Catch::Approx(1.f - slice->rect.x - slice->rect.w));

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(PortDomain::TimeSignal));
    REQUIRE(slice->rect.x == Catch::Approx(0.f));
    REQUIRE(slice->rect.w == Catch::Approx(1.f));
    REQUIRE(grid->rect.y == Catch::Approx(0.f));
    REQUIRE(grid->rect.h == Catch::Approx(1.f));
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE(slice->rect.x == Catch::Approx(firstHarmonic));
    REQUIRE(grid->rect.h == Catch::Approx(1.f - firstHarmonic));
}

TEST_CASE("Opening the second spectral view inherits the first view's zoom",
        "[cycle-v2][nodes][trimesh][spectral][viewport][linked-zoom]") {
    ScopedJuceInitialiser_GUI juce;
    for (const bool gridFirst : { false, true }) {
        TrimeshPanelBridge bridge;
        bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
                PortDomain::SpectralMagnitudeSignal));

        auto* first = dynamic_cast<ZoomPanel*>(gridFirst
                ? bridge.getPanel3DHostComponent()
                : bridge.getPanel2DHostComponent());
        REQUIRE(first != nullptr);
        first->setBounds(0, 0, 640, 320);
        auto* scrollbar = dynamic_cast<ScrollBar*>(
                first->getComponent(!gridFirst));
        REQUIRE(scrollbar != nullptr);
        scrollbar->setCurrentRangeStart(0.2);

        auto* second = dynamic_cast<ZoomPanel*>(gridFirst
                ? bridge.getPanel2DHostComponent()
                : bridge.getPanel3DHostComponent());
        REQUIRE(second != nullptr);
        const ZoomRect& grid = (gridFirst ? first : second)->rect;
        const ZoomRect& slice = (gridFirst ? second : first)->rect;
        REQUIRE(slice.x == Catch::Approx(1.f - grid.y - grid.h));
        REQUIRE(slice.w == Catch::Approx(grid.h));
    }
}

TEST_CASE("Unrelated panel zoom does not suppress the magnitude frequency default",
        "[cycle-v2][nodes][trimesh][spectral][viewport][linked-zoom]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralPhaseSignal));
    auto* slice = dynamic_cast<ZoomPanel*>(bridge.getPanel2DHostComponent());
    auto* grid = dynamic_cast<ZoomPanel*>(bridge.getPanel3DHostComponent());
    REQUIRE(slice != nullptr);
    REQUIRE(grid != nullptr);
    slice->setBounds(0, 0, 640, 180);
    grid->setBounds(0, 0, 640, 320);

    MouseWheelDetails upward {};
    upward.deltaY = 0.2f;
    Component* slicePanel = bridge.getPanel2D().getComponent();
    const auto sliceWheel = panelMouseEvent(
            *slicePanel, { 320.f, 80.f }, ModifierKeys::commandModifier,
            { 320.f, 80.f }, false);
    slicePanel->mouseWheelMove(sliceWheel, upward);
    Component* gridPanel = bridge.getPanel3D().getComponent();
    const auto gridWheel = panelMouseEvent(
            *gridPanel, { 320.f, 150.f }, {}, { 320.f, 150.f }, false);
    gridPanel->mouseWheelMove(gridWheel, upward);
    REQUIRE(slice->rect.x == Catch::Approx(0.f));
    REQUIRE(slice->rect.w == Catch::Approx(1.f));
    REQUIRE(grid->rect.y == Catch::Approx(0.f));
    REQUIRE(grid->rect.h == Catch::Approx(1.f));

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));
    REQUIRE(slice->rect.x == Catch::Approx(0.05f));
    REQUIRE(grid->rect.h == Catch::Approx(0.95f));
}

TEST_CASE("Trimesh trackpad scroll pans horizontally and zooms vertically",
        "[cycle-v2][nodes][trimesh][viewport][trackpad]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    auto* viewport = dynamic_cast<ZoomPanel*>(bridge.getPanel2DHostComponent());
    REQUIRE(viewport != nullptr);
    viewport->setBounds(0, 0, 640, 180);
    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal));

    Component* panel = bridge.getPanel2D().getComponent();
    REQUIRE(panel != nullptr);
    const auto event = panelMouseEvent(*panel, { 320.f, 80.f }, {}, { 320.f, 80.f }, false);
    const float originalWidth = viewport->rect.w;
    const float originalX = viewport->rect.x;

    MouseWheelDetails initialDrift {};
    initialDrift.deltaY = 0.01f;
    initialDrift.isSmooth = true;
    panel->mouseWheelMove(event, initialDrift);
    REQUIRE(viewport->rect.w == Catch::Approx(originalWidth));

    MouseWheelDetails sideways {};
    sideways.deltaX = 0.2f;
    sideways.deltaY = 0.03f;
    sideways.isSmooth = true;
    panel->mouseWheelMove(event, sideways);
    REQUIRE(viewport->rect.x < originalX);
    REQUIRE(viewport->rect.w == Catch::Approx(originalWidth));

    MouseWheelDetails verticalDrift {};
    verticalDrift.deltaY = 0.03f;
    verticalDrift.isSmooth = true;
    panel->mouseWheelMove(event, verticalDrift);
    REQUIRE(viewport->rect.w == Catch::Approx(originalWidth));

    const float pannedX = viewport->rect.x;
    MouseWheelDetails upward {};
    upward.deltaY = 0.2f;
    panel->mouseWheelMove(event, upward);
    REQUIRE(viewport->rect.w == Catch::Approx(originalWidth / ZoomPanel::zoomRatio));

    const float zoomedWidth = viewport->rect.w;
    MouseWheelDetails downward {};
    downward.deltaY = -0.2f;
    panel->mouseWheelMove(event, downward);
    REQUIRE(viewport->rect.w > zoomedWidth);

    sideways.deltaX = 10.f;
    panel->mouseWheelMove(event, sideways);
    REQUIRE(viewport->rect.x == Catch::Approx(viewport->rect.xMinimum));
    REQUIRE(viewport->rect.w == Catch::Approx(originalWidth));
    REQUIRE(pannedX > viewport->rect.xMinimum);

    auto* gridViewport = dynamic_cast<ZoomPanel*>(bridge.getPanel3DHostComponent());
    REQUIRE(gridViewport != nullptr);
    gridViewport->setBounds(0, 0, 640, 320);
    Component* gridPanel = bridge.getPanel3D().getComponent();
    REQUIRE(gridPanel != nullptr);
    const auto gridEvent = panelMouseEvent(
            *gridPanel, { 320.f, 150.f }, {}, { 320.f, 150.f }, false);
    gridPanel->mouseWheelMove(gridEvent, upward);
    const float gridZoomedWidth = gridViewport->rect.w;
    REQUIRE(gridZoomedWidth < 1.f);

    sideways.deltaX = -0.2f;
    const float gridX = gridViewport->rect.x;
    gridPanel->mouseWheelMove(gridEvent, sideways);
    REQUIRE(gridViewport->rect.x > gridX);
    REQUIRE(gridViewport->rect.w == Catch::Approx(gridZoomedWidth));
}

TEST_CASE("Smooth trackpad zoom uses one third of a wheel step per event",
        "[cycle-v2][nodes][trimesh][viewport][trackpad]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    auto* viewport = dynamic_cast<ZoomPanel*>(bridge.getPanel2DHostComponent());
    REQUIRE(viewport != nullptr);
    viewport->setBounds(0, 0, 640, 180);

    Component* panel = bridge.getPanel2D().getComponent();
    REQUIRE(panel != nullptr);
    const auto event = panelMouseEvent(*panel, { 320.f, 80.f }, {}, { 320.f, 80.f }, false);
    const float originalWidth = viewport->rect.w;

    MouseWheelDetails wheel {};
    wheel.deltaY = 0.03f;
    wheel.isSmooth = true;
    panel->mouseWheelMove(event, wheel);
    const float firstWidth = viewport->rect.w;
    REQUIRE(firstWidth < originalWidth * 0.94f);
    REQUIRE(firstWidth > originalWidth * 0.92f);

    wheel.deltaY = 0.2f;
    for (int index = 0; index < 4; ++index) {
        panel->mouseWheelMove(event, wheel);
    }
    REQUIRE(viewport->rect.w < originalWidth * 0.75f);
    REQUIRE(viewport->rect.w > originalWidth * 0.6f);

    wheel.deltaY = -0.03f;
    for (int index = 0; index < 5; ++index) {
        panel->mouseWheelMove(event, wheel);
    }
    REQUIRE(viewport->rect.w == Catch::Approx(originalWidth).margin(0.001f));
}

TEST_CASE("Trimesh link parameters drive mature linked-vertex interaction",
        "[cycle-v2][nodes][trimesh][links]") {
    ScopedJuceInitialiser_GUI juce;
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::TrilinearMesh,
            "mesh",
            {}));
    TrimeshPanelBridge bridge;
    GraphEditor editor;

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "link.red", "Link Red", "0").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "link.blue", "Link Blue", "0").succeeded());
    bridge.syncFromNode(*graph.findNode("mesh"), 32, 8);
    VertCube* cube = bridge.getModel().getMeshForPanel().getCubes().front();
    Vertex* vertex = cube->getVertex(0);
    REQUIRE(bridge.getInteractor2D().getVerticesToMove(cube, vertex).size() == 2);
    bridge.getInteractor2D().getSelected().push_back(vertex);
    bridge.getInteractor2D().setMovingVertsFromSelected();
    REQUIRE(bridge.getInteractor2D().getSelectedMovingVerts().size() == 2);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "link.red", "Link Red", "1").succeeded());
    bridge.syncFromNode(*graph.findNode("mesh"), 32, 8);
    REQUIRE(bridge.getInteractor2D().getVerticesToMove(cube, vertex).size() == 4);
    REQUIRE(bridge.getInteractor2D().getSelectedMovingVerts().size() == 4);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "mesh", "link.blue", "Link Blue", "1").succeeded());
    bridge.syncFromNode(*graph.findNode("mesh"), 32, 8);
    REQUIRE(bridge.getInteractor2D().getVerticesToMove(cube, vertex).size() == 8);
    REQUIRE(bridge.getInteractor2D().getSelectedMovingVerts().size() == 8);
}

TEST_CASE("Trimesh panel hosts use component cursors and delegated repaint",
        "[cycle-v2][nodes][trimesh]") {
    ScopedJuceInitialiser_GUI juce;
    TrimeshPanelBridge bridge;
    RecordingTrimeshPanelHostDelegate delegate;

    bridge.setPanelHostDelegate(&delegate);
    Component* panel3DHost = bridge.getPanel3DHostComponent();
    Component* panel2DHost = bridge.getPanel2DHostComponent();

    bridge.getPanel3D().setPanelMouseCursor(MouseCursor::PointingHandCursor);
    REQUIRE(panel3DHost->getMouseCursor() == MouseCursor::PointingHandCursor);
    REQUIRE(delegate.lastHost == TrimeshPanelHostKind::Panel3D);
    REQUIRE(delegate.lastCursor == MouseCursor::PointingHandCursor);

    bridge.getPanel2D().setPanelMouseCursor(MouseCursor::LeftRightResizeCursor);
    REQUIRE(panel2DHost->getMouseCursor() == MouseCursor::LeftRightResizeCursor);
    REQUIRE(delegate.lastHost == TrimeshPanelHostKind::Panel2D);
    REQUIRE(delegate.lastCursor == MouseCursor::LeftRightResizeCursor);

    bridge.getPanel2D().requestRepaint(PanelDirtyState::Flag::Overlay);
    REQUIRE(delegate.repaintCount == 1);

    bridge.clearPanelHostDelegate(&delegate);
    bridge.getPanel3D().setPanelMouseCursor(MouseCursor::NormalCursor);
    bridge.getPanel3D().requestRepaint(PanelDirtyState::Flag::Overlay);
    MessageManager::getInstance()->runDispatchLoopUntil(20);
    REQUIRE(panel3DHost->getMouseCursor() == MouseCursor::NormalCursor);
    REQUIRE(delegate.repaintCount == 1);
}

TEST_CASE("Trimesh controls component mounts expanded editor control regions", "[cycle-v2][nodes][trimesh]") {
    ScopedJuceInitialiser_GUI juce;
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    node.parameters.push_back({ "dimensionCount", "Curve morphing", "3" });
    TrimeshWidget widget;
    std::array<String, 6> guideLabels;
    guideLabels[4] = "1";
    widget.setGuideAttachmentLabels(guideLabels);
    TrimeshControlsComponent controls(widget);
    controls.setBounds(0, 0, 1400, 760);

    controls.setNode(node);
    controls.setContentBounds({ 10.f, 42.f, 1380.f, 710.f });

    REQUIRE(controls.getControlRegionCount() == 29);
    REQUIRE(controls.getMorphSliderCount() == 3);
    REQUIRE(controls.getOutputScaleSliderCount() == 1);
    REQUIRE(controls.getPrimaryAxisButtonCount() == 3);
    REQUIRE(controls.getLinkToggleButtonCount() == 3);
    REQUIRE(controls.getVertexParameterSliderCount() == 6);
    REQUIRE(controls.getVertexGuideGainKnobCount() == 6);
    REQUIRE(controls.getVertexGuideAttachmentButtonCount() == 6);
    REQUIRE(controls.getNumChildComponents() == 30);
    Component* shortcutHint = controls.findChildWithID("trimesh.morph.shortcuts");
    REQUIRE(shortcutHint != nullptr);
    REQUIRE_FALSE(shortcutHint->isVisible());
    REQUIRE(controls.keyPressed(KeyPress('r')));
    REQUIRE(shortcutHint->isVisible());
    REQUIRE(shortcutHint->getWidth() == 24);
    REQUIRE(shortcutHint->getHeight() == 24);
    shortcutHint->mouseMove(panelMouseEvent(
            *shortcutHint, { 12.f, 12.f }, {}, { 12.f, 12.f }, false));
    auto* shortcutHelp = dynamic_cast<TooltipClient*>(shortcutHint);
    REQUIRE(shortcutHelp != nullptr);
    REQUIRE(shortcutHelp->getTooltip().startsWith("Y / R / B"));
    REQUIRE(shortcutHelp->getTooltip().contains("Toggle pole lock"));
    REQUIRE(controls.findChildWithID("trimesh.morph.shortcuts.bubble") == nullptr);
    Component* link = controls.findChildWithID("trimesh.link.red");
    REQUIRE(link != nullptr);
    REQUIRE_FALSE(link->keyPressed(KeyPress(' ')));
    REQUIRE_FALSE(controls.findChildWithID("trimesh.vertex.time")->isEnabled());
    REQUIRE_FALSE(controls.findChildWithID("trimesh.vertex.amp")->isEnabled());
    REQUIRE_FALSE(controls.findChildWithID("trimesh.guide.amp")->isEnabled());
}

TEST_CASE("Trimesh controls own expanded pointer interaction", "[cycle-v2][nodes][trimesh]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    node.editorState = selectedVertexEditorState(0);
    TrimeshWidget widget;
    widget.syncFromNode(node);
    std::array<String, 6> guideLabels;
    guideLabels[4] = "1";
    widget.setGuideAttachmentLabels(guideLabels);
    widget.setRenderProfile(TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralPhaseSignal));
    TrimeshControlsComponent controls(widget);
    RecordingTrimeshControlsDelegate delegate;
    const Rectangle<float> content { 10.f, 42.f, 1380.f, 710.f };

    controls.setBounds(0, 0, 1400, 760);
    controls.setDelegate(&delegate);
    controls.setNode(node);
    controls.setContentBounds(content);

    const auto regions = widget.expandedControlHitRegions(content, true);
    const auto findRegion = [&regions](TrimeshExpandedHitRegionKind kind) -> const TrimeshExpandedHitRegion& {
        const auto found = std::find_if(
                regions.begin(),
                regions.end(),
                [kind](const TrimeshExpandedHitRegion& region) {
                    return region.kind == kind;
                });
        REQUIRE(found != regions.end());
        return *found;
    };

    const auto& primaryAxis = findRegion(TrimeshExpandedHitRegionKind::PrimaryAxis);
    controls.beginPointerInteraction(primaryAxis.bounds.getCentre(), {});
    REQUIRE(delegate.primaryAxis == primaryAxis.axisValue);
    REQUIRE(controls.cursorFor(primaryAxis.bounds.getCentre()) == MouseCursor::PointingHandCursor);

    const auto& linkToggle = findRegion(TrimeshExpandedHitRegionKind::LinkToggle);
    controls.beginPointerInteraction(linkToggle.bounds.getCentre(), {});
    REQUIRE(delegate.linkedAxis == linkToggle.axisValue);
    REQUIRE(controls.cursorFor(linkToggle.bounds.getCentre()) == MouseCursor::PointingHandCursor);
    auto* keyboardLink = controls.findChildWithID(
            "trimesh.link." + linkToggle.axisValue);
    REQUIRE(keyboardLink != nullptr);
    delegate.linkedAxis = {};
    REQUIRE_FALSE(keyboardLink->keyPressed(KeyPress(KeyPress::spaceKey)));
    REQUIRE(delegate.linkedAxis.isEmpty());
    REQUIRE(keyboardLink->keyPressed(KeyPress(KeyPress::returnKey)));
    REQUIRE(delegate.linkedAxis == linkToggle.axisValue);

    const auto& morph = findRegion(TrimeshExpandedHitRegionKind::MorphControl);
    controls.beginPointerInteraction(morph.bounds.getCentre(), {});
    controls.continuePointerInteraction({ morph.bounds.getRight(), morph.bounds.getCentreY() });
    controls.endPointerInteraction();

    REQUIRE(delegate.morphBeginCount == 1);
    REQUIRE(delegate.morphEndCount == 1);
    REQUIRE(delegate.activeParameter == morph.parameterId);
    REQUIRE(delegate.updateValue > delegate.beginValue);
    REQUIRE(controls.cursorFor(morph.bounds.getCentre()) == MouseCursor::LeftRightResizeCursor);

    const auto& range = findRegion(TrimeshExpandedHitRegionKind::OutputScale);
    controls.beginPointerInteraction(range.bounds.getCentre(), {});
    controls.continuePointerInteraction({ range.bounds.getRight(), range.bounds.getCentreY() });
    controls.endPointerInteraction();
    REQUIRE(delegate.rangeBeginCount == 1);
    REQUIRE(delegate.rangeEndCount == 1);
    REQUIRE(delegate.activeParameter == "range");
    REQUIRE(delegate.updateValue > delegate.beginValue);
    REQUIRE(controls.cursorFor(range.bounds.getCentre()) == MouseCursor::LeftRightResizeCursor);
    Component* morphTarget {};
    for (auto* child : controls.getChildren()) {
        if (child->getBounds().contains(morph.bounds.getCentre().roundToInt())) {
            morphTarget = child;
            break;
        }
    }
    REQUIRE(morphTarget != nullptr);
    REQUIRE(morphTarget != &controls);
    REQUIRE(morphTarget->getMouseCursor() == MouseCursor::LeftRightResizeCursor);

    const auto guideGain = std::find_if(
            regions.begin(),
            regions.end(),
            [](const TrimeshExpandedHitRegion& region) {
                return region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain
                        && region.parameterId == "guideGain.amp";
            });
    REQUIRE(guideGain != regions.end());
    controls.beginPointerInteraction(guideGain->bounds.getCentre(), {});
    controls.continuePointerInteraction(
            guideGain->bounds.getCentre().translated(0.f, -24.f));
    controls.endPointerInteraction();
    REQUIRE(delegate.activeParameter == "guideGain.amp");
    REQUIRE(delegate.updateValue > delegate.beginValue);
    REQUIRE(controls.cursorFor(guideGain->bounds.getCentre())
            == MouseCursor::UpDownResizeCursor);

    auto* keyboardGuideGain = controls.findChildWithID("trimesh.guideGain.amp");
    REQUIRE(keyboardGuideGain != nullptr);
    REQUIRE(keyboardGuideGain->keyPressed(KeyPress(KeyPress::upKey)));
    REQUIRE(delegate.updateValue > delegate.beginValue);

    int expectedSelection {};
    const Point<float> selectionPoint = TrimeshWidget::expandedWavePanelContentBounds(content).getCentre();
    REQUIRE(widget.findVertexSelectionAt(node, content, selectionPoint, expectedSelection));

    controls.beginPointerInteraction(selectionPoint, {});
    REQUIRE(delegate.selectedVertex == expectedSelection);
}

TEST_CASE("Trimesh panel bridge maps spectral grids by signal domain",
        "[cycle-v2][nodes][trimesh][expanded][spectral]") {
    ScopedJuceInitialiser_GUI juce;
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    TrimeshPanelBridge bridge;

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(PortDomain::TimeSignal));
    bridge.syncFromNode(node, 12, 4);
    REQUIRE(bridge.getDataSource().getRenderData().cyclic);
    REQUIRE(bridge.rasterizerWrapsVertices());

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(PortDomain::SpectralMagnitudeSignal));
    bridge.syncFromNode(node, 12, 4);
    REQUIRE_FALSE(bridge.getDataSource().getRenderData().cyclic);
    REQUIRE_FALSE(bridge.rasterizerWrapsVertices());
    const TrimeshRenderData magnitude = bridge.getDataSource().getRenderData();

    bridge.setRenderProfile(TrimeshRenderProfile::fromSemantic({
            PortDomain::SpectralMagnitudeSignal,
            RenderScalePolicy::Bipolar,
            RenderSemanticRole::SpectralMagnitudeBipolar
    }));
    bridge.syncFromNode(node, 12, 4);
    const TrimeshRenderData multiplicativeMagnitude = bridge.getDataSource().getRenderData();

    REQUIRE(magnitude.surface.size() == multiplicativeMagnitude.surface.size());
    for (size_t index = 0; index < magnitude.surface.size(); ++index) {
        REQUIRE(multiplicativeMagnitude.surface[index]
                == Catch::Approx(magnitude.surface[index]));
    }

    bridge.setRenderProfile(TrimeshRenderProfile::fromDomain(PortDomain::SpectralPhaseSignal));
    bridge.syncFromNode(node, 12, 4);
    const TrimeshRenderData phase = bridge.getDataSource().getRenderData();

    REQUIRE(magnitude.slice.size() == phase.slice.size());
    REQUIRE(magnitude.surface.size() == phase.surface.size());
    REQUIRE(magnitude.slice != phase.slice);
    REQUIRE(magnitude.surface != phase.surface);
    REQUIRE(*std::min_element(magnitude.slice.begin(), magnitude.slice.end()) >= 0.f);
    REQUIRE(*std::max_element(magnitude.slice.begin(), magnitude.slice.end()) <= 1.f);
    REQUIRE(*std::min_element(phase.slice.begin(), phase.slice.end()) >= 0.f);
    REQUIRE(*std::max_element(phase.slice.begin(), phase.slice.end()) <= 1.f);
    REQUIRE(*std::min_element(magnitude.surface.begin(), magnitude.surface.end()) >= 0.f);
    REQUIRE(*std::max_element(magnitude.surface.begin(), magnitude.surface.end()) <= 1.f);
    REQUIRE(*std::min_element(phase.surface.begin(), phase.surface.end()) >= 0.f);
    REQUIRE(*std::max_element(phase.surface.begin(), phase.surface.end()) <= 1.f);
}

TEST_CASE("Compact and expanded Trimesh views sample the same spectral source",
        "[cycle-v2][nodes][trimesh][compact][expanded][spectral]") {
    ScopedJuceInitialiser_GUI juce;
    Node node {
            "mesh",
            NodeKind::TrilinearMesh,
            {},
            {},
            {},
            {},
            {}
    };
    for (const TrimeshRenderProfile profile : {
            TrimeshRenderProfile::fromSemantic({
                    PortDomain::SpectralMagnitudeSignal,
                    RenderScalePolicy::Bipolar,
                    RenderSemanticRole::SpectralMagnitudeBipolar
            }),
            TrimeshRenderProfile::fromDomain(PortDomain::SpectralPhaseSignal) }) {
        TrimeshWidget widget;
        Image compactImage(Image::ARGB, 220, 180, true);
        Graphics compactGraphics(compactImage);
        widget.paintCompact(
                compactGraphics,
                node,
                compactImage.getBounds().toFloat(),
                1.f,
                profile);
        const TrimeshRenderData compact = widget.renderDataForAutomation();

        widget.setRenderProfile(profile);
        Image expandedImage(Image::ARGB, 900, 650, true);
        Graphics expandedGraphics(expandedImage);
        widget.paintExpanded(expandedGraphics, node, expandedImage.getBounds().toFloat());
        const TrimeshRenderData expanded = widget.renderDataForAutomation();

        REQUIRE(compact.domain == expanded.domain);
        REQUIRE(compact.rows == expanded.rows);
        REQUIRE(compact.columns < expanded.columns);
        REQUIRE(std::equal(
                compact.slice.begin(),
                compact.slice.end(),
                expanded.slice.begin()));
        REQUIRE(std::equal(
                compact.surface.begin(),
                compact.surface.begin() + compact.rows,
                expanded.surface.begin()));
    }
}

TEST_CASE("Compact Trimesh repaint preserves the expanded spectral grid during morph editing",
        "[cycle-v2][nodes][trimesh][compact][expanded][morph]") {
    ScopedJuceInitialiser_GUI juce;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    for (auto& parameter : node.parameters) {
        if (parameter.id == "primaryAxis") {
            parameter.value = "red";
        }
    }

    TrimeshWidget widget;
    widget.setPreviewKeyScaleAxis("red");
    const auto profile = TrimeshRenderProfile::fromDomain(
            PortDomain::SpectralMagnitudeSignal);
    Image expandedImage(Image::ARGB, 900, 650, true);
    Graphics expandedGraphics(expandedImage);
    widget.setRenderProfile(profile);
    widget.paintExpanded(expandedGraphics, node, expandedImage.getBounds().toFloat());
    const TrimeshRenderData expanded = widget.renderDataForAutomation();
    REQUIRE(expanded.columns == TrimeshWidget::expandedColumnCount(
            expandedImage.getBounds().toFloat()));
    REQUIRE(expanded.pitchSpansColumns);
    const uint64_t surfaceRebuilds = widget.panelRenderStatsForAutomation().surfaceRebuildCount;

    Image compactImage(Image::ARGB, 220, 180, true);
    Graphics compactGraphics(compactImage);
    widget.paintCompact(compactGraphics, node, compactImage.getBounds().toFloat(), 1.f, profile);
    REQUIRE(widget.renderDataForAutomation().surface == expanded.surface);
    REQUIRE(widget.renderDataForAutomation().columns == expanded.columns);
    REQUIRE(widget.panelRenderStatsForAutomation().surfaceRebuildCount == surfaceRebuilds);

    for (const char* value : { "0.62", "0.78" }) {
        for (auto& parameter : node.parameters) {
            if (parameter.id == "red") {
                parameter.value = value;
            }
        }
        widget.syncFromNode(node);
        widget.paintCompact(compactGraphics, node, compactImage.getBounds().toFloat(), 1.f, profile);
        REQUIRE(widget.renderDataForAutomation().surface == expanded.surface);
        REQUIRE(widget.renderDataForAutomation().columns == expanded.columns);
        REQUIRE(widget.panelRenderStatsForAutomation().surfaceRebuildCount == surfaceRebuilds);
    }

    widget.paintExpanded(expandedGraphics, node, expandedImage.getBounds().toFloat());
    REQUIRE(widget.renderDataForAutomation().surface == expanded.surface);
    REQUIRE(widget.renderDataForAutomation().columns == expanded.columns);
    REQUIRE(widget.panelRenderStatsForAutomation().surfaceRebuildCount == surfaceRebuilds);

    widget.clearExpandedPanelHostDelegate(nullptr);
    widget.paintCompact(compactGraphics, node, compactImage.getBounds().toFloat(), 1.f, profile);
    REQUIRE(widget.renderDataForAutomation().columns == 96);
}

TEST_CASE("Compact bipolar spectral surface updates when its shader changes",
        "[cycle-v2][nodes][trimesh][compact][surface]") {
    ScopedJuceInitialiser_GUI juce;
    const int previousStyle = ScalarSurfaceMaterial::bipolarMagnitudeStyleIndex();
    const Node node { "mesh", NodeKind::TrilinearMesh, {}, {}, {}, {}, {} };
    const TrimeshRenderProfile profile = TrimeshRenderProfile::fromSemantic({
            PortDomain::SpectralMagnitudeSignal,
            RenderScalePolicy::Bipolar,
            RenderSemanticRole::SpectralMagnitudeBipolar
    });
    TrimeshWidget widget;
    Image original(Image::ARGB, 220, 180, true);
    Image configured(Image::ARGB, 220, 180, true);

    ScalarSurfaceMaterial::setBipolarMagnitudeStyleIndex(-1);
    Graphics originalGraphics(original);
    widget.paintCompact(originalGraphics, node, original.getBounds().toFloat(), 1.f, profile);
    const TrimeshRenderData originalData = widget.renderDataForAutomation();

    ScalarSurfaceMaterial::setBipolarMagnitudeStyleIndex((int) ScalarSurfaceTimeStyle::IcyHot13);
    Graphics configuredGraphics(configured);
    widget.paintCompact(configuredGraphics, node, configured.getBounds().toFloat(), 1.f, profile);
    const TrimeshRenderData configuredData = widget.renderDataForAutomation();
    ScalarSurfaceMaterial::setBipolarMagnitudeStyleIndex(previousStyle);

    bool appearanceChanged = false;
    for (int y = 0; y < original.getHeight() && !appearanceChanged; ++y) {
        for (int x = 0; x < original.getWidth(); ++x) {
            if (original.getPixelAt(x, y) != configured.getPixelAt(x, y)) {
                appearanceChanged = true;
                break;
            }
        }
    }
    REQUIRE(appearanceChanged);
    REQUIRE(configuredData.surface == originalData.surface);
}

namespace {

std::vector<ResponsiveUndoableAction*> membershipActions(Interactor& source) {
    auto& watcher = source.getSingletonRepo()->get<EditWatcher>("EditWatcher");
    Array<const UndoableAction*> recorded;
    watcher.getUndoManager().getActionsInCurrentTransaction(recorded);
    std::vector<ResponsiveUndoableAction*> result;
    for (const auto* item : recorded) {
        auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<UndoableAction*>(item));
        REQUIRE(action != nullptr);
        result.push_back(action);
    }
    return result;
}

void drainMembership(const std::vector<ResponsiveUndoableAction*>& actions) {
    for (auto* action : actions) {
        action->handleUpdateNowIfNeeded();
    }
}

}

TEST_CASE("Hosted Trimesh Delete uses its real borrowed mesh in both original interactors",
          "[cycle-v2][trimesh][interaction][membership-target]") {
    ScopedJuceInitialiser_GUI juce;
    bool surface3D = false;
    SECTION("Two dimensional authoring") {}
    SECTION("Three dimensional authoring") { surface3D = true; }
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    auto original = TrimeshMeshFactory::createDefaultMesh("membership-host");
    node.model = TrimeshNodeModelState::copyOf(*original, 2);
    original->destroy();
    TrimeshPanelBridge bridge;
    bridge.syncFromNode(node, 320, 96);
    auto* viewport = surface3D ? bridge.getPanel3DHostComponent() : bridge.getPanel2DHostComponent();
    viewport->setBounds(0, 0, 640, 280);
    viewport->addToDesktop(ComponentPeer::windowIsTemporary);
    viewport->setVisible(true);
    bridge.syncFromNode(node, 320, 96);
    Interactor& source = surface3D ? static_cast<Interactor&>(bridge.getInteractor3D())
                                   : static_cast<Interactor&>(bridge.getInteractor2D());
    Panel& panel = surface3D ? static_cast<Panel&>(bridge.getPanel3D())
                            : static_cast<Panel&>(bridge.getPanel2D());
    auto* canvas = panel.getComponent();
    REQUIRE(canvas != nullptr);
    Vertex2 world;
    if (surface3D) {
        const auto& pairs = bridge.getInteractor3D().getInterceptPairs();
        REQUIRE_FALSE(pairs.empty());
        world = { pairs.front().x, pairs.front().y };
    } else {
        const auto snapshot = source.rasterizerSnapshot();
        const auto& intercepts = snapshot.intercepts();
        const auto found = std::find_if(intercepts.begin(), intercepts.end(), [](const auto& intercept) {
            return intercept.cube != nullptr && intercept.x >= 0.f && intercept.x <= 1.f;
        });
        REQUIRE(found != intercepts.end());
        world = { found->x, found->y };
    }
    const Point<float> position(panel.sx(world.x), panel.sy(world.y));
    canvas->mouseMove(panelMouseEvent(*canvas, position, {}, position, false));
    canvas->mouseDown(panelMouseEvent(*canvas, position, ModifierKeys::leftButtonModifier, position, false));
    canvas->mouseUp(panelMouseEvent(*canvas, position, {}, position, false));
    REQUIRE_FALSE(source.getSelected().empty());
    auto& mesh = bridge.getModel().getMeshForPanel();
    const auto beforePoints = mesh.getVerts();
    const auto beforeCubes = mesh.getCubes();
    const auto target = source.captureMeshMembershipTarget();
    REQUIRE(target.resolve() == &mesh);
    REQUIRE(target.current());
    REQUIRE(canvas->keyPressed(KeyPress(KeyPress::deleteKey)));
    REQUIRE(mesh.getNumCubes() < int(beforeCubes.size()));
    REQUIRE(mesh.getNumVerts() < int(beforePoints.size()));
    const auto removedPoints = mesh.getVerts();
    const auto removedCubes = mesh.getCubes();
    auto actions = membershipActions(source);
    REQUIRE(actions.size() == 2);
    drainMembership(actions);
    auto& watcher = source.getSingletonRepo()->get<EditWatcher>("EditWatcher");
    REQUIRE(watcher.getUndoManager().undo());
    drainMembership(actions);
    REQUIRE(mesh.getVerts() == beforePoints);
    REQUIRE(mesh.getCubes() == beforeCubes);
    REQUIRE(watcher.getUndoManager().redo());
    drainMembership(actions);
    REQUIRE(mesh.getVerts() == removedPoints);
    REQUIRE(mesh.getCubes() == removedCubes);
    REQUIRE(target.resolve() == &mesh);
}

TEST_CASE("Borrowed Trimesh membership rejects same-address replacement and expired source actions",
          "[cycle-v2][trimesh][interaction][membership-target][lifetime]") {
    ScopedJuceInitialiser_GUI juce;
    SECTION("Queued actions cannot attach old objects to same-address successor contents") {
        Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
        auto original = TrimeshMeshFactory::createDefaultMesh("membership-epoch");
        node.model = TrimeshNodeModelState::copyOf(*original, 2);
        original->destroy();
        TrimeshPanelBridge bridge;
        bridge.syncFromNode(node, 320, 96);
        auto* viewport = bridge.getPanel2DHostComponent();
        viewport->setBounds(0, 0, 640, 280);
        auto& source = static_cast<TrimeshInteractor2D&>(bridge.getInteractor2D());
        auto& mesh = bridge.getModel().getMeshForPanel();
        const auto target = source.captureMeshMembershipTarget();
        source.getSelected().push_back(mesh.getVerts().front());
        source.deleteSelected();
        auto actions = membershipActions(source);
        REQUIRE(actions.size() == 2);
        REQUIRE(target.resolve() == &mesh);
        auto changed = std::make_unique<Mesh>();
        changed->deepCopy(&mesh);
        changed->getVerts().front()->values[Vertex::Amp] = 0.83f;
        node.model = TrimeshNodeModelState::copyOf(*changed, 3);
        changed->destroy();
        bridge.syncFromNode(node, 320, 96);
        REQUIRE(&bridge.getModel().getMeshForPanel() == &mesh);
        REQUIRE(target.resolve() == nullptr);
        REQUIRE_FALSE(target.current());
        const auto successorPoints = mesh.getVerts();
        const auto successorCubes = mesh.getCubes();
        drainMembership(actions);
        auto& watcher = source.getSingletonRepo()->get<EditWatcher>("EditWatcher");
        REQUIRE(watcher.getUndoManager().undo());
        drainMembership(actions);
        REQUIRE(mesh.getVerts() == successorPoints);
        REQUIRE(mesh.getCubes() == successorCubes);
        REQUIRE(mesh.getVerts().front()->values[Vertex::Amp] == 0.83f);
    }
    SECTION("Queued roles outlive their real interactor without touching expired source state") {
        TrimeshPanelEnvironment environment;
        auto mesh = TrimeshMeshFactory::createDefaultMesh("membership-retirement");
        auto source = std::make_unique<TrimeshInteractor2D>(&environment.getRepo(), "retired-member-source",
                Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
        source->init();
        source->setMesh(mesh.get());
        const auto target = source->captureMeshMembershipTarget();
        source->getSelected().push_back(mesh->getVerts().front());
        source->deleteSelected();
        auto actions = membershipActions(*source);
        REQUIRE(actions.size() == 2);
        const auto points = mesh->getVerts();
        const auto cubes = mesh->getCubes();
        source.reset();
        REQUIRE(target.resolve() == nullptr);
        REQUIRE_FALSE(target.current());
        REQUIRE_FALSE(target.effective());
        drainMembership(actions);
        auto& watcher = environment.getRepo().get<EditWatcher>("EditWatcher");
        REQUIRE(watcher.getUndoManager().undo());
        drainMembership(actions);
        REQUIRE(mesh->getVerts() == points);
        REQUIRE(mesh->getCubes() == cubes);
        mesh->destroy();
    }
}
