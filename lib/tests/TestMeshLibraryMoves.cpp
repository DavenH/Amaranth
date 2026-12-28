#include <array>
#include <functional>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>

namespace {
    using Cause = MeshLibrary::ChangeCause;
    using Status = MeshLibrary::LayerMoveResult::Status;

    struct Fixture {
        Fixture() : watcher(&repo), library(&repo) {
            repo.addExternal(&watcher);
            library.addGroup(MeshLibrary::TypeMesh);
            library.addGroup(MeshLibrary::TypeMesh);
            for (int index = 0; index < 3; ++index) {
                REQUIRE(library.addLayer(0));
                auto& layer = library.getLayer(0, index);
                layer.props->mode = index;
                layer.props->active = index != 1;
                layer.props->pan = .2f * index;
                layer.props->range = .3f * index;
                layer.props->scratchChan = index - 1;
                layer.safeForGuidePreparation = index != 1;
                layer.availability = index == 1 ? MeshLibrary::Availability::Quarantined
                                               : MeshLibrary::Availability::Available;
                layer.rejectedJSON = String(index);
                for (int vertex = 0; vertex <= index; ++vertex) {
                    layer.mesh->addVertex(new Vertex());
                }
            }
        }

        SingletonRepo repo;
        EditWatcher watcher;
        MeshLibrary library;
    };

    struct Event {
        Cause cause;
        bool effective;
        int current;
        int mode;

        bool operator==(const Event& other) const {
            return cause == other.cause && effective == other.effective
                    && current == other.current && mode == other.mode;
        }
    };

    struct Probe final : MeshLibrary::Listener {
        explicit Probe(MeshLibrary& library) : library(library) {}

        void layerChanged(int group, int, Cause cause, int sourceGroup) override {
            REQUIRE(sourceGroup == -1);
            record(group, cause, false);
            if (onLayer) {
                onLayer(cause);
            }
        }

        void effectiveMeshChanged(int group, Mesh*, Cause cause) override {
            record(group, cause, true);
        }

        void record(int group, Cause cause, bool effective) {
            events.push_back({ cause, effective, library.getCurrentIndex(group),
                               library.getCurrentProps(group)->mode });
            std::thread check([this] {
                const bool entered = library.getLock().tryEnter();
                gateReleased = gateReleased && entered;
                if (entered) {
                    library.getLock().exit();
                }
            });
            check.join();
        }

        MeshLibrary& library;
        std::vector<Event> events;
        std::function<void(Cause)> onLayer;
        bool gateReleased { true };
    };

    void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.vertexCopies == before.vertexCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }

    void requireEquivalent(Fixture& actual, Fixture& original) {
        REQUIRE(actual.library.getCurrentIndex(0) == original.library.getCurrentIndex(0));
        for (int index = 0; index < 3; ++index) {
            const auto& left = actual.library.getLayer(0, index);
            const auto& right = original.library.getLayer(0, index);
            REQUIRE(left.mesh->getNumVerts() == right.mesh->getNumVerts());
            REQUIRE(left.props->mode == right.props->mode);
            REQUIRE(left.props->active == right.props->active);
            REQUIRE(left.props->pan.getTargetValue() == right.props->pan.getTargetValue());
            REQUIRE(left.props->range == right.props->range);
            REQUIRE(left.props->scratchChan == right.props->scratchChan);
            REQUIRE(left.availability == right.availability);
            REQUIRE(left.safeForGuidePreparation == right.safeForGuidePreparation);
            REQUIRE(left.rejectedJSON == right.rejectedJSON);
        }
    }
}

TEST_CASE("Selected layer moves preserve the original selection then full-slot swap at constant cost",
          "[mesh-library][layer-move][complexity]") {
    for (const bool up : { false, true }) {
        for (const int unrelated : { 0, 128 }) {
            Fixture fixture;
            Fixture original;
            for (int index = 0; index < unrelated; ++index) {
                REQUIRE(fixture.library.addLayer(1));
            }
            const int from = up ? 0 : 1;
            const int to = up ? 1 : 0;
            fixture.library.setCurrentIndex(0, from);
            original.library.setCurrentIndex(0, from);
            const auto source = fixture.library.currentLayerTarget(0);
            const auto destination = fixture.library.layerTarget(source, to);
            const auto untouched = fixture.library.layerTarget(source, 2);
            auto* movedMesh = fixture.library.getMesh(0, from);
            auto* movedProps = fixture.library.getProps(0, from);
            auto* displacedMesh = fixture.library.getMesh(0, to);
            auto* displacedProps = fixture.library.getProps(0, to);
            Probe probe(fixture.library);
            const auto subscription = fixture.library.subscribe(probe);
            const auto dependencies = fixture.library.dependencyRebuildCount();
            const auto copies = MeshOperationDiagnostics::counts();

            const auto result = fixture.library.moveCurrentLayer(source, up);

            REQUIRE(result.status == Status::Moved);
            REQUIRE(fixture.library.isCurrentLayerTarget(result.currentTarget));
            REQUIRE(result.currentTarget.layer == to);
            REQUIRE(result.currentTarget.generation == source.generation);
            REQUIRE_FALSE(fixture.library.isLayerTarget(source));
            REQUIRE_FALSE(fixture.library.isLayerTarget(destination));
            REQUIRE(fixture.library.isLayerTarget(untouched));
            REQUIRE(fixture.library.getMesh(0, to) == movedMesh);
            REQUIRE(fixture.library.getProps(0, to) == movedProps);
            REQUIRE(fixture.library.getMesh(0, from) == displacedMesh);
            REQUIRE(fixture.library.getProps(0, from) == displacedProps);
            REQUIRE(probe.events == std::vector<Event> {
                    { Cause::Selection, false, to, to }, { Cause::Selection, true, to, to },
                    { Cause::Reorder, false, to, from } });
            REQUIRE(probe.gateReleased);
            REQUIRE(fixture.library.dependencyRebuildCount() == dependencies);
            requireNoCopies(copies);

            // Independent original LayerSelectorPanel call sequence, unchanged.
            original.library.setCurrentIndex(0, to);
            original.library.moveLayer(0, from, to);
            requireEquivalent(fixture, original);
        }
    }
}

TEST_CASE("Boundary attempts are accepted without storage changes and stale move targets publish nothing",
          "[mesh-library][layer-move]") {
    Fixture fixture;
    Probe probe(fixture.library);
    const auto subscription = fixture.library.subscribe(probe);
    const auto first = fixture.library.currentLayerTarget(0);
    const auto boundary = fixture.library.moveCurrentLayer(first, false);
    REQUIRE(boundary);
    REQUIRE(boundary.status == Status::Boundary);
    REQUIRE(boundary.currentTarget.slot == first.slot);
    REQUIRE(fixture.library.isCurrentLayerTarget(boundary.currentTarget));
    REQUIRE(probe.events.empty());
    fixture.library.setCurrentIndex(0, 2);
    probe.events.clear();
    const auto last = fixture.library.currentLayerTarget(0);
    REQUIRE(fixture.library.moveCurrentLayer(last, true).status == Status::Boundary);
    REQUIRE(fixture.library.moveCurrentLayer(first, true).status == Status::Rejected);
    REQUIRE(fixture.library.moveCurrentLayer({}, true).status == Status::Rejected);
    fixture.library.getLayerGroup(0).availability = MeshLibrary::Availability::Quarantined;
    REQUIRE(fixture.library.moveCurrentLayer(last, false).status == Status::Rejected);
    REQUIRE(probe.events.empty());
    REQUIRE(fixture.library.isCurrentLayerTarget(last));
}

TEST_CASE("Selection callbacks cannot retarget a captured layer swap after replacing either slot or the document",
          "[mesh-library][layer-move][reentrant]") {
    enum class Interruption { Redirect, SourceSlot, DestinationSlot, Load, Mutability };
    for (const auto interruption : { Interruption::Redirect, Interruption::SourceSlot,
            Interruption::DestinationSlot, Interruption::Load, Interruption::Mutability }) {
        Fixture fixture;
        const auto source = fixture.library.currentLayerTarget(0);
        Probe probe(fixture.library);
        bool interrupted = false;
        std::array<Mesh*, 3> afterCallback {};
        int selectedAfterCallback = -1;
        probe.onLayer = [&](Cause cause) {
            if (cause != Cause::Selection || interrupted) {
                return;
            }
            interrupted = true;
            switch (interruption) {
                case Interruption::Redirect: fixture.library.setCurrentIndex(0, 2); break;
                case Interruption::SourceSlot: fixture.library.moveLayer(0, 0, 2); break;
                case Interruption::DestinationSlot: fixture.library.moveLayer(0, 1, 2); break;
                case Interruption::Load:
                    fixture.library.destroy();
                    fixture.library.addGroup(MeshLibrary::TypeMesh);
                    for (int index = 0; index < 3; ++index) {
                        REQUIRE(fixture.library.addLayer(0));
                    }
                    break;
                case Interruption::Mutability:
                    fixture.library.getLayerGroup(0).availability = MeshLibrary::Availability::Quarantined;
                    break;
            }
            for (int index = 0; index < 3; ++index) {
                afterCallback[static_cast<std::size_t>(index)] = fixture.library.getMesh(0, index);
            }
            selectedAfterCallback = fixture.library.getCurrentIndex(0);
        };
        const auto subscription = fixture.library.subscribe(probe);

        REQUIRE(fixture.library.moveCurrentLayer(source, true).status == Status::Rejected);

        REQUIRE(interrupted);
        REQUIRE(fixture.library.getCurrentIndex(0) == selectedAfterCallback);
        for (int index = 0; index < 3; ++index) {
            REQUIRE(fixture.library.getMesh(0, index) == afterCallback[static_cast<std::size_t>(index)]);
        }
        for (const auto& event : probe.events) {
            REQUIRE(event.cause != Cause::Reorder);
        }
        REQUIRE(probe.gateReleased);
    }
}

TEST_CASE("A move returns its owning final target captured before synchronous reorder publication",
          "[mesh-library][layer-move][reentrant]") {
    Fixture fixture;
    const auto source = fixture.library.currentLayerTarget(0);
    MeshLibrary::LayerTarget published;
    Probe probe(fixture.library);
    probe.onLayer = [&](Cause cause) {
        if (cause == Cause::Reorder) {
            published = fixture.library.currentLayerTarget(0);
            fixture.library.moveLayer(0, 1, 2);
        }
    };
    const auto subscription = fixture.library.subscribe(probe);

    const auto result = fixture.library.moveCurrentLayer(source, true);

    REQUIRE(result.status == Status::Moved);
    REQUIRE(result.currentTarget.generation == published.generation);
    REQUIRE(result.currentTarget.slot == published.slot);
    REQUIRE(result.currentTarget.group == published.group);
    REQUIRE(result.currentTarget.layer == published.layer);
    REQUIRE_FALSE(fixture.library.isCurrentLayerTarget(result.currentTarget));
    REQUIRE(fixture.library.getCurrentProps(0)->mode == 2);
}
