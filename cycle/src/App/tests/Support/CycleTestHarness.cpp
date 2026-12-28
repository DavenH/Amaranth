#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include <Design/Updating/Updater.h>

#include "CycleTestHarness.h"
#include "../../Initializer.h"
#include "../../CycleLayoutDocument.h"
#include "../../CycleMeshDocument.h"
#include "../../CycleMorphDocument.h"
#include "../../CycleOscillatorDocument.h"
#include "../../../Audio/GuideCurveRuntime.h"
#include "../../../UI/Effects/IrModellerUI.h"
#include "../../../UI/Effects/WaveshaperUI.h"
#include "../../../Audio/ModulationService.h"

#include "../../../UI/Panels/Morphing/MorphPanel.h"
#include "../../../UI/VertexPanels/Envelope2D.h"
#include "../../../Util/CycleEnums.h"

namespace CycleTestSupport {

    int CycleTestHarness::juceInitRefCount = 0;
    std::unique_ptr<juce::ScopedJuceInitialiser_GUI> CycleTestHarness::juceInitialiser;

    void seedDefaultMeshLibrary(SingletonRepo& repo) {
        auto& meshLib = repo.get<MeshLibrary>("MeshLibrary");

        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeEnvelope);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);
        meshLib.addGroup(MeshLibrary::TypeMesh);

        meshLib.addLayer(LayerGroups::GroupVolume);
        meshLib.addLayer(LayerGroups::GroupPitch);
        meshLib.addLayer(LayerGroups::GroupScratch);
        meshLib.addLayer(LayerGroups::GroupGuideCurve);
        meshLib.addLayer(LayerGroups::GroupTime);
        meshLib.addLayer(LayerGroups::GroupSpect);
        meshLib.addLayer(LayerGroups::GroupPhase);
        meshLib.addLayer(LayerGroups::GroupWavePitch);
        meshLib.addLayer(LayerGroups::GroupWaveshaper);
        meshLib.addLayer(LayerGroups::GroupIrModeller);

        Mesh* waveshaperMesh = meshLib.getCurrentMesh(LayerGroups::GroupWaveshaper);
        Mesh* irModellerMesh = meshLib.getCurrentMesh(LayerGroups::GroupIrModeller);

        repo.get<WaveshaperUI>("WaveshaperUI").getEffectRasterizer()->setMesh(waveshaperMesh);
        repo.get<IrModellerUI>("IrModellerUI").getEffectRasterizer()->setMesh(irModellerMesh);
        repo.get<IrModeller>("IrModeller").setMesh(irModellerMesh);
    }

    ScopedPresetLoadSuppression::ScopedPresetLoadSuppression(SingletonRepo& repo) :
            updater                     (repo.get<Updater>("Updater"))
        ,   ignoringEditMessages        (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::IgnoringEditMessages), true)
        ,   ignoringMessages            (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::IgnoringMessages), true) {
        updater.clearPendingUpdates();
    }

    ScopedPresetLoadSuppression::~ScopedPresetLoadSuppression() {
        updater.clearPendingUpdates();
    }

    CycleTestHarness::CycleTestHarness() {
        if (juceInitRefCount++ == 0) {
            juceInitialiser = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
        }


        initializer = std::make_unique<Initializer>();
        repo = initializer->getSingletonRepo();

        repo->setSuppressAudioDeviceInit(true);
        repo->setSuppressSavableAutoRegistration(true);
        repo->setSuppressInitializerInit(true);
        repo->instantiate();
        initializer->setConstants();
        initializer->setDefaultSettings();
        initializer->instantiate();
        repo->setMorphPositioner(&repo->get<MorphPanel>("MorphPanel"));
        seedDefaultMeshLibrary(*repo);
        repo->init();
        initializer->doPostInitWiring();

        auto& document = repo->get<Document>("Document");
        document.registerSavable(&repo->get<MeshLibrary>("MeshLibrary"));
        document.registerSavable(&repo->get<CycleOscillatorDocument>("CycleOscillatorDocument"));
        document.registerSavable(&repo->get<Settings>("Settings"));
        document.registerSavable(&repo->get<CycleLayoutDocument>("CycleLayoutDocument"));
        document.registerSavable(&repo->get<ModulationService>("ModulationService"));
        document.registerSavable(&repo->get<GuideCurveRuntime>("GuideCurveRuntime"));
        document.registerSavable(&repo->get<CycleMorphDocument>("CycleMorphDocument"));
        document.registerSavable(&repo->get<CycleMeshDocument>("CycleMeshDocument"));
    }

    CycleTestHarness::~CycleTestHarness() {
        if (initializer != nullptr) {
            initializer->freeUIResources();
        }

        initializer = nullptr;


        if (--juceInitRefCount == 0) {
            juceInitialiser = nullptr;
        }
    }

    SingletonRepo& CycleTestHarness::getRepo() const {
        return *repo;
    }
}
