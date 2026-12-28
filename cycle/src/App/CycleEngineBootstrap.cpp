#include <App/AppConstants.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/Multisample.h>
#include <Curve/CurveTableLease.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Inter/MorphPositioner.h>

#include "CycleEngineBootstrap.h"
#include "CycleAudioPlayback.h"
#include "CycleEngineConfiguration.h"
#include "CycleEnvelopeDefaults.h"
#include "CycleEffectsDocument.h"
#include "CycleGraphicPositioner.h"
#include "CycleLayerGroups.h"
#include "CycleMeshDocument.h"
#include "CycleMeshSeed.h"
#include "CycleMorphDocument.h"
#include "CycleLayoutDocument.h"
#include "CyclePresetFileCommands.h"
#include "CycleOscillatorDocument.h"
#include "Directories.h"
#include "EnvRasterizerServices.h"
#include "GuideCurveGraphicSource.h"
#include "../Audio/AudioSourceRepo.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Audio/GuideCurveLevelState.h"
#include "../Audio/ModulationService.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../UI/VisualDsp.h"
#include "../Util/CycleEnums.h"

CycleEngineBootstrap::CycleEngineBootstrap() :
        retirementGate (std::make_unique<juce::CriticalSection>())
    ,   singletonRepo  (std::make_unique<SingletonRepo>()) {
}

CycleEngineBootstrap::~CycleEngineBootstrap() {
    quiesce();
    playback.reset();
    if (guides != nullptr) {
        guides->detach();
    }
    if (effectsDocument != nullptr) {
        effectsDocument->detach();
    }
    if (oscillatorDocument != nullptr) {
        oscillatorDocument->detach();
    }
    if (meshDocument != nullptr) {
        meshDocument->detach();
    }
    if (morph != nullptr) {
        morph->detach();
    }
    if (layout != nullptr) {
        layout->detach();
    }
    singletonRepo.reset();
    source = nullptr;
}

SingletonRepo& CycleEngineBootstrap::repository() { return *singletonRepo; }
GuideCurveRuntime& CycleEngineBootstrap::guideRuntime() { return *guides; }
SynthAudioSource& CycleEngineBootstrap::audioSource() { return *source; }
CycleAudioPlayback& CycleEngineBootstrap::audioPlayback() { return *playback; }
CycleMorphDocument& CycleEngineBootstrap::morphDocument() { return *morph; }
CycleLayoutDocument& CycleEngineBootstrap::layoutDocument() { return *layout; }

Directories& CycleEngineBootstrap::constructDirectories() {
    if (directories == nullptr) {
        directories = new Directories(singletonRepo.get());
        singletonRepo->add(directories, -50);
        directories->init();
    }
    return *directories;
}

void CycleEngineBootstrap::prepareEnvironment() {
    if (tables == nullptr) {
        CycleEngineConfiguration::prepareDspEnvironment(singletonRepo.get());
        tables = std::make_unique<CurveTableLease>();
    }
}

void CycleEngineBootstrap::setConstants() {
    CycleEngineConfiguration::setConstants(singletonRepo->get<AppConstants>("AppConstants"));
}

void CycleEngineBootstrap::setDefaultSettings() {
    CycleEngineConfiguration::setDefaultSettings(singletonRepo->get<Settings>("Settings"));
}

void CycleEngineBootstrap::installAudioPlayback() {
    if (playback == nullptr) {
        playback = std::make_unique<CycleAudioPlayback>(*singletonRepo);
        singletonRepo->addExternal(playback.get());
    }
}

void CycleEngineBootstrap::constructGuides() {
    installAudioPlayback();
    guides = std::make_unique<GuideCurveRuntime>(singletonRepo.get());
    singletonRepo->addExternal(guides.get());
    singletonRepo->setGuideCurveProvider(guides.get());
}

void CycleEngineBootstrap::constructSampleSource() {
    singletonRepo->add(new AudioSourceRepo(singletonRepo.get()));
}

void CycleEngineBootstrap::constructSynthBackend(int voiceSeedSalt) {
    installAudioPlayback();
    auto* repo = singletonRepo.get();
    auto* pitchRasterizer = new FXRasterizer(repo, "EnvWavePitchRast");
    repo->add(pitchRasterizer);
    repo->add(new ModulationService(repo));
    repo->add(source = new SynthAudioSource(repo, voiceSeedSalt));
    repo->add(new GuideCurveLevelState(repo, source->getLock()));
    oscillatorLayers = std::make_unique<OscillatorLayerState>(repo, source->getLock());
    repo->addExternal(oscillatorLayers.get());
    repo->add(new Multisample(repo, pitchRasterizer));

    auto* delay = new CycDelay(repo);
    auto* unison = new Unison(repo);
    auto* reverb = new ReverbEffect(repo);
    auto* equalizer = new Equalizer(repo);
    auto* modeller = new IrModeller(repo);
    auto* waveshaper = new Waveshaper(repo);
    repo->add(delay);
    repo->add(unison);
    repo->add(reverb);
    repo->add(equalizer);
    repo->add(modeller);
    repo->add(waveshaper);

    source->setUnison(unison);
    auto* audioSource = source;
    unison->bindOrderChanged([audioSource] { audioSource->unisonOrderChanged(); }, source->getLock());
    source->setReverb(reverb);
    source->setEqualizer(equalizer);
    source->setWaveshaper(waveshaper);
    waveshaper->bindAudioLock(source->getLock());
    source->setIrModeller(modeller);
    modeller->bindAudioLock(source->getLock());
    source->setDelay(delay);
    effectsBound = true;
}

void CycleEngineBootstrap::installOscillatorDocument() {
    auto* repo = singletonRepo.get();
    oscillatorDocument = new CycleOscillatorDocument(repo, repo->get<Document>("Document"), *source);
    repo->add(oscillatorDocument, 1);
}

void CycleEngineBootstrap::installEffectsDocument() {
    auto* repo = singletonRepo.get();
    effectsDocument = new CycleEffectsDocument(repo, repo->get<Document>("Document"), source->getLock(),
            source->getIrModeller(), source->getUnison(), source->getWaveshaper(),
            source->getDelay(), source->getReverb(), source->getEqualizer());
    repo->add(effectsDocument);
}

void CycleEngineBootstrap::installMorphDocument() {
    auto* repo = singletonRepo.get();
    morph = new CycleMorphDocument(repo, repo->get<Document>("Document"),
            repo->get<Settings>("Settings"), repo->get<ModulationService>("ModulationService"));
    repo->add(morph);
}

void CycleEngineBootstrap::installLayoutDocument() {
    auto* repo = singletonRepo.get();
    layout = new CycleLayoutDocument(repo, repo->get<Document>("Document"));
    repo->add(layout);
}

void CycleEngineBootstrap::installPresetFileCommands() {
    auto& repo = *singletonRepo;
    repo.add(new CyclePresetFileCommands(repo, repo.get<Document>("Document")));
}

void CycleEngineBootstrap::installMeshDocument() {
    auto* repo = singletonRepo.get();
    meshDocument = std::make_unique<CycleMeshDocument>(repo, repo->get<MeshLibrary>("MeshLibrary"),
            repo->get<Document>("Document"), repo->get<Settings>("Settings")
                    .getGlobalSetting(AppSettings::CurrentEnvGroup));
    repo->addExternal(meshDocument.get());
}

void CycleEngineBootstrap::constructEnvelopeRasterizers() {
    auto* repo = singletonRepo.get();
    repo->add(new EnvVolumeRast(repo, guides.get(), "EnvVolumeRast"));
    repo->add(new EnvPitchRast(repo, guides.get(), "EnvPitchRast"));
    repo->add(new EnvScratchRast(repo, guides.get(), "EnvScratchRast"));
}

void CycleEngineBootstrap::constructVisualDsp() {
    constructVisualDsp(nullptr, VisualDsp::defaultScratchPanelResolution);
}

void CycleEngineBootstrap::constructVisualDsp(PathRepo* paths, int scratchPanelResolution) {
    singletonRepo->add(new VisualDsp(singletonRepo.get(), paths, scratchPanelResolution));
}

void CycleEngineBootstrap::constructGraphicRasterizers() {
    auto* repo = singletonRepo.get();
    constructGuideGraphicSource();
    repo->add(new TimeRasterizer(repo, "TimeRasterizer", LayerGroups::GroupTime, true, 0));
    repo->add(new SpectRasterizer(repo, "SpectRasterizer", LayerGroups::GroupSpect, false, 0));
    repo->add(new PhaseRasterizer(repo, "PhaseRasterizer", LayerGroups::GroupPhase, false, 0));
    graphicRasterizersConstructed = true;
}

GuideCurveGraphicSource& CycleEngineBootstrap::constructGuideGraphicSource() {
    if (guideGraphic == nullptr) {
        guideGraphic = new GuideCurveGraphicSource(singletonRepo.get(), source->getLock());
        singletonRepo->add(guideGraphic);
    }
    return *guideGraphic;
}

void CycleEngineBootstrap::bindGraphicGuides() {
    for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
        singletonRepo->get<GraphicRasterizer>(name).setGuideCurveProvider(guides.get());
    }
}

void CycleEngineBootstrap::initialiseGraphicServices() {
    bindGraphicGuides();
    for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
        auto& rasterizer = singletonRepo->get<GraphicRasterizer>(name);
        rasterizer.init();
        rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
    }
    auto& visual = singletonRepo->get<VisualDsp>("VisualDsp");
    visual.init();
    if (graphicPositioner == nullptr) {
        graphicPositioner = std::make_unique<CycleGraphicPositioner>(*morph, visual);
        singletonRepo->setMorphPositioner(graphicPositioner.get());
    }
}

void CycleEngineBootstrap::seedInitialMeshes() {
    CycleMeshSeed::seedIfEmpty(singletonRepo->get<MeshLibrary>("MeshLibrary"));
}

void CycleEngineBootstrap::attachMeshDocument() {
    meshDocument->attach();
}

void CycleEngineBootstrap::bindIrAudioSettings() {
    auto& hub = singletonRepo->get<AudioHub>("AudioHub");
    auto& modeller = source->getIrModeller();
    hub.addListener(&modeller);
    modeller.samplerateChanged(hub.getSampleRate());
    modeller.bufferSizeChanged(hub.getBufferSize());
}

void CycleEngineBootstrap::bindLayerNotifications() {
    singletonRepo->get<MeshLibrary>("MeshLibrary")
            .addListener(&singletonRepo->get<ModulationService>("ModulationService"));
}

void CycleEngineBootstrap::quiesce() {
    if (quiescent || source == nullptr) {
        return;
    }
    quiescent = true;
  #if !PLUGIN_MODE
    playback->shutdown();
  #endif
    const juce::ScopedLock lock(source->getLock());
    singletonRepo->get<ModulationService>("ModulationService").unbindSink();
    if (effectsBound) {
        // Repository deletion order must not govern the lifetime of borrowed
        // source locks or a callback that captures the source being destroyed.
        source->getUnison().bindOrderChanged({}, *retirementGate);
        source->getIrModeller().bindAudioLock(*retirementGate);
        source->getWaveshaper().bindAudioLock(*retirementGate);
    }
}

void CycleEngineBootstrap::initialiseCold(int voiceSeedSalt) {
    prepareEnvironment();
    singletonRepo->instantiateRuntimeServices();
    singletonRepo->setSuppressAudioDeviceInit(true);
    setConstants();
    setDefaultSettings();
    installAudioPlayback();
    constructGuides();
    constructSampleSource();
    constructSynthBackend(voiceSeedSalt);
    installOscillatorDocument();
    installEffectsDocument();
    installMorphDocument();
    installLayoutDocument();
    installPresetFileCommands();
    installMeshDocument();
    constructEnvelopeRasterizers();
    seedInitialMeshes();
    singletonRepo->setMorphPositioner(morph);
    singletonRepo->init();

    auto& library = singletonRepo->get<MeshLibrary>("MeshLibrary");
    const auto minimumLength = static_cast<float>(singletonRepo->get<AppConstants>("AppConstants")
            .getRealAppConstant(Constants::MinLineLength));
    for (const auto& envelope : CycleMeshSeed::initialEnvelopes()) {
        CycleEnvelopeDefaults::initialiseIfNeeded(library.getCurrentEnvMesh(envelope.group),
                envelope.kind, singletonRepo->getMorphPosition(), minimumLength);
    }
    attachMeshDocument();
    bindIrAudioSettings();
    bindLayerNotifications();
}
