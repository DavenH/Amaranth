#include <catch2/catch_test_macros.hpp>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

#include "EnvelopeConstructionProof.h"
#include "../../EnvRasterizerServices.h"
#include "../../../Inter/EnvelopeInter2D.h"
#include "../../../UI/Panels/Morphing/MorphPanel.h"
#include "../../../Util/CycleEnums.h"

namespace EnvelopeConstructionProof {
    namespace {
        juce::var frames(const std::vector<VertexFrame>& values, const Identities& identities) {
            juce::Array<juce::var> result;
            for (const auto& frame : values) {
                result.add(juce::Array<juce::var> { identities.vertex(frame.vert),
                        floatBits(frame.origin.x), floatBits(frame.origin.y),
                        floatBits(frame.lastValid.x), floatBits(frame.lastValid.y) });
            }
            return result;
        }

        template<size_t Size>
        juce::var integers(const int (&values)[Size]) {
            juce::Array<juce::var> result;
            for (int value : values) {
                result.add(value);
            }
            return result;
        }

        template<size_t Size>
        juce::var booleans(const bool (&values)[Size]) {
            juce::Array<juce::var> result;
            for (bool value : values) {
                result.add(value);
            }
            return result;
        }
    }

    void RasterHook::preUpdateHook(int type) {
        if (observe) {
            observe(group, type, true);
        }
    }

    void RasterHook::postUpdateHook(int type) {
        if (observe) {
            observe(group, type, false);
        }
    }

    Fixture::Fixture() :
            harness     (std::make_unique<CycleTestSupport::CycleTestHarness>())
        ,   suppression (std::make_unique<CycleTestSupport::ScopedPresetLoadSuppression>(repo())) {
        identities.refresh(library());
        subscription = library().subscribe(*this);
        interactor().addListener(this);
        watcher().addClient(this);
        for (int group = 0; group < static_cast<int>(hooks.size()); ++group) {
            hooks[static_cast<size_t>(group)].group = group;
            hooks[static_cast<size_t>(group)].observe = [this](int id, int type, bool before) {
                observeRasterizer(id, type, before);
            };
            rasterizer(group).addListener(&hooks[static_cast<size_t>(group)]);
            rasterizer(group).setMesh(library().getCurrentEnvMesh(group));
            rasterizer(group).cleanUp();
        }
        selectGroup(LayerGroups::GroupVolume);
        watcher().reset();
    }

    Fixture::~Fixture() {
        recording = false;
        for (auto& hook : hooks) {
            hook.observe = {};
        }
        interactor().removeListener(this);
        subscription.reset();
        interactor().resetState();
        interactor().setRasterizer(nullptr);
        for (int group = 0; group < static_cast<int>(hooks.size()); ++group) {
            rasterizer(group).setMesh(static_cast<EnvelopeMesh*>(nullptr));
            rasterizer(group).cleanUp();
        }
        suppression.reset();
        harness.reset();
    }

    SingletonRepo& Fixture::repo() const { return harness->getRepo(); }
    MeshLibrary& Fixture::library() const { return repo().get<MeshLibrary>("MeshLibrary"); }
    EnvelopeInter2D& Fixture::interactor() const { return repo().get<EnvelopeInter2D>("EnvelopeInter2D"); }
    MorphPanel& Fixture::morph() const { return repo().get<MorphPanel>("MorphPanel"); }
    EditWatcher& Fixture::watcher() const { return repo().get<EditWatcher>("EditWatcher"); }

    int& Fixture::setting(int key) const {
        return repo().get<Settings>("Settings").getGlobalSetting(key);
    }

    EnvRasterizer& Fixture::rasterizer(int group) const {
        auto* result = interactor().getRast(group);
        REQUIRE(result != nullptr);
        return *result;
    }

    void Fixture::selectGroup(int group) {
        setting(AppSettings::CurrentEnvGroup) = group;
        interactor().layerType = group;
        if (group == LayerGroups::GroupWavePitch) {
            interactor().setRasterizer(&repo().get<FXRasterizer>("EnvWavePitchRast"));
        } else {
            interactor().setRasterizer(&rasterizer(group));
        }
    }

    void Fixture::ranges(
            const std::array<float, 3>& position,
            const std::array<float, 3>& depth,
            bool enabled) {
        const int dimensions[] { Vertex::Time, Vertex::Red, Vertex::Blue };
        const int settings[] { AppSettings::UseYellowDepth, AppSettings::UseRedDepth, AppSettings::UseBlueDepth };
        for (size_t index = 0; index < position.size(); ++index) {
            morph().setValue(dimensions[index], position[index]);
            morph().setViewDepth(dimensions[index], depth[index]);
            setting(settings[index]) = enabled;
        }
    }

    void Fixture::seedSelection() {
        auto* mesh = interactor().getMesh();
        REQUIRE(mesh != nullptr);
        REQUIRE_FALSE(mesh->getCubes().empty());
        auto* vertex = mesh->getCubes().front()->getVertex(0);
        auto& state = interactor().state;
        interactor().getSelected() = { vertex };
        state.currentCube = mesh->getCubes().front();
        state.currentVertex = vertex;
        state.selectedFrame.emplace_back(vertex, Vertex2(0.23f, 0.41f));
        state.singleXY.emplace_back(vertex, Vertex2(0.17f, 0.39f));
        state.flags[PanelState::DidMeshChange] = true;
        state.mouseFlags[PanelState::MouseOver] = true;
        state.actionState = PanelState::DraggingVertex;
        interactor().finalSelection.setBounds(7, 11, 17, 23);
        interactor().selectionCorners.emplace_back(0.2f, 0.4f);
    }

    void Fixture::addUnrelatedLayers(int count) {
        for (int index = 0; index < count; ++index) {
            library().addLayer(LayerGroups::GroupTime);
        }
        identities.refresh(library());
    }

    Mesh& Fixture::standalone(const juce::String& name, bool envelope) {
        std::unique_ptr<Mesh, MeshDestroyer> value(envelope ? new EnvelopeMesh(name) : new Mesh(name));
        identities.remember("standalone/" + name, value.get());
        standaloneMeshes.push_back(std::move(value));
        return *standaloneMeshes.back();
    }

    juce::var Fixture::layout() const {
        juce::Array<juce::var> result;
        for (int id = 0; id < library().getNumGroups(); ++id) {
            const auto& group = library().getLayerGroup(id);
            result.add(juce::Array<juce::var> { id, group.meshType, group.size(), group.current });
        }
        return result;
    }

    juce::var Fixture::rasterizerBinding() const {
        if (!interactor().hasRasterizer()) {
            return {};
        }
        const auto bound = interactor().rasterizerSnapshot();
        for (int group = 0; group < static_cast<int>(hooks.size()); ++group) {
            const auto candidate = rasterizer(group).snapshotView();
            if (&bound.intercepts() == &candidate.intercepts()) {
                return group;
            }
        }
        const auto wavePitch = repo().get<FXRasterizer>("EnvWavePitchRast").snapshotView();
        REQUIRE(&bound.intercepts() == &wavePitch.intercepts());
        return LayerGroups::GroupWavePitch;
    }

    juce::var Fixture::interactionState() const {
        auto result = PresetJson::object();
        const auto& state = interactor().state;
        const auto& selection = interactor().finalSelection;
        result->setProperty("currentVertex", identities.vertex(state.currentVertex));
        result->setProperty("currentCube", identities.cube(state.currentCube));
        result->setProperty("currentIntercept", state.currentIcpt);
        result->setProperty("flags", booleans(state.flags));
        result->setProperty("mouseFlags", booleans(state.mouseFlags));
        result->setProperty("values", integers(state.values));
        result->setProperty("action", static_cast<int>(state.actionState));
        result->setProperty("selectedFrames", frames(state.selectedFrame, identities));
        result->setProperty("singleHorz", frames(state.singleHorz, identities));
        result->setProperty("singleXY", frames(state.singleXY, identities));
        result->setProperty("singleAll", frames(state.singleAll, identities));
        result->setProperty("realValueBits", floatBits(state.realValues, PanelState::numRealValues));
        result->setProperty("mouseBits", juce::Array<juce::var> {
                floatBits(state.start.x), floatBits(state.start.y), floatBits(state.currentMouse.x),
                floatBits(state.currentMouse.y), floatBits(state.lastMouse.x), floatBits(state.lastMouse.y) });
        result->setProperty("depthVertices", static_cast<int>(interactor().depthVerts.size()));
        result->setProperty("selectionCorners", static_cast<int>(interactor().selectionCorners.size()));
        result->setProperty("finalSelection", juce::Array<juce::var> {
                selection.getX(), selection.getY(), selection.getWidth(), selection.getHeight() });
        result->setProperty("rasterizerBinding", rasterizerBinding());
        return PresetJson::toVar(result);
    }

    juce::var Fixture::insertionState() const {
        juce::Array<juce::var> position;
        juce::Array<juce::var> depth;
        for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            position.add(floatBits(morph().getValue(dimension)));
            depth.add(floatBits(morph().getDepth(dimension)));
        }
        auto result = PresetJson::object();
        result->setProperty("positionBits", position);
        result->setProperty("viewDepthBits", depth);
        result->setProperty("rangeEnabled", juce::Array<juce::var> {
                setting(AppSettings::UseYellowDepth), setting(AppSettings::UseRedDepth),
                setting(AppSettings::UseBlueDepth) });
        return PresetJson::toVar(result);
    }

    juce::var Fixture::state(Mesh* target) {
        auto result = PresetJson::object();
        juce::Array<juce::var> groups;
        for (int id = 0; id < library().getNumGroups(); ++id) {
            const auto& group = library().getLayerGroup(id);
            juce::Array<juce::var> selected;
            for (const auto* vertex : group.selected) {
                selected.add(identities.vertex(vertex));
            }
            groups.add(juce::Array<juce::var> { id, group.meshType, group.size(), group.current, juce::var(selected) });
        }
        juce::Array<juce::var> rasters;
        for (int group = 0; group < static_cast<int>(hooks.size()); ++group) {
            rasters.add(rasterizerState(rasterizer(group), identities));
        }
        auto& history = watcher().getUndoManager();
        result->setProperty("target", meshState(target, identities));
        result->setProperty("interaction", interactionState());
        result->setProperty("insertionSource", insertionState());
        result->setProperty("groups", groups);
        result->setProperty("rasterizers", rasters);
        result->setProperty("currentGroup", setting(AppSettings::CurrentEnvGroup));
        result->setProperty("layerType", interactor().layerType);
        result->setProperty("collision", setting(AppSettings::CollisionDetection));
        result->setProperty("suspendUndo", interactor().suspendUndo);
        result->setProperty("edited", watcher().getHaveEdited());
        result->setProperty("history", juce::Array<juce::var> {
                history.canUndo(), history.canRedo(), history.getUndoDescription(), history.getRedoDescription() });
        return PresetJson::toVar(result);
    }

    juce::var Fixture::record(const juce::String& name, Mesh* target, const std::function<void()>& action) {
        INFO("envelope construction phase=" << name.toStdString());
        identities.refresh(library());
        const auto before = state(target);
        events.clear();
        observedTarget = target;
        MeshOperationDiagnostics::reset();
        Mesh::resetJsonReadCount();
        {
            const juce::ScopedValueSetter<bool> measuring(recording, true);
            action();
        }
        const auto counts = operationCounts(MeshOperationDiagnostics::counts());
        identities.refresh(library());
        const auto after = state(target);
        REQUIRE(juce::JSON::toString(counts) == juce::JSON::toString(operationCounts(MeshOperationDiagnostics::counts())));
        auto result = PresetJson::object();
        result->setProperty("name", name);
        result->setProperty("before", before);
        result->setProperty("after", after);
        result->setProperty("events", events);
        result->setProperty("counts", counts);
        observedTarget = nullptr;
        return PresetJson::toVar(result);
    }

    void Fixture::observeRasterizer(int group, int type, bool before) {
        if (!recording) {
            return;
        }
        const auto counts = operationCounts(MeshOperationDiagnostics::counts());
        identities.refresh(library());
        auto result = PresetJson::object();
        result->setProperty("event", before ? "raster-pre" : "raster-post");
        result->setProperty("group", group);
        result->setProperty("updateType", type);
        result->setProperty("counts", counts);
        result->setProperty("state", state(observedTarget));
        REQUIRE(juce::JSON::toString(counts) == juce::JSON::toString(operationCounts(MeshOperationDiagnostics::counts())));
        events.add(PresetJson::toVar(result));
    }

    void Fixture::event(const char* name, int group, int index) {
        if (recording) {
            events.add(juce::Array<juce::var> { name, group, index });
        }
    }

    void Fixture::layerAdded(int group, int index) { event("layer-added", group, index); }
    void Fixture::layerChanged(int group, int index) { event("layer-changed", group, index); }
    void Fixture::effectiveMeshChanged(int group, Mesh*) { event("effective-mesh", group); }
    void Fixture::selectionChanged(Mesh*, const std::vector<VertexFrame>&) { event("selection-changed"); }
    void Fixture::cubesAdded(const std::vector<VertCube*>&) { event("cubes-added"); }
    void Fixture::cubesRemoved(const std::vector<VertCube*>&) { event("cubes-removed"); }
    void Fixture::updateTitle(const juce::String&) { event("watcher-title"); }
    void Fixture::notifyChange() { event("watcher-change"); }
}
