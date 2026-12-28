#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

namespace {
    using Cause = MeshLibrary::ChangeCause;

    struct Fixture {
        Fixture() : watcher(&repo), library(&repo) {
            repo.addExternal(&watcher);
            MeshLibrary::GroupBindings bindings;
            bindings.scratch = 0;
            bindings.scratchSourceGroups = { 1, 2 };
            library.setGroupBindings(bindings);
            for (int group = 0; group < 4; ++group) {
                library.addGroup(MeshLibrary::TypeMesh);
                REQUIRE(library.addLayer(group));
                REQUIRE(library.addLayer(group));
            }
            library.rebuildLayerDependencies(0);
        }

        SingletonRepo repo;
        EditWatcher watcher;
        MeshLibrary library;
    };

    struct Legacy final : MeshLibrary::Listener {
        explicit Legacy(std::vector<std::string>& order) : order(order) {}
        void layerChanged(int group, int index) override {
            order.push_back("legacy.layer");
            lastGroup = group;
            lastIndex = index;
            ++layers;
        }
        void effectiveMeshChanged(int, Mesh*) override {
            order.push_back("legacy.effective");
            ++meshes;
        }
        void layerAdded(int, int) override {
            order.push_back("legacy.added");
            ++added;
        }
        void layerRemoved(int, int) override {
            order.push_back("legacy.removed");
            ++removed;
        }
        std::vector<std::string>& order;
        int lastGroup { -1 };
        int lastIndex { -1 };
        int layers {};
        int meshes {};
        int added {};
        int removed {};
    };

    struct Typed final : MeshLibrary::Listener {
        explicit Typed(std::vector<std::string>& order) : order(order) {}
        void layerChanged(int, int) override { ++fallbacks; }
        void effectiveMeshChanged(int, Mesh*) override { ++fallbacks; }
        void layerAdded(int, int) override { ++fallbacks; }
        void layerRemoved(int, int) override { ++fallbacks; }
        void layerChanged(int, int, Cause cause, int sourceGroup) override {
            order.push_back("typed.layer");
            causes.push_back(cause);
            source = sourceGroup;
        }
        void effectiveMeshChanged(int, Mesh*, Cause cause) override {
            order.push_back("typed.effective");
            causes.push_back(cause);
        }
        void layerAdded(int, int, Cause cause) override {
            order.push_back("typed.added");
            membership.push_back(cause);
        }
        void layerRemoved(int, int, Cause cause) override {
            order.push_back("typed.removed");
            membership.push_back(cause);
        }
        std::vector<std::string>& order;
        std::vector<Cause> causes;
        std::vector<Cause> membership;
        int source { -1 };
        int fallbacks {};
    };

    void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
    }
}

TEST_CASE("Library selection preserves legacy notification passes and carries explicit causes without rebuilding dependencies",
          "[mesh-library][changes][selection][complexity]") {
    for (int unrelated : { 0, 128 }) {
        Fixture fixture;
        for (int index = 0; index < unrelated; ++index) {
            REQUIRE(fixture.library.addLayer(3));
        }
        std::vector<std::string> order;
        Legacy legacy(order);
        Typed typed(order);
        const auto first = fixture.library.subscribe(legacy);
        const auto second = fixture.library.subscribe(typed);
        const auto rebuilds = fixture.library.dependencyRebuildCount();
        const auto copies = MeshOperationDiagnostics::counts();
        for (int selected : { 1, 0 }) {
            order.clear();
            typed.causes.clear();
            fixture.library.setCurrentIndex(1, selected);
            REQUIRE(order == std::vector<std::string> {
                    "legacy.layer", "typed.layer", "legacy.effective", "typed.effective" });
            REQUIRE(typed.causes == std::vector<Cause> { Cause::Selection, Cause::Selection });
            REQUIRE(legacy.lastGroup == 1);
            REQUIRE(legacy.lastIndex == selected);
            REQUIRE(fixture.library.dependencyRebuildCount() == rebuilds);
        }
        REQUIRE(legacy.layers == 2);
        REQUIRE(legacy.meshes == 2);
        REQUIRE(typed.fallbacks == 0);
        requireNoCopies(copies);
        order.clear();
        fixture.library.setCurrentIndex(1, 0);
        REQUIRE(order.empty());
    }
}

TEST_CASE("Scratch routing publishes the original Scratch event after exactly one authoritative index rebuild",
          "[mesh-library][changes][scratch-route]") {
    Fixture fixture;
    std::vector<std::string> order;
    Legacy legacy(order);
    Typed typed(order);
    const auto first = fixture.library.subscribe(legacy);
    const auto second = fixture.library.subscribe(typed);
    const auto rebuilds = fixture.library.dependencyRebuildCount();
    const auto copies = MeshOperationDiagnostics::counts();
    fixture.library.getCurrentProps(1)->scratchChan = 1;
    fixture.library.scratchRoutingChanged(1, 1);
    REQUIRE(fixture.library.dependencyRebuildCount() == rebuilds + 1);
    REQUIRE(fixture.library.getLayerGroup(0).sources[1].contains(1));
    REQUIRE(fixture.library.getCurrentIndex(0) == 0);
    REQUIRE(order == std::vector<std::string> { "legacy.layer", "typed.layer" });
    REQUIRE(typed.causes == std::vector<Cause> { Cause::ScratchRoute });
    REQUIRE(typed.source == 1);
    REQUIRE(legacy.lastGroup == 0);
    REQUIRE(legacy.lastIndex == 1);
    REQUIRE(typed.fallbacks == 0);
    requireNoCopies(copies);

    typed.causes.clear();
    REQUIRE_FALSE(fixture.library.layerChanged(0, 0));
    REQUIRE(fixture.library.dependencyRebuildCount() == rebuilds + 2);
    REQUIRE(typed.causes == std::vector<Cause> { Cause::Content });
    REQUIRE(typed.source == -1);
}

TEST_CASE("Membership causes identify selected slot replacement from owner stamps rather than pointer inference",
          "[mesh-library][changes][membership]") {
    Fixture fixture;
    std::vector<std::string> order;
    Legacy legacy(order);
    Typed typed(order);
    const auto legacySubscription = fixture.library.subscribe(legacy);
    const auto subscription = fixture.library.subscribe(typed);
    REQUIRE(fixture.library.addLayer(1));
    REQUIRE(order == std::vector<std::string> {
            "legacy.added", "typed.added", "legacy.effective", "typed.effective" });
    REQUIRE(typed.membership == std::vector<Cause> { Cause::EmptyAppend });
    REQUIRE(typed.causes == std::vector<Cause> { Cause::EmptyAppend });
    REQUIRE(fixture.library.getMesh(1, 2)->getNumVerts() == 0);
    order.clear();
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(1, 2));
    REQUIRE(order == std::vector<std::string> { "legacy.removed", "typed.removed" });
    REQUIRE(typed.membership == std::vector<Cause> { Cause::EmptyAppend, Cause::Content });
    const auto before = fixture.library.getCurrentLayer(1).mutationStamp;
    order.clear();
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(1, 0));
    REQUIRE(order == std::vector<std::string> { "legacy.removed", "typed.removed" });
    REQUIRE(fixture.library.getCurrentIndex(1) == 0);
    REQUIRE(fixture.library.getCurrentLayer(1).mutationStamp != before);
    REQUIRE(typed.membership == std::vector<Cause> { Cause::EmptyAppend, Cause::Content, Cause::Selection });
    REQUIRE(legacy.added == 1);
    REQUIRE(legacy.removed == 2);
    REQUIRE(typed.fallbacks == 0);
}

TEST_CASE("Atomic layer selection rejects stale slots without side effects and publishes explicit current-row intent outside its gate",
          "[mesh-library][changes][layer-selector-atomic]") {
    Fixture fixture;
    REQUIRE(fixture.library.addLayer(1));
    auto* mesh = fixture.library.getCurrentMesh(1);
    mesh->addVertex(new Vertex());
    auto& selected = fixture.library.getSelectedByType(1);
    selected.push_back(mesh->getVerts().front());
    const auto source = fixture.library.currentLayerTarget(1);
    const auto oldDestination = fixture.library.layerTarget(source, 1);
    fixture.library.moveLayer(1, 1, 2);
    std::vector<std::string> order;
    Legacy legacy(order);
    Typed typed(order);
    const auto first = fixture.library.subscribe(legacy);
    const auto second = fixture.library.subscribe(typed);
    struct GateProbe final : MeshLibrary::Listener {
        explicit GateProbe(MeshLibrary& library) : library(library) {}
        void layerChanged(int, int) override {
            std::thread check([this] {
                released = library.getLock().tryEnter();
                if (released) {
                    library.getLock().exit();
                }
            });
            check.join();
        }
        MeshLibrary& library;
        bool released {};
    } probe(fixture.library);
    const auto third = fixture.library.subscribe(probe);
    const auto dependencies = fixture.library.dependencyRebuildCount();
    const auto copies = MeshOperationDiagnostics::counts();
    REQUIRE_FALSE(fixture.library.setCurrentIndex(source, oldDestination, true));
    REQUIRE(order.empty());
    REQUIRE(selected.size() == 1);
    REQUIRE(fixture.library.getCurrentIndex(1) == 0);
    const auto destination = fixture.library.layerTarget(source, 1);
    REQUIRE(fixture.library.setCurrentIndex(source, destination, true));
    REQUIRE(probe.released);
    REQUIRE(selected.empty());
    REQUIRE(order == std::vector<std::string> { "legacy.layer", "typed.layer", "legacy.effective", "typed.effective" });
    REQUIRE(typed.causes == std::vector<Cause> { Cause::Selection, Cause::Selection });
    REQUIRE(fixture.library.getCurrentIndex(1) == 1);
    order.clear();
    REQUIRE_FALSE(fixture.library.setCurrentIndex(source, destination));
    REQUIRE(order.empty());
    const auto current = fixture.library.currentLayerTarget(1);
    typed.causes.clear();
    REQUIRE(fixture.library.setCurrentIndex(current, current));
    REQUIRE(order == std::vector<std::string> { "legacy.layer", "typed.layer" });
    REQUIRE(typed.causes == std::vector<Cause> { Cause::Selection });
    REQUIRE(fixture.library.currentLayerTarget(1).slot == current.slot);
    REQUIRE(fixture.library.getLoadGeneration() == current.generation);
    order.clear();
    fixture.library.setCurrentIndex(1, 1);
    REQUIRE(order.empty());
    REQUIRE(fixture.library.dependencyRebuildCount() == dependencies);
    requireNoCopies(copies);
    fixture.library.destroy();
    fixture.library.addGroup(MeshLibrary::TypeMesh);
    REQUIRE(fixture.library.addLayer(0));
    REQUIRE_FALSE(fixture.library.setCurrentIndex(current, current));
}
