#include <App/EditWatcher.h>
#include <Audio/AudioHub.h>
#include <Audio/PluginProcessor.h>
#include <Curve/Mesh/PathRepo.h>
#include <Design/Updating/Updater.h>
#include <Inter/Interactor.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Panel3D.h>

#include "CycleTour.h"
#include "CycleAutomation.h"
#include "Dialogs.h"
#include "Directories.h"
#include "MeshDefaults.h"
#include "FileManager.h"
#include "Initializer.h"
#include "CycleEngineBootstrap.h"
#include "CycleMeshSeed.h"
#include "KeyboardInputHandler.h"
#include "WaveDragTarget.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Audio/SampleUtils.h"
#include "../Audio/SynthAudioSource.h"
#include "../Curve/Rasterization/Rasterizer/E3Rasterizer.h"
#include "../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../CycleDefs.h"
#include "../Inter/EnvelopeInter2D.h"
#include "../Inter/EnvelopeInter3D.h"
#include "../Inter/SpectrumInter2D.h"
#include "../Inter/SpectrumInter3D.h"
#include "../Inter/WaveformInter2D.h"
#include "../Inter/WaveformInter3D.h"
#include "../UI/CycleGraphicsUtils.h"
#include "../UI/Dialogs/PresetPage.h"
#include "../UI/Dialogs/QualityDialog.h"
#include "../UI/Effects/DelayUI.h"
#include "../UI/Effects/EqualizerUI.h"
#include "../UI/Effects/IrModellerUI.h"
#include "../UI/Effects/ReverbUI.h"
#include "../UI/Effects/UnisonUI.h"
#include "../UI/Effects/WaveshaperUI.h"
#include "../UI/Layout/ResizerPullout.h"
#include "../UI/Panels/Console.h"
#include "../UI/Panels/DerivativePanel.h"
#include "../UI/Panels/GeneralControls.h"
#include "../UI/Panels/MainPanel.h"
#include "../UI/Panels/ModMatrixPanel.h"
#include "../UI/Panels/Morphing/MorphPanel.h"
#include "../UI/Panels/OscControlPanel.h"
#include "../UI/Panels/PlaybackPanel.h"
#include "../UI/Panels/PlayerComponent.h"
#include "../UI/Panels/SynthMenuBarModel.h"
#include "../UI/Panels/VertexPropertiesPanel.h"
#include "../UI/SynthLookAndFeel.h"
#include "../UI/VertexPanels/GuideCurvePanel.h"
#include "../UI/VertexPanels/Envelope2D.h"
#include "../UI/VertexPanels/Envelope3D.h"
#include "../UI/VertexPanels/Spectrum2D.h"
#include "../UI/VertexPanels/Spectrum3D.h"
#include "../UI/VertexPanels/Waveform2D.h"
#include "../UI/VertexPanels/Waveform3D.h"
#include "../UI/VisualDsp.h"
#include "../UI/Widgets/MidiKeyboard.h"
#include "../Updating/CycleUpdater.h"
#include "../Updating/VisualDspUpdater.h"
#include "../Util/CycleEnums.h"

Atomic<int> Initializer::numInstances = Atomic<int>(int(0));


Initializer::Initializer() :
        SingletonAccessor(nullptr, "Initializer")
    ,   haveInitDsp         (false)
    ,   haveInitGfx         (false)
    ,   haveFreedResources  (false)
    ,   instanceId          (0) {
    engine = std::make_unique<CycleEngineBootstrap>();
    repo = &engine->repository();
}

void Initializer::init() {
    if (haveInitDsp) {
        return;
    }

    haveInitDsp = true;

    ++numInstances;
    instanceId = numInstances.get();
    engine->prepareEnvironment();

    repo->instantiate();
    setConstants();
    setDefaultSettings();
    instantiate();
    seedMeshLibrary();

    repo->setMorphPositioner(&getObj(MorphPanel));
    repo->init();
    auto& meshLibrary = getObj(MeshLibrary);
    for (const auto& envelope : CycleMeshSeed::initialEnvelopes()) {
        MeshDefaults::initialiseIfNeeded(repo, envelope.group, meshLibrary.getCurrentMesh(envelope.group));
    }
    doPostInitWiring();

  #if ! PLUGIN_MODE
    if (instanceId == 1) {
        getObj(PresetPage).downloadCommunityDocumentDetails();
    }

    getObj(Dialogs).showDeviceErrorApplicably();
  #endif
}

void Initializer::seedMeshLibrary() {
    engine->seedInitialMeshes();
}

void Initializer::doPostInitWiring() {
    engine->attachMeshDocument();
    KeyboardInputHandler* handler = &getObj(KeyboardInputHandler);
    MainPanel* main               = &getObj(MainPanel);
    MorphPanel* morph             = &getObj(MorphPanel);
    MeshLibrary* meshLib          = &getObj(MeshLibrary);

    main->addKeyListener(handler);
    morph->addKeyListener(handler);

    engine->bindIrAudioSettings();

    getObj(PresetPage).addKeyListener(handler);
    getObj(GeneralControls).addKeyListener(handler);
    getObj(VertexPropertiesPanel).addKeyListener(handler);

    repo->setConsole(&getObj(Console));
    engine->bindGraphicGuides();

    int width;
    int height;

    Dialogs::getSizeFromSetting(getSetting(WindowSize), width, height);

    meshLib->addListener(&getObj(CycleUpdater));
    engine->bindLayerNotifications();
    meshLib->addListener(&getObj(Spectrum3D));
    meshLib->addListener(&getObj(Waveform3D));

    getObj(CycleUpdater).finishInitialization();

    morph->updateCube();
    main->switchedRenderingMode(false);
    main->setSize(width, height);
}

void Initializer::initSingletons() {
}

void Initializer::setConstants() {
    engine->setConstants();
}

void Initializer::setDefaultSettings() {
    engine->setDefaultSettings();
}

void Initializer::instantiate() {
    GuideCurvePanel* guideCurvePanel;
    engine->prepareEnvironment();

    // APP
    repo->add(new Directories(repo), -50);
    engine->installPresetFileCommands();
    repo->add(new FileManager(repo));
    repo->add(new KeyboardInputHandler(repo));

    engine->installAudioPlayback();
    engine->constructGuides();
    repo->add(new SampleUtils(repo));
    engine->constructSampleSource();
    repo->add(new MidiKeyboard(repo, getObj(AudioHub).getKeyboardState(), MidiKeyboardComponent::horizontalKeyboard));
    engine->constructSynthBackend(instanceId);

    // UI
    repo->add(new SynthLookAndFeel  (repo), -500);
    repo->add(new Dialogs			(repo));
    repo->add(new CycleTour			(repo));
    repo->add(new CycleAutomation	(repo));
    repo->add(new WaveDragTarget	(repo));
    auto* waveform2D = new Waveform2D(repo);
    auto* spectrum2D = new Spectrum2D(repo);
    repo->add(waveform2D);
    repo->add(spectrum2D);
    repo->add(new DerivativePanel	(repo));
    repo->add(new VertexPropertiesPanel(repo));
    repo->add(new GeneralControls	(repo));
    repo->add(new ResizerPullout	(repo));
    repo->add(new PlayerComponent	(repo));
    engine->installOscillatorDocument();
    repo->add(new OscControlPanel	(repo));
    repo->add(new SynthMenuBarModel	(repo));
    repo->add(new Console			(repo));
    repo->add(new PresetPage		(repo));
    repo->add(new QualityDialog		(repo));
    engine->installEffectsDocument();
    repo->add(new CycleGraphicsUtils(repo));
    auto* waveform3D = new Waveform3D(repo);
    auto* spectrum3D = new Spectrum3D(repo);
    repo->add(waveform3D, 10);
    repo->add(spectrum3D, 10);
    engine->installLayoutDocument();
    repo->add(new MainPanel			(repo), 100);
    engine->installMorphDocument();
    repo->add(new MorphPanel		(repo));
    repo->add(new PlaybackPanel		(repo));
    repo->add(new ModMatrixPanel	(repo));

    auto* delay = &engine->audioSource().getDelay();
    auto* unison = &engine->audioSource().getUnison();
    auto* reverb = &engine->audioSource().getReverb();
    auto* equalizer = &engine->audioSource().getEqualizer();

    auto* delayUI 		= new DelayUI(repo, delay);
    auto* unisonUI 		= new UnisonUI(repo, unison);
    auto* reverbUI 		= new ReverbUI(repo, reverb);
    auto* equalizerUI	= new EqualizerUI(repo, equalizer);
    auto* modellerUI	= new IrModellerUI(repo);
    auto* wshpUI		= new WaveshaperUI(repo);


    repo->add(delayUI);
    repo->add(reverbUI);
    repo->add(unisonUI);
    repo->add(equalizerUI);
    repo->add(modellerUI);
    repo->add(wshpUI);

    // GRAPHIC DSP
    engine->constructVisualDsp(&getObj(PathRepo), Panel::linestripRes);
    repo->add(new VisualDspUpdater(repo));
    repo->add(new E3Rasterizer(repo));

    // WORKFLOW
    repo->add(new EnvelopeInter3D(repo));
    repo->add(new WaveformInter3D(repo));
    repo->add(new SpectrumInter3D(repo));

    repo->add(new EnvelopeInter2D(repo));
    repo->add(new CycleUpdater(repo));
    repo->add(new WaveformInter2D(repo));
    repo->add(new SpectrumInter2D(repo));
    engine->constructGuideGraphicSource();
    repo->add(guideCurvePanel 	 = new GuideCurvePanel(repo));

    engine->installMeshDocument();

    auto* envelope2D = new Envelope2D(repo);
    auto* envelope3D = new Envelope3D(repo);
    repo->add(envelope2D);
    repo->add(envelope3D);

    lockingPanels.add(waveform2D);
    lockingPanels.add(spectrum2D);
    lockingPanels.add(waveform3D);
    lockingPanels.add(spectrum3D);
    lockingPanels.add(guideCurvePanel);
    lockingPanels.add(envelope2D);
    lockingPanels.add(envelope3D);

    engine->constructGraphicRasterizers();

    engine->constructEnvelopeRasterizers();

    repo->addExternal(this);
}

Initializer::~Initializer() {
    progressMark

    if(juce::Component* c = getObj(PresetPage).getParentComponent()) {
        c->exitModalState(1);
    }

  #if PLUGIN_MODE
    if (!haveFreedResources) {
        freeUIResources();
    }
  #else
    getObj(GuideCurvePanel).retirePreview();
    getObj(WaveshaperUI).retirePreview();
    getObj(IrModellerUI).retirePreview();
  #endif
    engine->quiesce();
    if (haveInitDsp) {
        --numInstances;
    }
    engine.reset();
    repo = nullptr;

  #if PLUGIN_MODE
    #ifdef JUCE_WINDOWS
    if(numInstances.get() == 0)
    {
        if(HMODULE module = GetModuleHandleA(dllName.toUTF8()))
            FreeLibrary(module);
    }
    #endif
  #endif
}

void Initializer::resetAll(bool performUpdate) {
    progressMark

    repo->resetSingletons();

    if (performUpdate) {
        doUpdate(SourceAll);
    }
}

void Initializer::takeLocks() {
    for (int i = 0; i < lockingPanels.size(); ++i) {
        lockingPanels.getUnchecked(i)->getRenderLock().enter();
    }
}

void Initializer::releaseLocks() {
    for (int i = lockingPanels.size() - 1; i >= 0; --i) {
        lockingPanels.getUnchecked(i)->getRenderLock().exit();
    }
}

void Initializer::freeUIResources() {
    info("freeing UI resources\n");

    getObj(GuideCurvePanel).retirePreview();
    getObj(WaveshaperUI).retirePreview();
    getObj(IrModellerUI).retirePreview();
    getObj(Waveform3D).deactivateContext();
    getObj(Waveform2D).deactivateContext();
    getObj(Spectrum3D).deactivateContext();
    getObj(Spectrum2D).deactivateContext();
    getObj(Envelope2D).deactivateContext();
    getObj(Envelope3D).deactivateContext();
    getObj(WaveshaperUI).deactivateContext();
    getObj(IrModellerUI).deactivateContext();
    getObj(GuideCurvePanel).deactivateContext();
    getObj(VisualDsp).reset();
    getObj(Waveform3D).freeResources();
    getObj(Spectrum3D).freeResources();
    getObj(Envelope3D).freeResources();

    haveFreedResources = true;
}
