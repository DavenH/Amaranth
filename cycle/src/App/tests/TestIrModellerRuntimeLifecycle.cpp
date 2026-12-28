#include <catch2/catch_test_macros.hpp>

#include <memory>

#include <App/Doc/Document.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/Vertex.h>

#include "Support/IrModellerTestSupport.h"
#include "../../Audio/GuideCurveRuntime.h"

namespace {
    struct EngineRepository {
        EngineRepository() {
            repo.addExternal(&constants);
            repo.addExternal(&watcher);
            constants.setConstant(Constants::IrModellerPadding, CycleDsp::irDomainPadding);
        }

        void seed(MeshLibrary& library) {
            repo.addExternal(&library);
            for (int group = 0; group <= LayerGroups::GroupIrModeller; ++group) {
                library.addGroup(MeshLibrary::TypeMesh);
            }
            library.addLayer(LayerGroups::GroupIrModeller);
            MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupIrModeller,
                                             library.getCurrentMesh(LayerGroups::GroupIrModeller));
        }

        IrModellerTestSupport::CurveScope curves;
        SingletonRepo repo;
        AppConstants constants { &repo };
        EditWatcher watcher { &repo };
    };

    void prepare(IrModeller& effect) {
        effect.init();
        effect.bufferSizeChanged(128);
        REQUIRE(effect.parameters().readJSON(effect.parameters().writeJSON()));
        effect.setEnabled(true);
        effect.updateParametersToTarget();
        juce::AudioSampleBuffer audio(2, 128);
        audio.clear();
        audio.setSample(0, 0, 1.f);
        effect.process(audio);
        REQUIRE(effect.isEnabled());
        REQUIRE(Buffer<float>(audio, 0).normL2() > 0.f);
    }

    struct ObservedChanges : MeshLibrary::Listener {
        void effectiveMeshChanged(int group, Mesh* mesh) override {
            if (group == LayerGroups::GroupIrModeller) {
                ++notifications;
                effective = mesh;
            }
        }

        int notifications {};
        Mesh* effective {};
    };
}

TEST_CASE("IR resources coexist with the real stable guide provider without constructing presentation",
          "[cycle][ir-modeller-runtime][headless][resources][guides][lifetime]") {
    auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();
    EngineRepository fixture;
    MeshLibrary library(&fixture.repo);
    fixture.seed(library);
    Document document(&fixture.repo);
    fixture.repo.addExternal(&document);
    library.addLayer(LayerGroups::GroupGuideCurve);
    GuideCurveMesh::initialiseIfNeeded(library.getCurrentMesh(LayerGroups::GroupGuideCurve));
    GuideCurveRuntime guides(&fixture.repo);
    fixture.repo.setGuideCurveProvider(&guides);
    guides.prepareAllTables();
    const auto preparations = guides.preparationCount();
    const auto* table = guides.getTable(0).get();
    const auto decodes = Mesh::getJsonReadCount();
    Rasterization::SnapshotView retained;
    std::shared_ptr<const IrModellerGraphicProduct> graphic;
    std::shared_ptr<const IrModellerWaveProduct> wave;
    {
        IrModeller effect(&fixture.repo);
        prepare(effect);
        REQUIRE(effect.renderProduct().isSampleable());
        const auto before = effect.graphicProduct();
        REQUIRE(before != nullptr);
        library.addLayer(LayerGroups::GroupIrModeller);
        auto* selected = library.getMesh(LayerGroups::GroupIrModeller, 1);
        selected->deepCopy(library.getMesh(LayerGroups::GroupIrModeller, 0));
        selected->getVerts()[4]->values[Vertex::Amp] = 0.7f;
        library.setCurrentIndex(LayerGroups::GroupIrModeller, 1);
        graphic = effect.graphicProduct();
        REQUIRE(graphic != nullptr);
        ScopedAlloc<float> difference(graphic->impulse().size());
        graphic->impulse().copyTo(difference);
        difference.sub(before->impulse());
        REQUIRE(difference.normL2() > 0.f);
        IrModellerTestSupport::KnownWaves files;
        REQUIRE(effect.loadWaveFile(files.mono.getFullPathName()) == 0);
        wave = effect.waveProduct();
        REQUIRE(wave != nullptr);
        retained = effect.renderProduct();
    }
    REQUIRE(retained.isSampleable());
    REQUIRE(graphic->impulse().normL2() > 0.f);
    REQUIRE(wave->samples().normL2() > 0.f);
    library.setCurrentIndex(LayerGroups::GroupIrModeller, 0);
    REQUIRE(fixture.repo.getGuideCurveProviderPtr() == &guides);
    REQUIRE(guides.preparationCount() == preparations);
    REQUIRE(guides.getTable(0).get() == table);
    REQUIRE(Mesh::getJsonReadCount() == decodes);
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messageManager);
    fixture.repo.setGuideCurveProvider(nullptr);
}

TEST_CASE("IR engine destruction detaches before subsequent original library notifications",
          "[cycle][ir-modeller-runtime][headless][lifetime][subscription]") {
    EngineRepository fixture;
    MeshLibrary library(&fixture.repo);
    fixture.seed(library);
    ObservedChanges observer;
    auto observation = library.subscribe(observer);
    auto effect = std::make_unique<IrModeller>(&fixture.repo);
    prepare(*effect);
    effect.reset();
    library.addLayer(LayerGroups::GroupIrModeller);
    library.setCurrentIndex(LayerGroups::GroupIrModeller, 1);
    library.beginPreviewMesh(LayerGroups::GroupIrModeller,
                             library.getMesh(LayerGroups::GroupIrModeller, 0));
    library.endPreviewMesh(LayerGroups::GroupIrModeller);
    REQUIRE(observer.notifications == 4);
    REQUIRE(observer.effective == library.getCurrentMesh(LayerGroups::GroupIrModeller));
}

TEST_CASE("IR pending preparation tolerates library-first destruction and explicit resource rebind",
          "[cycle][ir-modeller-runtime][headless][lifetime][subscription][resources]") {
    EngineRepository fixture;
    auto library = std::make_unique<MeshLibrary>(&fixture.repo);
    fixture.seed(*library);
    auto effect = std::make_unique<IrModeller>(&fixture.repo);
    prepare(*effect);
    const auto render = effect->renderProduct();
    const auto graphic = effect->graphicProduct();
    effect->setParameter(IrModeller::Length, IrModeller::calcKnobValue(1024));
    const auto revision = effect->parameters().snapshot().revision;
    library.reset();
    juce::AudioSampleBuffer audio(2, 128);
    audio.clear();
    effect->process(audio);
    effect->rasterizerUpdates().performUpdate(Update);
    effect->updateDspSync();
    REQUIRE(effect->getImpulseLength() == 1024);
    REQUIRE_FALSE(effect->renderProduct().isSampleable());
    REQUIRE(render.isSampleable());
    REQUIRE(graphic->impulse().normL2() > 0.f);
    MeshLibrary replacement(&fixture.repo);
    fixture.seed(replacement);
    effect->bindMeshLibrary(replacement);
    REQUIRE(effect->renderProduct().isSampleable());
    REQUIRE(effect->parameters().snapshot().revision == revision);
    effect->process(audio);
    REQUIRE(effect->isEnabled());
    effect.reset();
    replacement.addLayer(LayerGroups::GroupIrModeller);
    replacement.setCurrentIndex(LayerGroups::GroupIrModeller, 1);
}

TEST_CASE("IR repository clearing supports both owner and library registration orders",
          "[cycle][ir-modeller-runtime][headless][lifetime][subscription]") {
    bool libraryFirst = true;
    SECTION("Library registered first") {
    }
    SECTION("IR owner registered first") {
        libraryFirst = false;
    }
    EngineRepository fixture;
    auto* library = new MeshLibrary(&fixture.repo);
    auto* effect = new IrModeller(&fixture.repo);
    if (libraryFirst) {
        fixture.repo.add(library);
        fixture.repo.add(effect);
    } else {
        fixture.repo.add(effect);
        fixture.repo.add(library);
    }
    fixture.seed(*library);
    prepare(*effect);
    const auto retained = effect->graphicProduct();
    fixture.repo.clearSingletons();
    REQUIRE(retained != nullptr);
    REQUIRE(retained->impulse().normL2() > 0.f);
}
