#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <utility>

#include <App/AppConstants.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>

#include "../../Audio/Effects/WaveShaper.h"
#include "../../Util/CycleEnums.h"

namespace {
    struct EngineRepository {
        EngineRepository() {
            repo.addExternal(&constants);
            repo.addExternal(&watcher);
            constants.setConstant(Constants::MaxBufferSize, 8192);
            constants.setConstant(Constants::MaxCyclePeriod, 4096);
            constants.setConstant(Constants::WaveshaperPadding, 0.125);
        }

        void seed(MeshLibrary& library) {
            repo.addExternal(&library);
            for (int group = 0; group <= LayerGroups::GroupWaveshaper; ++group) {
                library.addGroup(MeshLibrary::TypeMesh);
            }
            library.addLayer(LayerGroups::GroupWaveshaper);
        }

        SingletonRepo repo;
        AppConstants constants { &repo };
        EditWatcher watcher { &repo };
    };

    struct ObservedChanges : MeshLibrary::Listener {
        void effectiveMeshChanged(int group, Mesh* mesh) override {
            if (group == LayerGroups::GroupWaveshaper) {
                ++notifications;
                effective = mesh;
            }
        }

        int notifications {};
        Mesh* effective {};
    };
}

TEST_CASE("Mesh subscriptions detach without replacing authoritative effective-mesh notifications",
          "[cycle][waveshaper-runtime][headless][lifetime][subscription]") {
    EngineRepository fixture;
    MeshLibrary library(&fixture.repo);
    fixture.seed(library);
    ObservedChanges observer;
    auto subscription = library.subscribe(observer);
    library.addLayer(LayerGroups::GroupWaveshaper);
    REQUIRE(observer.notifications == 1);
    REQUIRE(observer.effective == library.getMesh(LayerGroups::GroupWaveshaper, 0));
    auto movedSubscription = std::move(subscription);
    library.setCurrentIndex(LayerGroups::GroupWaveshaper, 1);
    REQUIRE(observer.notifications == 2);
    REQUIRE(observer.effective == library.getMesh(LayerGroups::GroupWaveshaper, 1));
    movedSubscription.reset();
    library.setCurrentIndex(LayerGroups::GroupWaveshaper, 0);
    library.beginPreviewMesh(LayerGroups::GroupWaveshaper,
                             library.getMesh(LayerGroups::GroupWaveshaper, 1));
    library.endPreviewMesh(LayerGroups::GroupWaveshaper);
    REQUIRE(observer.notifications == 2);
}

TEST_CASE("Destroying an initialized Waveshaper detaches before later library notifications",
          "[cycle][waveshaper-runtime][headless][lifetime][subscription]") {
    EngineRepository fixture;
    MeshLibrary library(&fixture.repo);
    fixture.seed(library);
    ObservedChanges observer;
    auto observation = library.subscribe(observer);
    auto effect = std::make_unique<Waveshaper>(&fixture.repo);
    effect->init();
    effect.reset();
    library.addLayer(LayerGroups::GroupWaveshaper);
    library.setCurrentIndex(LayerGroups::GroupWaveshaper, 1);
    library.beginPreviewMesh(LayerGroups::GroupWaveshaper,
                             library.getMesh(LayerGroups::GroupWaveshaper, 0));
    library.endPreviewMesh(LayerGroups::GroupWaveshaper);
    REQUIRE(observer.notifications == 4);
    REQUIRE(observer.effective == library.getCurrentMesh(LayerGroups::GroupWaveshaper));

}

TEST_CASE("A Waveshaper subscription may outlive its mesh library",
          "[cycle][waveshaper-runtime][headless][lifetime][subscription]") {
    EngineRepository fixture;
    auto library = std::make_unique<MeshLibrary>(&fixture.repo);
    fixture.seed(*library);
    ObservedChanges observer;
    auto observation = library->subscribe(observer);
    auto effect = std::make_unique<Waveshaper>(&fixture.repo);
    effect->init();
    library->addLayer(LayerGroups::GroupWaveshaper);
    const auto retained = effect->renderProduct();
    REQUIRE(observer.notifications == 1);
    library.reset();
    observation.reset();
    effect.reset();
    REQUIRE_FALSE(retained.isSampleable());
    REQUIRE(observer.notifications == 1);
}

TEST_CASE("Repository clearing supports both Waveshaper and library registration orders",
          "[cycle][waveshaper-runtime][headless][lifetime][subscription]") {
    bool libraryFirst = true;
    SECTION("Library registered first") {
    }
    SECTION("Waveshaper registered first") {
        libraryFirst = false;
    }
    EngineRepository fixture;
    auto* library = new MeshLibrary(&fixture.repo);
    auto* effect = new Waveshaper(&fixture.repo);
    if (libraryFirst) {
        fixture.repo.add(library);
        fixture.repo.add(effect);
    } else {
        fixture.repo.add(effect);
        fixture.repo.add(library);
    }
    fixture.seed(*library);
    ObservedChanges observer;
    auto observation = library->subscribe(observer);
    effect->init();
    library->addLayer(LayerGroups::GroupWaveshaper);
    REQUIRE(observer.notifications == 1);
    fixture.repo.clearSingletons();
    observation.reset();
    REQUIRE(observer.notifications == 1);
}
