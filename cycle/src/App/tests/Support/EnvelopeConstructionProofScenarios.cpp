#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/VertCube.h>

#include "EnvelopeConstructionProof.h"
#include "../../MeshDefaults.h"
#include "../../../Inter/EnvelopeInter2D.h"
#include "../../../Util/CycleEnums.h"

namespace EnvelopeConstructionProof {
    namespace {
        juce::String groupName(int group) {
            switch (group) {
                case LayerGroups::GroupVolume: return "volume";
                case LayerGroups::GroupPitch: return "pitch";
                case LayerGroups::GroupScratch: return "scratch";
                case LayerGroups::GroupWavePitch: return "wave-pitch";
                default: FAIL("Unexpected construction proof group");
            }
            return {};
        }

        void requireNoPersistence(const juce::var& phase) {
            const auto counts = PresetJson::property(phase, "counts");
            for (const char* key : { "deepMeshCopies", "jsonWrites", "xmlWrites", "jsonReads" }) {
                REQUIRE(PresetJson::intProperty(counts, key, -1) == 0);
            }
        }

        void requireNoop(const juce::var& phase) {
            REQUIRE(juce::JSON::toString(PresetJson::property(phase, "before"))
                    == juce::JSON::toString(PresetJson::property(phase, "after")));
            const auto events = PresetJson::property(phase, "events");
            REQUIRE(events.isArray());
            REQUIRE(events.getArray()->isEmpty());
            requireNoPersistence(phase);
            const auto counts = PresetJson::property(phase, "counts");
            REQUIRE(PresetJson::intProperty(counts, "vertexCopies", -1) == 0);
            REQUIRE(PresetJson::intProperty(counts, "ownerEntriesCopied", -1) == 0);
        }

        void requireDefaultTopology(const EnvelopeMesh& mesh, int group) {
            const int cubes = group == LayerGroups::GroupVolume ? 7 : 2;
            REQUIRE(mesh.getNumCubes() == cubes);
            REQUIRE(mesh.getNumVerts() == cubes * static_cast<int>(VertCube::numVerts));
            REQUIRE(mesh.loopCubes.empty());
            REQUIRE(mesh.sustainCubes.size() == 1);
            REQUIRE(mesh.sustainCubes.count(mesh.getCubes()[group == LayerGroups::GroupVolume ? 3 : 1]) == 1);
            for (int cubeIndex = 0; cubeIndex < cubes; ++cubeIndex) {
                const auto* cube = mesh.getCubes()[static_cast<size_t>(cubeIndex)];
                for (int corner = 0; corner < static_cast<int>(VertCube::numVerts); ++corner) {
                    const auto* vertex = cube->getVertex(corner);
                    REQUIRE(vertex == mesh.getVerts()[static_cast<size_t>(cubeIndex * 8 + corner)]);
                    REQUIRE(vertex->owners.size() == 1);
                    REQUIRE(vertex->owners.getFirst() == cube);
                }
            }
        }

        void requireDefaultHooks(const juce::var& phase, int group) {
            const auto before = PresetJson::property(phase, "before");
            const auto after = PresetJson::property(phase, "after");
            for (const char* key : { "currentGroup", "layerType", "collision", "suspendUndo", "edited", "history", "insertionSource" }) {
                REQUIRE(juce::JSON::toString(PresetJson::property(before, key))
                        == juce::JSON::toString(PresetJson::property(after, key)));
            }
            const auto events = PresetJson::property(phase, "events");
            REQUIRE(events.isArray());
            REQUIRE(events.getArray()->size() == 4);
            for (int index = 0; index < 4; ++index) {
                const auto& event = events.getArray()->getReference(index);
                REQUIRE(PresetJson::stringProperty(event, "event") == (index % 2 == 0 ? "raster-pre" : "raster-post"));
                REQUIRE(PresetJson::intProperty(event, "group", -1) == group);
                REQUIRE(PresetJson::intProperty(event, "updateType", -1) == Update);
                const auto state = PresetJson::property(event, "state");
                REQUIRE(PresetJson::intProperty(state, "currentGroup", -1)
                        == (index < 2 ? PresetJson::intProperty(before, "currentGroup", -1) : group));
                REQUIRE(PresetJson::intProperty(state, "layerType", -1) == group);
                REQUIRE(PresetJson::boolProperty(state, "suspendUndo")
                        == (index < 2 || PresetJson::boolProperty(before, "suspendUndo")));
            }
        }

        juce::var defaults(Fixture& fixture, const juce::String& name, int group, EnvelopeMesh& mesh) {
            const auto phase = fixture.record(name, &mesh, [&] {
                MeshDefaults::initialiseIfNeeded(&fixture.repo(), group, &mesh);
            });
            requireDefaultTopology(mesh, group);
            requireDefaultHooks(phase, group);
            requireNoPersistence(phase);
            REQUIRE(fixture.interactor().state.currentVertex == nullptr);
            REQUIRE(fixture.library().getLayerGroup(group).selected.empty());
            return phase;
        }

        void append(Fixture& fixture, float phase, float amplitude, float curve) {
            REQUIRE(fixture.interactor().addNewCube(0.f, phase, amplitude, curve));
        }

        void captureFresh(juce::Array<juce::var>& phases) {
            for (int original : { LayerGroups::GroupVolume, LayerGroups::GroupPitch,
                                  LayerGroups::GroupScratch, LayerGroups::GroupWavePitch }) {
                Fixture fixture;
                fixture.ranges({ 0.f, 0.f, 0.f }, { 1.f, 1.f, 1.f }, false);
                for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
                    fixture.selectGroup(original);
                    fixture.interactor().suspendUndo = original == LayerGroups::GroupPitch;
                    fixture.setting(AppSettings::CollisionDetection) = group != LayerGroups::GroupPitch;
                    auto* mesh = fixture.library().getCurrentEnvMesh(group);
                    REQUIRE(mesh != nullptr);
                    const auto name = "fresh/" + groupName(group) + "/from-" + groupName(original);
                    phases.add(defaults(fixture, name, group, *mesh));
                    REQUIRE(fixture.interactor().hasRasterizer() == (original != LayerGroups::GroupWavePitch));
                    if (original == LayerGroups::GroupVolume) {
                        const auto repeat = fixture.record(name + "/repeat", mesh, [&] {
                            MeshDefaults::initialiseIfNeeded(&fixture.repo(), group, mesh);
                        });
                        requireNoop(repeat);
                        phases.add(repeat);
                    }
                }
            }
        }

        void captureRanges(juce::Array<juce::var>& phases) {
            for (bool clipped : { false, true }) {
                Fixture fixture;
                fixture.ranges(clipped ? std::array<float, 3> { 1.f, 1.f, 0.f }
                                       : std::array<float, 3> { 0.33f, 0.25f, 0.5f },
                               clipped ? std::array<float, 3> { 0.f, -0.25f, 2.f }
                                       : std::array<float, 3> { 0.2f, 0.375f, 0.25f }, true);
                const MorphPosition view(0.4f, clipped ? 0.9995f : 0.4f, 0.6f);
                for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
                    fixture.selectGroup(LayerGroups::GroupPitch);
                    auto* mesh = fixture.library().getCurrentEnvMesh(group);
                    REQUIRE(mesh != nullptr);
                    auto& rasterizer = fixture.rasterizer(group);
                    rasterizer.setMorphPosition(view);
                    rasterizer.setMode(EnvRasterizer::Releasing);
                    const auto name = juce::String(clipped ? "range/clipped/" : "range/nonzero/") + groupName(group);
                    phases.add(defaults(fixture, name, group, *mesh));
                    const auto first = rasterizer.snapshotView();
                    REQUIRE(first.colorPoints().empty());
                    phases.add(fixture.record(name + "/next-real-update", mesh, [&] {
                        rasterizer.update(Update);
                    }));
                    const auto next = rasterizer.snapshotView();
                    REQUIRE_FALSE(next.colorPoints().empty());
                }
            }
        }

        void captureScratchSelection(juce::Array<juce::var>& phases) {
            Fixture fixture;
            fixture.selectGroup(LayerGroups::GroupScratch);
            fixture.interactor().suspendUndo = true;
            append(fixture, 0.23f, 0.41f, 0.27f);
            fixture.rasterizer(LayerGroups::GroupScratch).update(Update);
            fixture.seedSelection();
            auto* original = fixture.library().getCurrentEnvMesh(LayerGroups::GroupScratch);
            phases.add(fixture.record("scratch/add-real-library-layer", original, [&] {
                fixture.library().addLayer(LayerGroups::GroupScratch);
            }));
            auto& group = fixture.library().getLayerGroup(LayerGroups::GroupScratch);
            auto* added = dynamic_cast<EnvelopeMesh*>(group.layers.back().mesh);
            REQUIRE(added != nullptr);
            phases.add(defaults(fixture, "scratch/default-noncurrent-selected-layer", LayerGroups::GroupScratch, *added));
            REQUIRE(group.current == 0);
            REQUIRE(fixture.library().getCurrentEnvMesh(LayerGroups::GroupScratch) == original);
            REQUIRE(fixture.rasterizer(LayerGroups::GroupScratch).getEnvMesh() == added);
            REQUIRE(fixture.interactor().state.selectedFrame.empty());
            REQUIRE(fixture.interactor().selectionCorners.empty());
        }

        void captureGuards(juce::Array<juce::var>& phases) {
            Fixture fixture;
            fixture.selectGroup(LayerGroups::GroupPitch);
            fixture.interactor().suspendUndo = true;
            append(fixture, 0.31f, 0.57f, 0.43f);
            fixture.seedSelection();
            auto& plain = fixture.standalone("plain-mesh", false);
            auto& vertexOnly = fixture.standalone("vertex-only", true);
            vertexOnly.addVertex(new Vertex(0.17f, 0.63f));
            auto& cubeOnly = fixture.standalone("cube-only", true);
            cubeOnly.addCube(new VertCube());
            auto& unsupported = fixture.standalone("unsupported-group", true);
            const std::pair<const char*, Mesh*> cases[] {
                    { "null", nullptr }, { "wrong-type", &plain },
                    { "vertex-only", &vertexOnly }, { "cube-only", &cubeOnly },
                    { "unsupported-group", &unsupported } };
            for (const auto& entry : cases) {
                const auto phase = fixture.record(juce::String("guard/") + entry.first, entry.second, [&] {
                    MeshDefaults::initialiseIfNeeded(&fixture.repo(),
                            entry.second == &unsupported ? LayerGroups::GroupOscPhase : LayerGroups::GroupVolume,
                            entry.second);
                });
                requireNoop(phase);
                phases.add(phase);
            }
            auto* populated = fixture.library().getCurrentEnvMesh(LayerGroups::GroupPitch);
            populated->loopCubes.insert(populated->getCubes().front());
            populated->sustainCubes.insert(populated->getCubes().front());
            const auto marked = fixture.record("guard/populated-retains-markers-and-selection", populated, [&] {
                MeshDefaults::initialiseIfNeeded(&fixture.repo(), LayerGroups::GroupPitch, populated);
            });
            requireNoop(marked);
            phases.add(marked);
        }

        void captureDirectPrimitives(juce::Array<juce::var>& phases) {
            Fixture fixture;
            auto& mesh = fixture.standalone("direct-primitives", false);
            auto* cube = new VertCube(&mesh);
            mesh.addCube(cube);
            MorphPosition box(0.375f, 0.2f, 0.6f);
            box.timeDepth = 0.25f;
            box.redDepth = 0.3f;
            box.blueDepth = 0.4f;
            phases.add(fixture.record("primitive/real-initVertsWithDepthDims", &mesh, [&] {
                MeshCubeConstruction::initialisePoint(*cube, box, 1.125f, -0.f);
            }));
            phases.add(fixture.record("primitive/real-envelope-adjustAddedLine", &mesh, [&] {
                fixture.interactor().adjustAddedLine(cube);
            }));
        }

        void captureEmptyAdditions(juce::Array<juce::var>& phases) {
            Fixture fixture;
            fixture.interactor().suspendUndo = true;
            fixture.ranges({ 0.9f, 1.f, 0.2f }, { 0.f, 0.f, 0.3f }, true);
            auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupVolume);
            phases.add(fixture.record("interactor/empty-snapshot-negative-curve", mesh, [&] {
                append(fixture, 0.21f, -0.f, -1.f);
            }));
            phases.add(fixture.record("interactor/still-empty-snapshot-explicit-curve", mesh, [&] {
                append(fixture, 0.73f, 0.19f, 1.25f);
            }));
            const auto snapshot = fixture.rasterizer(LayerGroups::GroupVolume).snapshotView();
            REQUIRE(snapshot.intercepts().empty());
            for (const auto* vertex : mesh->getVerts()) {
                REQUIRE(vertex->owners.size() == 1);
            }
        }

        void captureOneIntercept(juce::Array<juce::var>& phases, bool overlaps) {
            Fixture fixture;
            fixture.interactor().suspendUndo = true;
            auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupVolume);
            MorphPosition box(0.f, 0.f, 0.f);
            box.redDepth = overlaps ? 1.f : 0.25f;
            box.blueDepth = overlaps ? 1.f : 0.25f;
            REQUIRE(static_cast<Interactor&>(fixture.interactor()).addNewCube(0.f, 0.3f, 0.4f, 0.65f, box));
            fixture.rasterizer(LayerGroups::GroupVolume).setMorphPosition(MorphPosition(0.f, 0.1f, 0.1f));
            fixture.rasterizer(LayerGroups::GroupVolume).updateGeometry();
            fixture.ranges({ 0.f, overlaps ? 0.1f : 0.75f, overlaps ? 0.1f : 0.75f }, { 1.f, 1.f, 1.f }, false);
            const auto snapshot = fixture.rasterizer(LayerGroups::GroupVolume).snapshotView();
            REQUIRE(snapshot.intercepts().size() == 1);
            phases.add(fixture.record(overlaps ? "interactor/one-intercept-inherits-owner-order"
                                              : "interactor/one-intercept-no-overlap-fallback", mesh, [&] {
                append(fixture, 0.6f, 0.2f, -1.f);
            }));
            const auto* added = mesh->getCubes().back();
            for (const auto* vertex : added->lineVerts) {
                REQUIRE(vertex->owners.size() == (overlaps ? 2 : 1));
                REQUIRE(vertex->owners.getLast() == added);
                if (overlaps) {
                    REQUIRE(vertex->owners.getFirst() == mesh->getCubes().front());
                }
            }
        }

        void captureMultipleIntercepts(juce::Array<juce::var>& phases) {
            Fixture fixture;
            fixture.interactor().suspendUndo = true;
            append(fixture, 0.25f, 0.3f, 0.2f);
            append(fixture, 0.75f, 0.7f, 0.8f);
            auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupVolume);
            fixture.rasterizer(LayerGroups::GroupVolume).updateGeometry();
            const auto snapshot = fixture.rasterizer(LayerGroups::GroupVolume).snapshotView();
            REQUIRE(snapshot.intercepts().size() == 2);
            phases.add(fixture.record("interactor/multiple-intercepts-interior", mesh, [&] {
                append(fixture, 0.47f, 0.61f, -1.f);
            }));
            phases.add(fixture.record("interactor/multiple-intercepts-extrapolation", mesh, [&] {
                append(fixture, 0.91f, 0.17f, -1.f);
            }));
            for (const auto* vertex : mesh->getCubes().back()->lineVerts) {
                REQUIRE(vertex->owners.size() == 1);
                REQUIRE(vertex->owners.getFirst() == mesh->getCubes().back());
            }
        }

        void captureHistory(juce::Array<juce::var>& phases) {
            Fixture fixture;
            REQUIRE(fixture.interactor().display.get() != nullptr);
            REQUIRE(fixture.interactor().display->getWidth() > 0);
            REQUIRE(fixture.interactor().display->getHeight() > 0);
            fixture.setting(AppSettings::CollisionDetection) = false;
            auto* original = fixture.library().getCurrentEnvMesh(LayerGroups::GroupVolume);
            phases.add(fixture.record("history/real-interactor-commit", original, [&] {
                append(fixture, 0.37f, 0.59f, 0.43f);
            }));
            REQUIRE(fixture.watcher().getUndoManager().canUndo());
            fixture.library().addLayer(LayerGroups::GroupVolume);
            auto* target = fixture.library().getEnvMesh(LayerGroups::GroupVolume, 1);
            REQUIRE(target != nullptr);
            phases.add(defaults(fixture, "history/default-retains-existing-action", LayerGroups::GroupVolume, *target));
            phases.add(fixture.record("history/undo-original-add-not-defaults", original, [&] {
                fixture.watcher().undo();
            }));
            REQUIRE(original->getNumCubes() == 0);
            REQUIRE(target->getNumCubes() == 7);
            phases.add(fixture.record("history/redo-original-add-not-defaults", original, [&] {
                fixture.watcher().redo();
            }));
            REQUIRE(original->getNumCubes() == 1);
            REQUIRE(target->getNumCubes() == 7);
        }

        void captureCosts(juce::Array<juce::var>& phases) {
            juce::String firstCounts;
            for (int unrelated : { 0, 64 }) {
                Fixture fixture;
                fixture.addUnrelatedLayers(unrelated);
                auto* mesh = fixture.library().getCurrentEnvMesh(LayerGroups::GroupScratch);
                const auto phase = defaults(fixture, "cost/default-with-" + juce::String(unrelated)
                        + "-unrelated-layers", LayerGroups::GroupScratch, *mesh);
                const auto counts = juce::JSON::toString(PresetJson::property(phase, "counts"));
                if (unrelated == 0) {
                    firstCounts = counts;
                } else {
                    REQUIRE(counts == firstCounts);
                }
                phases.add(phase);
            }
        }
    }

    juce::var capture() {
        REQUIRE(MeshOperationDiagnostics::enabled());
        auto result = PresetJson::object();
        result->setProperty("schema", "cycle-envelope-construction-v1");
        result->setProperty("floatEncoding", "ieee754-binary32-hex");
        result->setProperty("diagnosticsEnabled", true);
        {
            Fixture fixture;
            result->setProperty("harnessSeedLayout", fixture.layout());
            result->setProperty("minimumLineLengthBits", floatBits(static_cast<float>(
                    fixture.repo().get<AppConstants>("AppConstants").getRealAppConstant(Constants::MinLineLength))));
        }
        result->setProperty("scope", "Original MeshDefaults and real Interactor entry points; no replacement recipes; async UI updates are not pumped");
        result->setProperty("observationLimits", "Private rasterizer request fields and offset-query counts are not introspected; depth enablement is observed through the next real update");
        juce::Array<juce::var> phases;
        captureFresh(phases);
        captureRanges(phases);
        captureScratchSelection(phases);
        captureGuards(phases);
        captureDirectPrimitives(phases);
        captureEmptyAdditions(phases);
        captureOneIntercept(phases, true);
        captureOneIntercept(phases, false);
        captureMultipleIntercepts(phases);
        captureHistory(phases);
        captureCosts(phases);
        result->setProperty("phases", phases);
        return PresetJson::toVar(result);
    }
}
