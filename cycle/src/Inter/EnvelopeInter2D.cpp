#include <Algo/AutoModeller.h>
#include <Algo/Pitch/PitchTracker.h>
#include <App/EditWatcher.h>
#include <App/EnvelopeMeshCommands.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/AudioSourceProcessor.h>
#include <Audio/Multisample.h>
#include <Audio/PluginProcessor.h>
#include <Audio/PitchedSample.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/VertexValueBatch.h>
#include <Inter/EnvelopeMarkerEditing.h>
#include <Inter/EnvelopePointConstraints.h>
#include <Inter/UndoableMeshProcess.h>
#include <UI/Panels/ZoomPanel.h>
#include <UI/Presentation/UndoHistoryPresentation.h>
#include <UI/Widgets/IconButton.h>
#include <Util/ScopedBooleanSwitcher.h>

#include "EnvelopeInter2D.h"
#include "EnvelopePointerInteraction.h"
#include "../App/CycleTour.h"
#include "../App/FileManager.h"
#include "../App/Initializer.h"

#include "../Audio/SynthAudioSource.h"
#include "../Inter/WaveformInter3D.h"
#include "../CycleDefs.h"
#include "../UI/Panels/MainPanel.h"
#include "../UI/Panels/Morphing/MorphPanel.h"
#include "../UI/Panels/OscControlPanel.h"
#include "../UI/Panels/VertexPropertiesPanel.h"
#include "../UI/VertexPanels/Envelope2D.h"
#include "../UI/VertexPanels/Spectrum3D.h"
#include "../UI/VertexPanels/Waveform2D.h"
#include "../UI/VertexPanels/Waveform3D.h"
#include "../UI/Presentation/EnvelopeControlsPresentation.h"

namespace {
MeshLibrary::EnvProps* getRequiredEnvProps(SingletonRepo* repo, int envEnum, const char* context) {
    auto* props = repo->get<MeshLibrary>("MeshLibrary").getCurrentEnvProps(envEnum);

    if (props == nullptr) {
        DBG(String::formatted("EnvelopeInter2D::%s missing env props for group=%d", context, envEnum));
        jassertfalse;
    }

    return props;
}
}

EnvelopeInter2D::EnvelopeInter2D(SingletonRepo* repo) :
		Interactor2D		(repo, "EnvelopeInter2D", Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue))
	,	SingletonAccessor	(repo, "EnvelopeInter2D")
	,	LayerSelectionClient(repo)
    ,   graphicSource(*repo)
    ,   envelopeEditor(*repo)

	,	layerSelector(repo, this)
	,	addRemover(			  this, repo, "Scratch Channel")
    ,   loopIcon            (EnvelopeControlsPresentation::action(EnvelopeControlsPresentation::Action::Loop).iconCell.x,
                             EnvelopeControlsPresentation::action(EnvelopeControlsPresentation::Action::Loop).iconCell.y,
                             this, repo, "Toggle selected vertex as loop start", String(),
                             EnvelopeControlsPresentation::action(EnvelopeControlsPresentation::Action::Loop).hint)
    ,   sustainIcon         (EnvelopeControlsPresentation::action(EnvelopeControlsPresentation::Action::Sustain).iconCell.x,
                             EnvelopeControlsPresentation::action(EnvelopeControlsPresentation::Action::Sustain).iconCell.y,
                             this, repo, "Toggle selected vertex as sustain", String(),
                             EnvelopeControlsPresentation::action(EnvelopeControlsPresentation::Action::Sustain).hint)
	,	enableButton(	5, 5, this, repo, "Enable envelope")

	,	contractIcon(   6, 0, this, repo, "Contract to range")
	,	expandIcon(   	6, 1, this, repo, "Expand to full")

	,	configIcon( 	9, 1, this, repo, "Envelope Options")
	,	volumeIcon( 	7, 0, this, repo, "Volume Envelope")
	,	pitchIcon(		7, 1, this, repo, "Pitch Envelope")
	,	scratchIcon(	7, 2, this, repo, "Scratch Envelopes")
	,	wavePitchIcon(  7, 3, this, repo, "Wave Pitch Envelope", String(), "Wave pitch envelope - applicable when sample is loaded")
{
	updateSource 	= UpdateSources::SourceEnvelope2D;
	layerType 		= LayerGroups::GroupVolume;
	ignoresTime 	= true;
	scratchesTime 	= false;

	wavePitchIcon.setApplicable(false);
	collisionDetector.setNonintersectingDimension(CollisionDetector::Key);

	configIcon	 .setMouseScrollApplicable(false);
	volumeIcon	 .setMouseScrollApplicable(true);
	pitchIcon	 .setMouseScrollApplicable(true);
	scratchIcon	 .setMouseScrollApplicable(true);
	wavePitchIcon.setMouseScrollApplicable(true);

    vertexProps = VertexPropertySpec::envelope();
    enableButton.setHighlit(false);
}

EnvelopeInter2D::~EnvelopeInter2D() {
    masterReference.clear();
}

void EnvelopeInter2D::init() {
    Interactor::init();
    envPanel = &getObj(Envelope2D);

    meshToSlider[LayerGroups::GroupVolume] = OscControlPanel::Volume;
    meshToSlider[LayerGroups::GroupPitch] = OscControlPanel::Octave;
    meshToSlider[LayerGroups::GroupScratch] = OscControlPanel::Speed;
    meshToSlider[LayerGroups::GroupWavePitch] = OscControlPanel::Octave;

    volumeIcon.setHighlit(true);
    loopIcon.setApplicable(false);

    vertexLimits[Vertex::Phase].setEnd(MathConstants<float>::sqrt2); //envPanel->zoom.wLimit;

    // Startup precedes panel wiring. Configure only; mesh binding and the
    // switchedEnvelope UI work remain at their existing lifecycle boundaries.
    layerType = graphicSource.currentGroup();
    setRasterizer(graphicSource.configureCurrent());
}

void EnvelopeInter2D::doExtraMouseUp() {
    vector < Vertex * > &selected = getSelected();
    EnvRasterizer* rast = getEnvRasterizer();
    EnvelopeMesh* envMesh = getCurrentMesh();

    if (envMesh == nullptr || rast == nullptr) {
        /*
         * Little bit of a hack (not going through the updater)
         */
        if (getSetting(CurrentEnvGroup) == LayerGroups::GroupWavePitch && getSetting(WaveLoaded)) {
            if (PitchedSample* sample = getObj(Multisample).getCurrentSample()) {
                auto& pitchRast = getObj(EnvWavePitchRast);
                sample->createPeriodsFromEnv(getObj(MeshLibrary), &pitchRast);
                getObj(FileManager).saveWavePitchEnvelope(sample);
            }

            doUpdate(SourceSpectrum3D);
        }

        return;
    }

    // RT-off retains its original local intercept/index preparation.
    if (!getSetting(UpdateGfxRealtime)) {
        rast->calcIntercepts();
        rast->evaluateLoopSustainIndices();
    }
    const auto snapshot = rasterizerSnapshot();
    Rasterization::EnvelopeMarkerResult effective;
    rast->getIndices(effective.loopIndex, effective.sustainIndex);
    const auto markers = EnvelopeMarkerEditing::inspectAndRepairSelection(
            *envMesh, snapshot.intercepts(), selected, effective, EnvRasterizer::loopMinSizeIcpts);
    if (markers.reevaluateRequested) {
        rast->evaluateLoopSustainIndices();
        envPanel->repaint();
    }
    loopIcon.setApplicable(markers.loopApplicable);
    loopIcon.setHighlit(markers.loopSelected);
    sustainIcon.setHighlit(markers.sustainSelected);

    if (getSetting(CurrentEnvGroup) == LayerGroups::GroupWavePitch && getSetting(WaveLoaded)) {
        if (PitchedSample* sample = getObj(Multisample).getCurrentSample()) {
            getObj(FileManager).saveWavePitchEnvelope(sample);
        }
    }
}

bool EnvelopeInter2D::isPitchEnvelope() {
    int currentEnv = getSetting(CurrentEnvGroup);

    return currentEnv == LayerGroups::GroupPitch || currentEnv == LayerGroups::GroupWavePitch;
}

EnvelopeMesh* EnvelopeInter2D::getCurrentMesh() {
    return dynamic_cast<EnvelopeMesh*>(Interactor::getMesh());
}

void EnvelopeInter2D::showCoordinates() {
    const int group = getSetting(CurrentEnvGroup);
    const auto* props = getObj(MeshLibrary).getCurrentEnvProps(group);
    if (props == nullptr) {
        DBG("ShowCoordinates: Env props are null");
        return;
    }
    EnvelopePointerInteraction::Readout input;
    input.group = group;
    input.worldX = state.currentMouse.x;
    input.tempoSync = props->tempoSync;
    input.effectiveScale = props->getEffectiveScale();
    input.voiceLengthSeconds = getObj(SynthAudioSource).getVoiceLengthSeconds();
  #if PLUGIN_MODE
    input.beats = getObj(PluginProcessor).getCurrentPosition().timeSigNumerator;
  #endif
    if (group == LayerGroups::GroupPitch) {
        input.midiKey = getObj(MorphPanel).getCurrentMidiKey();
    }
    if (group == LayerGroups::GroupWavePitch) {
        if (const auto* sample = getObj(Multisample).getCurrentSample()) {
            input.sampleFundamental = sample->fundNote;
        }
        input.sampleRate = getObj(AudioHub).getSampleRate();
    }
    const auto sampler = rasterizer != nullptr ? rasterizer->sampler() : Rasterization::SamplerView {};
    showConsoleMsg(EnvelopePointerInteraction::coordinates(sampler, input));
}

bool EnvelopeInter2D::synchronizeEnvPoints(bool vertexIsLoopVert) {
    if (auto* rast = getEnvRasterizer()) {
        const auto snapshot = rast->snapshotView();
        Rasterization::EnvelopeMarkerResult effective;
        rast->getIndices(effective.loopIndex, effective.sustainIndex);
        VertexValueBatch applied;
        const auto result = EnvelopeMarkerEditing::synchronize(
                snapshot.intercepts(), effective, vertexIsLoopVert,
                vertexTransformUndoer.isPending() ? &applied : nullptr);
        if (!applied.writes.empty() && !adoptCoordinateWrites(applied)) {
            return false;
        }
        return result.legacyChanged;
    }
    return false;
}

void EnvelopeInter2D::buttonClicked(Button* button) {
    progressMark

    if (button == &volumeIcon)          switchedEnvelope(LayerGroups::GroupVolume);
    else if (button == &pitchIcon)      switchedEnvelope(LayerGroups::GroupPitch);
    else if (button == &wavePitchIcon)  switchedEnvelope(LayerGroups::GroupWavePitch);
    else if (button == &scratchIcon)    switchedEnvelope(LayerGroups::GroupScratch);

    else if (button == &contractIcon || button == &expandIcon) {
        if (button == &contractIcon) {
            envPanel->zoomAndRepaint();
        } else {
            ZoomRect &rect = envPanel->getZoomPanel()->getZoomRect();
            rect.w = rect.xMaximum;
            rect.x = 0;

            envPanel->getZoomPanel()->panelZoomChanged(false);
            envPanel->repaint();
        }
    } else if (button == &addRemover.add || button == &addRemover.remove || button == &enableButton) {
        EnvelopeEditorState::Result result;
        {
            const ScopedLock command(getObj(SynthAudioSource).getLock());
            if (button == &enableButton) {
                result = envelopeEditor.toggleEnabled();
            } else if (button == &addRemover.add) {
                result = envelopeEditor.addLayer();
            } else {
                result = envelopeEditor.removeLayer();
            }
        }
        finishEnvelopeCommand(result);
    } else if (button == &configIcon) {
        showConfigurationMenu();
    } else if (button == &loopIcon || button == &sustainIcon) {
        toggleEnvelopePoint(button);
    }
}

void EnvelopeInter2D::toggleEnvelopePoint(Button* button) {
    using Marker = EnvelopeMarkerEditing::Marker;
    using Rejection = EnvelopeMarkerEditing::Rejection;
    const auto marker = button == &loopIcon ? Marker::Loop : Marker::Sustain;
    const auto snapshot = rasterizerSnapshot();
    const auto result = EnvelopeMarkerEditing::toggleMembership(
            getCurrentMesh(), snapshot.intercepts(), getSelected(), marker, getSetting(DrawWave));
    switch (result.rejection) {
        case Rejection::SingleSelection:
            showConsoleMsg("Select a single vertex");
            return;
        case Rejection::WaveDraw:
            showConsoleMsg("Cannot set loop in wave draw mode");
            return;
        case Rejection::MissingMesh:
        case Rejection::MissingCube:
            jassertfalse;
            return;
        case Rejection::None:
            break;
    }
    getEnvRasterizer()->evaluateLoopSustainIndices();
    const bool synchronized = synchronizeEnvPoints(true);
    auto& icon = marker == Marker::Loop ? loopIcon : sustainIcon;
    icon.setHighlit(result.buttonSelected);
    if (!result.legacyChanged && !synchronized) {
        performUpdate(Update);
    } else {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
        flag(DidMeshChange) = true;
        refresh();
    }
}

void EnvelopeInter2D::switchedEnvelope(int envEnum, bool performUpdate, bool force) {
    progressMark

    int oldEnvEnum = getSetting(CurrentEnvGroup);

    if (!envelopeEditor.selectGroup(envEnum, force)) {
        return;
    }
    bool changedToOrFromVol = (envEnum == LayerGroups::GroupVolume) != (oldEnvEnum == LayerGroups::GroupVolume);

    envPanel->backgroundTempoSynced = envelopeEditor.tempoSynced();

    updateHighlights();

    setRasterizer(graphicSource.bindCurrent());

    if (getSetting(CurrentMorphAxis) == Vertex::Time && changedToOrFromVol) {
        envPanel->updateBackground(false);
    }

    enableButton.setHighlit(isCurrentMeshActive());

    if ((oldEnvEnum == LayerGroups::GroupScratch) != (envEnum == LayerGroups::GroupScratch)) {
        if (envEnum == LayerGroups::GroupScratch) {
            envPanel->setSelectorVisibility(true);
        } else {
            envPanel->setSelectorVisibility(false);
        }
    }

    state.reset();
    clearSelectedAndCurrent();

    configIcon.setPowered(envelopeEditor.configurationActive());
    configIcon.setApplicable(envelopeEditor.configurable());
    enableButton.setApplicable(envelopeEditor.enableAvailable());

    layerType = envEnum;
    envPanel->curveIsBipolar = envEnum == LayerGroups::GroupPitch || envEnum == LayerGroups::GroupWavePitch;
    vertsAreWaveApplicable = envEnum == LayerGroups::GroupWavePitch;

    delegateUpdate(performUpdate);
}

void EnvelopeInter2D::adjustAddedLine(VertCube* addedLine) {
    EnvelopeMesh::spanFullTime(*addedLine);
}

void EnvelopeInter2D::doSustainReleaseChange(bool isSustain) {
}

void EnvelopeInter2D::performUpdate(UpdateType updateType) {
    Interactor::performUpdate(updateType);
}

void EnvelopeInter2D::doExtraMouseDrag(const MouseEvent &e) {
    Interactor2D::doExtraMouseDrag(e);

    if (actionIs(DraggingVertex) || actionIs(ReshapingCurve) || actionIs(DraggingCorner)) {
        if (getSetting(CurrentEnvGroup) == LayerGroups::GroupWavePitch && getSetting(WaveLoaded)) {
            if (PitchedSample* sample = getObj(Multisample).getCurrentSample()) {
                auto& pitchRast = getObj(EnvWavePitchRast);
                sample->createPeriodsFromEnv(getObj(MeshLibrary), &pitchRast);
            }
        }

        syncEnvPointsImplicit();
    }
}

int EnvelopeInter2D::getUpdateSource() {
    if (getSetting(CurrentEnvGroup) == LayerGroups::GroupScratch) {
        return UpdateSources::SourceScratch;
    }

    return updateSource;
}

Mesh* EnvelopeInter2D::getMesh() {
    auto* mesh = graphicSource.authoredMesh(&backupMesh);
    if (mesh == &backupMesh) {
        jassertfalse;
    }
    return mesh;
}

void EnvelopeInter2D::setEnabledHighlight(bool highlit) {
    enableButton.setHighlit(highlit);
}

void EnvelopeInter2D::updateHighlights() {
    int envMesh = getSetting(CurrentEnvGroup);
    enableButton.setHighlit(isCurrentMeshActive());

    volumeIcon.setHighlit(envMesh == LayerGroups::GroupVolume);
    pitchIcon.setHighlit(envMesh == LayerGroups::GroupPitch);
    wavePitchIcon.setHighlit(envMesh == LayerGroups::GroupWavePitch);
    scratchIcon.setHighlit(envMesh == LayerGroups::GroupScratch);
    wavePitchIcon.setApplicable(getSetting(WaveLoaded) == 1);

    jassert(!(wavePitchIcon.isHighlit() && !wavePitchIcon.isApplicable()));
}

bool EnvelopeInter2D::doesMeshChangeWarrantGlobalUpdate() {
    return Interactor::doesMeshChangeWarrantGlobalUpdate();
}

bool EnvelopeInter2D::isCurrentMeshActive() {
    return graphicSource.isCurrentActive();
}

void EnvelopeInter2D::validateMesh() {
    Interactor::validateMesh();

    EnvRasterizer* envRast = getEnvRasterizer();
    EnvelopeMesh* envMesh = getCurrentMesh();

    if (envRast == nullptr || envMesh == nullptr) {
        return;
    }

    bool changed = EnvelopeMarkerEditing::pruneMissingCubes(*envMesh);

    envRast->calcIntercepts();
    envRast->evaluateLoopSustainIndices();

    int loopIdx, sustIdx;
    envRast->getIndices(loopIdx, sustIdx);

    const auto snapshot = envRast->snapshotView();
    changed |= EnvelopeMarkerEditing::pruneLateLoopCubes(*envMesh, snapshot.intercepts(),
            sustIdx, EnvRasterizer::loopMinSizeIcpts);

    if (changed) {
        envRast->evaluateLoopSustainIndices();
        envPanel->repaint();
    }
}

String EnvelopeInter2D::getDefaultFolder() {
    return EnvelopeMeshCommands::defaultFolder(getSetting(CurrentEnvGroup));
}

Range<float> EnvelopeInter2D::getVertexPhaseLimits(Vertex* vert) {
    const auto inherited = Interactor2D::getVertexPhaseLimits(vert);
    auto* rasterizer = getEnvRasterizer();
    if (rasterizer == nullptr) {
        return vertexLimits[Vertex::Phase].getIntersectionWith(inherited);
    }
    int loop;
    int sustain;
    rasterizer->getIndices(loop, sustain);
    const auto snapshot = rasterizer->snapshotView();
    return EnvelopePointConstraints::phaseLimits(vert, snapshot.intercepts(), { loop, sustain },
            vertexLimits[Vertex::Phase], inherited);
}

void EnvelopeInter2D::waveOverlayChanged() {
    progressMark

    bool drawWave = getSetting(DrawWave) == 1;

    if (drawWave) {
        switchedEnvelope(LayerGroups::GroupWavePitch, true, true);
    } else {
        if (getSetting(CurrentEnvGroup) == LayerGroups::GroupWavePitch)
            switchedEnvelope(LayerGroups::GroupPitch, true);
        else {
            getObj(EnvPitchRast).get().setMesh(getObj(MeshLibrary).getCurrentEnvMesh(LayerGroups::GroupPitch));
        }
    }

    updateHighlights();
}

void EnvelopeInter2D::updatePhaseLimit(float limit) {
    limit = jmax(1.f, limit);
    float oldZoomLimit = envPanel->getZoomPanel()->rect.xMaximum;

    if (oldZoomLimit != limit) {
        envPanel->getZoomPanel()->panelZoomChanged(false);
        envPanel->setZoomLimit(limit);
        envPanel->repaint();
    }
}

EnvRasterizer* EnvelopeInter2D::getEnvRasterizer() {
    return getRast(graphicSource.currentGroup());
}

void EnvelopeInter2D::syncEnvPointsImplicit() {
    if (auto* rasterizer = getEnvRasterizer()) {
        if (const auto* mesh = rasterizer->getEnvMesh()) {
            const auto direction = EnvelopeMarkerEditing::implicitDirection(
                    *mesh, getSelected(), state.currentVertex, state.currentCube);
            jassert(!direction.movingLoop || !direction.movingSustain);
            if (direction.synchronize) {
                synchronizeEnvPoints(direction.movingLoop);
            }
        }
    }
}

void EnvelopeInter2D::selectLayer(int index) {
    envelopeEditor.selectLayer(index);
}

void EnvelopeInter2D::layerChanged() {
    state.reset();
    clearSelectedAndCurrent();

    // WavePitch owns an ordinary FX mesh, not an EnvelopeMesh.
    if (envelopeEditor.currentGroup() == LayerGroups::GroupWavePitch) {
        graphicSource.bindCurrent();
    } else {
        graphicSource.rebindCurrentLayerMesh();
    }
    getObj(VertexPropertiesPanel).updateSliderValues(true);

    enableButton.setHighlit(isCurrentMeshActive());
    envPanel->pendingScaleUpdate = true;

    delegateUpdate(true);
}

int EnvelopeInter2D::getLayerType() {
    return getSetting(CurrentEnvGroup);
}

PopupMenu EnvelopeInter2D::configurationMenu(int group) const {
    PopupMenu menu;
    for (const auto& entry : envelopeEditor.configurationItems(group)) {
        if (entry.children.empty()) {
            menu.addItem(entry.id, entry.title, true, entry.checked);
        } else {
            PopupMenu submenu;
            for (const auto& child : entry.children) {
                submenu.addItem(child.id, child.title, true, child.checked);
            }
            menu.addSubMenu(entry.title, submenu);
        }
    }
    return menu;
}

void EnvelopeInter2D::showConfigurationMenu() {
    const auto target = envelopeEditor.target();
    auto menu = configurationMenu(target.group);
    if (menu.getNumItems() == 0) {
        return;
    }
    const auto options = PopupMenu::Options()
            .withTargetScreenArea(configIcon.getScreenBounds())
            .withItemThatMustBeVisible(0)
            .withMinimumNumColumns(1)
            .withMinimumWidth(100)
            .withStandardItemHeight(22);
    menu.showMenuAsync(options, [this, target](int id) {
        EnvelopeEditorState::Result result;
        {
            const ScopedLock command(getObj(SynthAudioSource).getLock());
            result = envelopeEditor.chooseConfiguration(target, id);
        }
        finishEnvelopeCommand(result);
    });
}

void EnvelopeInter2D::chooseConfigScale(int id, MeshLibrary::EnvProps* props) {
    if (props != getObj(MeshLibrary).getCurrentEnvProps(envelopeEditor.currentGroup())) {
        return;
    }
    EnvelopeEditorState::Result result;
    {
        const ScopedLock command(getObj(SynthAudioSource).getLock());
        result = envelopeEditor.chooseConfiguration(envelopeEditor.target(), id);
    }
    finishEnvelopeCommand(result);
}

void EnvelopeInter2D::finishEnvelopeCommand(const EnvelopeEditorState::Result& result) {
    if (!result) {
        return;
    }
    using Edit = EnvelopeEditorState;
    envPanel->backgroundTempoSynced = envelopeEditor.tempoSynced();
    enableButton.setHighlit(envelopeEditor.enabled());
    configIcon.setPowered(envelopeEditor.configurationActive());
    if (result.persisted) {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
    }
    if ((result.changes & Edit::Structure) != 0) {
        finishScratchMembership(result.globalRefresh);
    } else if ((result.changes & Edit::Grid) != 0) {
        envPanel->updateBackground(true);
        triggerRefreshUpdate();
    } else if (result.globalRefresh) {
        doGlobalUIUpdate(true);
    } else if ((result.changes & Edit::Enablement) != 0) {
        finishEnvelopeEnablement();
    }
}

void EnvelopeInter2D::finishScratchMembership(bool globalRefresh) {
    getObj(Spectrum3D).getPanelControls()->populateScratchSelector();
    getObj(Spectrum3D).updateScratchComboBox();
    getObj(Waveform3D).getPanelControls()->populateScratchSelector();
    getObj(Waveform3D).updateScratchComboBox();
    layerSelector.refresh(true);
    globalRefresh ? doUpdate(SourceMorph) : doUpdate(SourceScratch);
}

void EnvelopeInter2D::finishEnvelopeEnablement() {
    const bool active = envelopeEditor.enabled();
    if (layerType == LayerGroups::GroupVolume) {
        volumeIcon.setPowered(active);
    } else if (layerType == LayerGroups::GroupPitch) {
        pitchIcon.setPowered(active);
    } else if (layerType == LayerGroups::GroupScratch) {
        scratchIcon.setPowered(active);
    }
    if (envelopeEditor.scratchAffectsCurrent(LayerGroups::GroupTime)) {
        getObj(Waveform3D).setSpeedApplicable(active);
    }
    if (envelopeEditor.scratchAffectsCurrent(LayerGroups::GroupSpect)) {
        getObj(Spectrum3D).setSpeedApplicable(active);
    }
    // Disabling must bypass the active-mesh gate so its previous effect is removed.
    triggerRefreshUpdate();
}

void EnvelopeInter2D::delegateUpdate(bool shouldDoUpdate) {
    if (getSetting(CurrentMorphAxis) != Vertex::Time) {
        if (shouldDoUpdate) {
            doUpdate(SourceEnvelope3D);
        }
    } else {
        if (shouldDoUpdate) {
            if (EnvRasterizer* envRast = getEnvRasterizer()) {
                envRast->setWantOneSamplePerCycle(false);
            }

            performRasterizerUpdate(Update);
            performUpdate(Update);
        }

        envPanel->zoomAndRepaint();
    }
}

void EnvelopeInter2D::reset() {
    layerSelector.reset();
}

void EnvelopeInter2D::enablementsChanged() {
    scratchIcon.setPowered(envelopeEditor.anyActive(LayerGroups::GroupScratch));
    volumeIcon.setPowered(envelopeEditor.anyActive(LayerGroups::GroupVolume));
    pitchIcon.setPowered(envelopeEditor.anyActive(LayerGroups::GroupPitch));
    configIcon.setPowered(envelopeEditor.configurationActive());
}


void EnvelopeInter2D::triggerButton(int id) {
    switch (id) {
        case CycleTour::IdBttnAdd:     buttonClicked(&addRemover.add);    break;
        case CycleTour::IdBttnRemove:  buttonClicked(&addRemover.remove); break;
        case CycleTour::IdBttnEnable:  buttonClicked(&enableButton);      break;
        case CycleTour::IdBttnLoop:    buttonClicked(&loopIcon);          break;
        case CycleTour::IdBttnSustain: buttonClicked(&sustainIcon);       break;
        default:
            break;
    }
}

EnvRasterizer* EnvelopeInter2D::getRast(int envEnum) {
    return graphicSource.envelopeRasterizer(envEnum);
}

void EnvelopeInter2D::rebindRasterizersToCurrentMeshes() {
    graphicSource.rebindCurrentMeshes();
}

bool EnvelopeInter2D::shouldDoDimensionCheck() {
    if (getSetting(CurrentEnvGroup) == LayerGroups::GroupWavePitch) {
        return false;
    }

    return Interactor::shouldDoDimensionCheck();
}

bool EnvelopeInter2D::addNewCube(float startTime, float x, float y, float curve) {
    if (getSetting(CurrentEnvGroup) != LayerGroups::GroupWavePitch) {
        return Interactor::addNewCube(startTime, x, y, curve);
    }

    Interactor2D::doCreateVertex();

    return true;
}

bool EnvelopeInter2D::commitSpecializedPencilCreate(
        const std::vector<Intercept>& fitted, const MorphPosition& morph) {
    if (getSetting(CurrentEnvGroup) != LayerGroups::GroupWavePitch) {
        return false;
    }
    UndoableMeshProcess process(this, UndoHistoryPresentation::pencilDraw);
    const ScopedBooleanSwitcher suspended(suspendUndo);
    removeLinesInRange(Range(fitted.front().x, fitted.back().x), morph);
    const float startTime = getYellow();
    for (const auto& point : fitted) {
        addNewCube(startTime, point.x, point.y, point.shp);
    }
    flag(DidMeshChange) = true;
    return true;
}

vector<VertCube*> EnvelopeInter2D::getLinesToSlideOnSingleSelect() {
    auto* rasterizer = getEnvRasterizer();
    if (rasterizer == nullptr) {
        return {};
    }
    int loop;
    int sustain;
    rasterizer->getIndices(loop, sustain);
    const auto snapshot = rasterizerSnapshot();
    return EnvelopePointConstraints::slidingLines(state.currentCube, snapshot.intercepts(), { loop, sustain });
}
