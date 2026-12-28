#include <cmath>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include <Curve/Mesh/Mesh.h>
#include <UI/Widgets/CalloutUtils.h>
#include <UI/Widgets/IconButton.h>
#include <Util/LogRegions.h>
#include <Util/StringFunction.h>

#include "Spectrum2D.h"
#include "Spectrum3D.h"
#include "../Presentation/SpectrogramPresentation.h"
#include "../Presentation/OscillatorLayerParameterPresentation.h"

#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include <UI/Panels/OpenGLPanel3D.h>

#include "../CycleDefs.h"
#include "../Panels/Morphing/MorphPanel.h"
#include "../Panels/VertexPropertiesPanel.h"
#include "../VertexPanels/Waveform3D.h"
#include "../Widgets/Controls/LayerAddRemover.h"
#include "../Widgets/Controls/MeshSelector.h"
#include "../Widgets/Controls/Spacers.h"
#include "../../App/CycleTour.h"
#include "../../App/SpectrumGraphicSource.h"
#include "../../App/SourceLayerMembership.h"

#include "../../Audio/SynthAudioSource.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/SpectrumInter2D.h"
#include "../../Inter/SpectrumInter3D.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

#define panelName "Spectrum3D"

namespace {
    constexpr int additiveMode = static_cast<int>(OscillatorLayerState::Mode::Additive);
    constexpr int subtractiveMode = static_cast<int>(OscillatorLayerState::Mode::Subtractive);
}

Spectrum3D::Spectrum3D(SingletonRepo* repo) : 
        Panel3D				(repo, panelName, this, UpdateSources::SourceSpectrum3D, true, false)
    ,	SingletonAccessor	(repo, panelName)
    ,	LayerSelectionClient(repo)
    ,	Worker              (repo, panelName)
    ,	phaseIcon			(3, 6, this, repo, "Phase spectrum", "h")
    ,	magsIcon			(1, 4, this, repo, "Magnitude spectrum", "h")
    ,	additiveIcon		(4, 8, this, repo, "Set Layer Mode to Spectral-Additive")
    ,	subtractiveIcon		(5, 8, this, repo, "Set Layer Mode to Spectral-Filtering")
    ,	spacer6(6)
{
}

void Spectrum3D::init() {
    Panel3D::init();

    interactor3D = &getObj(SpectrumInter3D);
    meshLib      = &getObj(MeshLibrary);
    spect2D      = &getObj(Spectrum2D);
    setInteractor(interactor3D);

    const auto presentation = SpectrogramPresentation::style(getRealConstant(SpectralMargin));
    volumeScale = presentation.surface.valueScale;
    volumeTrans = presentation.surface.valueOffset;
    haveLogarithmicY = presentation.surface.logarithmicY;
    paddingLeft = presentation.paddingLeft;
    paddingRight = presentation.paddingRight;
    vertPadding = presentation.verticalPadding;
    minorBrightness = presentation.minorBrightness;
    majorBrightness = presentation.majorBrightness;
    nameCornerPos = presentation.nameCorner;
    SpectrogramPresentation::readPalettes(gradient, phaseGradient);

    const auto pan = OscillatorLayerParameterPresentation::pan();
    const auto range = OscillatorLayerParameterPresentation::range(getSetting(MagnitudeDrawMode) == 1);
    paramGroup->addSlider(layerPan = new HSlider(repo, pan.label, pan.help, true));
    paramGroup->addSlider(dynRangeKnob = new HSlider(repo, range.label, range.help, true));
    layerPan->setStringFunctions(pan.value, pan.console);

    layerPan	->setValue(0.5, dontSendNotification);
    dynRangeKnob->setValue(0.5, dontSendNotification);
    paramGroup	->listenToKnobs();

    createNameImage(presentation.magnitudeTitle);
    createNameImage(presentation.phaseTitle, true);

    zoomPanel->rect.h = presentation.initialZoom.h;
    zoomPanel->rect.yMinimum = presentation.initialZoom.yMinimum;
    zoomPanel->rect.yMaximum = presentation.initialZoom.yMaximum;
    zoomPanel->panelComponentChanged(openGL.get(), nullptr);

    panelControls = std::make_unique<PanelControls>(repo, interactor3D, this, this, "Magnitude Spectrum Layer");
    panelControls->addSlider(layerPan);
    panelControls->addSlider(dynRangeKnob);
    panelControls->addLayerItems(this, true);
    panelControls->addEnablementIcon();
    panelControls->enableCurrent.setHighlit(true);
    panelControls->drawLabel = true;

    modeChanged(getSetting(MagnitudeDrawMode) == 1, false);

    juce::Component* tempMode[] = { &magsIcon, 	 &phaseIcon };
    juce::Component* tempOper[] = { &additiveIcon, &subtractiveIcon };

    CalloutUtils::addRetractableCallout(operCO, operPO, repo, 4, 8, tempOper,
                                        numElementsInArray(tempOper), panelControls.get(), false);

    operCO->translateUp1 = true;

    CalloutUtils::addRetractableCallout(modeCO, modePO, repo, 3, 7, tempMode,
                                        numElementsInArray(tempMode), panelControls.get(), true);

    panelControls->addDomainItems(modeCO.get());
    panelControls->addLeftItem(operCO.get(), true);
    panelControls->addLeftItem(&spacer6);
    panelControls->addScratchSelector();

    meshSelector = std::make_unique<MeshSelector<Mesh>>(repo, getObj(SpectrumInter3D).getSelectionClient(), "spectrum", "mesh", true, true);
    panelControls->addMeshSelector(meshSelector.get());

    additiveIcon.setHighlit(true);
    layerPan->setRange(0, 1, OscillatorLayerParameterPresentation::interval);
    dynRangeKnob->setRange(0, 1, OscillatorLayerParameterPresentation::interval);
    dynRangeKnob->setStringFunctions(range.value, range.console);

    magsIcon.setHighlit(getSetting(MagnitudeDrawMode) == 1);
    phaseIcon.setHighlit(getSetting(MagnitudeDrawMode) == 0);
}

void Spectrum3D::drawPlaybackLine() {
}

void Spectrum3D::updateBackground(bool onlyVerticalBackground) {
    Panel::updateBackground(true);

    int midiKey = getObj(MorphPanel).getCurrentMidiKey();
    Buffer<float> ramp = getObj(LogRegions).getRegion(midiKey);

    if (auto lines = SpectrogramPresentation::minorLines(ramp)) {
        jassert(lines->size() <= size_t(maxMinorSize));
        horzMinorLines.resize(int(lines->size()));
        Buffer<float>(lines->data(), int(lines->size())).copyTo(horzMinorLines);
    }
}

void Spectrum3D::panelResized() {
    Panel::panelResized();
}

void Spectrum3D::zoomUpdated(int updateSource) {
    Panel3D::zoomUpdated(updateSource);

    if (updateSource != UpdateSources::SourceWaveform3D &&
        updateSource != UpdateSources::SourceSpectrum3D) {
        return;
    }

    Waveform3D& waveform = getObj(Waveform3D);
    ZoomRect& source = updateSource == UpdateSources::SourceSpectrum3D
                           ? getZoomPanel()->rect
                           : waveform.getZoomPanel()->rect;
    ZoomRect& dest = updateSource == UpdateSources::SourceSpectrum3D
                         ? waveform.getZoomPanel()->rect
                         : getZoomPanel()->rect;

    dest.x = source.x;
    dest.w = source.w;

    waveform.getZoomPanel()->panelZoomChanged(false);
    waveform.updateBackground(false);
    waveform.bakeTexturesNextRepaint();
    waveform.repaint();
}

vector <Color>& Spectrum3D::getGradientColours() {
    return getSetting(MagnitudeDrawMode) ? gradient.getColours() : phaseGradient.getColours();
}

void Spectrum3D::reset() {
    panelControls->resetSelector();
}

void Spectrum3D::reconcileLoadedState() {
    if (panelControls == nullptr) {
        return;
    }

    panelControls->refreshSelector();
    modeChanged(getSetting(MagnitudeDrawMode) == 1, false);
    setIconHighlightImplicit();
    updateKnobValue();
    enablementsChanged();
}

void Spectrum3D::modeChanged(bool isMags, bool updateInteractors) {
    SpectrumGraphicSource source(*repo);
    const auto mode = source.selectDisplayMode(isMags, true);
    interactor->layerType = source.currentGroup();

    auto& f2 = getObj(SpectrumInter2D);
    auto& f3 = getObj(SpectrumInter3D);

    f2.layerType = interactor->layerType;
    f3.layerType = interactor->layerType;

    f2.vertexProps.dimensionNames.set(Vertex::Amp, isMags ? "Magn" : "Phase");
    f3.vertexProps.dimensionNames = f2.vertexProps.dimensionNames;

    GraphicRasterizer* rasterizer = mode.rasterizer;

    const auto formatting = OscillatorLayerParameterPresentation::range(isMags);
    dynRangeKnob->setStringFunctions(formatting.value, formatting.console);

    updateColours();

    panelControls->enableCurrent.setHighlit(getCurrentProperties()->active);
    panelControls->addRemover.setLayerString(isMags ? "Magnitude Spectrum Layer" :
                                                      "Phase Spectrum Layer");

    int nameTex = isMags ? NameTexture : NameTextureB;
    setNameTextureId(nameTex);
    spect2D->setNameTextureId(nameTex);
    updateScratchComboBox();

    dynRangeKnob->setName(formatting.label);

    f3.setRasterizer(rasterizer);
    f2.setRasterizer(rasterizer);
    f3.updateSelectionClient();
    panelControls->refreshSelector();

    if (updateInteractors) {
        f3.update(Update);
        f2.updateDspSync();
        f2.update(Update);
    }
}

void Spectrum3D::buttonClicked(Button* button) {
    Mesh* mesh 			= interactor->getMesh();
    bool drawMagsFlag 	= getSetting(MagnitudeDrawMode) == 1;
    int groupIdx		= drawMagsFlag ? LayerGroups::GroupSpect : LayerGroups::GroupPhase;

    MeshLibrary::Properties* props = getCurrentProperties();
    MeshLibrary::LayerGroup& group = meshLib->getLayerGroup(groupIdx);

    if (button == &magsIcon || button == &phaseIcon) {
        bool isMags = button == &magsIcon;

        if (isMags == (getSetting(MagnitudeDrawMode) == 1)) {
            return;
        }

        modeChanged(isMags, true);

//		getObj(SpectrumInter3D).postUpdateMessage();
    } else if (button == &additiveIcon ||
               button == &subtractiveIcon) {

        const bool isAdditive = button == &additiveIcon;
        auto& owner = getObj(OscillatorLayerState);
        const auto result = owner.commandMode(owner.selection(groupIdx).source,
                isAdditive ? additiveMode : subtractiveMode);
        if (!result.publish) {
            return;
        }

        updateColours();

        if (getObj(OscillatorLayerState).shouldRefreshGraphics(groupIdx, OscillatorLayerState::Edit::Mode)) {
            doUpdate(SourceSpectrum3D);
        }
    } else if (button == &panelControls->addRemover.add ||
               button == &panelControls->addRemover.remove) {
        SourceLayerMembership membership(*repo);
        const auto context = getObj(OscillatorLayerState).selection(groupIdx).source;
        const auto accepted = [this](SourceLayerMembership::Kind, const auto&) {
            getObj(EditWatcher).setHaveEditedWithoutUndo(true);
        };
        const auto result = button == &panelControls->addRemover.add
                ? membership.add(context, accepted) : membership.remove(context, accepted);
        if (!result) {
            return;
        }
        const bool forceUpdate = result.selectedBindingChanged || result.kind == SourceLayerMembership::Kind::ResetLast;
        panelControls->refreshSelector(forceUpdate);
        if (forceUpdate) {
            triggerRefreshUpdate();
        }
    } else if (button == &panelControls->upDownMover.up ||
               button == &panelControls->upDownMover.down) {
        Component::SafePointer<PanelControls> safeControls(panelControls.get());
        auto& library = *meshLib;
        auto& watcher = getObj(EditWatcher);
        const bool isUp = button == &panelControls->upDownMover.up;
        const auto result = panelControls->moveLayer(isUp);
        if (!result || result.currentTarget.generation != library.getLoadGeneration()) {
            return;
        }
        if (result.status == MeshLibrary::LayerMoveResult::Status::Moved) {
            watcher.setHaveEditedWithoutUndo(true);
        }
        if (safeControls == nullptr) {
            return;
        }
        doUpdate(SourceSpectrum3D);
        return;
    } else if (button == &panelControls->enableCurrent) {
        getObj(OscillatorLayerState).setActive(groupIdx, group.current, !props->active);
        panelControls->enableCurrent.setHighlit(props->active);

        enablementsChanged();

        if (getObj(OscillatorLayerState).shouldRefreshGraphics(groupIdx, OscillatorLayerState::Edit::Active)) {
            doUpdate(SourceSpectrum3D);
        }
    }

    if(	button == &panelControls->enableCurrent ||
        button == &additiveIcon 				||
        button == &subtractiveIcon) {
        getObj(SynthAudioSource).enablementChanged();
    }

    if(	button != &panelControls->upDownMover.up 	&&
        button != &panelControls->upDownMover.down 	&&
        button != &panelControls->enableCurrent) {
        setIconHighlightImplicit();
    }

    if(button == &magsIcon || button == &phaseIcon) {
        updateKnobValue();
    }
}

void Spectrum3D::layerChanged() {
    progressMark

    interactor->clearSelectedAndCurrent();
    interactor->state.reset();
    getObj(SpectrumInter2D).state.reset();

    updateScratchComboBox();
    setIconHighlightImplicit();
    updateKnobValue();
    updateColours();

    getObj(VertexPropertiesPanel).updateSliderValues(true);

    SpectrumGraphicSource(*repo).updateLayerSelection();

    getObj(SpectrumInter2D).update(Update);
    getObj(SpectrumInter3D).shallowUpdate();
}

int Spectrum3D::getLayerType() {
    return interactor->layerType;
}

void Spectrum3D::setIconHighlightImplicit() {
    bool isMags = getSetting(MagnitudeDrawMode) == 1;

    magsIcon.setHighlit(isMags);
    phaseIcon.setHighlit(! isMags);

    additiveIcon.setApplicable(isMags);
    subtractiveIcon.setApplicable(isMags);

    MeshLibrary::Properties* props = getCurrentProperties();
    panelControls->enableCurrent.setHighlit(props->active);

    if (isMags) {
        additiveIcon.setHighlit(props->mode == additiveMode);
        subtractiveIcon.setHighlit(props->mode == subtractiveMode);
    }
}

void Spectrum3D::updateKnobValue() {
    MeshLibrary::Properties* props = getCurrentProperties();

    layerPan->setValue(props->pan.getTargetValue(), dontSendNotification);
    dynRangeKnob->setValue(props->range, dontSendNotification);
}

void Spectrum3D::updateColours() {
    MeshLibrary::Properties* props = getCurrentProperties();

    bool isMags = getSetting(MagnitudeDrawMode) == 1;
    bool polar = SpectrumGraphicSource::curveIsBipolar(isMags, props->mode);

    const auto colours = SpectrogramPresentation::curveColours(polar);
    spect2D->setCurveBipolar(polar);
    spect2D->setColors(colours.positive, colours.negative);
}

void Spectrum3D::layerChanged(int layerGroup, int index) {
    if(layerGroup != (int) LayerGroups::GroupSpect && layerGroup != LayerGroups::GroupPhase) {
        return;
    }
    reconcileLoadedState();
}

bool Spectrum3D::updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) {
    if (knobIndex != Pan && knobIndex != DynRange) {
        return true;
    }
    auto& owner = getObj(OscillatorLayerState);
    const int group = SpectrumGraphicSource(*repo).currentGroup();
    const auto parameter = knobIndex == Pan ? OscillatorLayerState::Parameter::Pan : OscillatorLayerState::Parameter::Range;
    return owner.setParameter(owner.snapshot(group).target, parameter, knobValue).accepted;
}

bool Spectrum3D::shouldTriggerGlobalUpdate(Slider* slider) {
    auto& owner = getObj(OscillatorLayerState);
    return owner.shouldRefreshParameterGraphics(owner.snapshot(SpectrumGraphicSource(*repo).currentGroup()).target);
}

bool Spectrum3D::isScratchApplicable() {
    return getSetting(ViewStage) >= ViewStages::PostEnvelopes;
}

void Spectrum3D::restoreDetail() {
    interactor->restoreDetail();
}

void Spectrum3D::reduceDetail() {
    if (getSetting(DrawWave) == 0) {
        interactor->reduceDetail();
    }
}

void Spectrum3D::doGlobalUIUpdate(bool force) {
    interactor->doGlobalUIUpdate(force);
}

MeshLibrary::LayerGroup& Spectrum3D::getCurrentGroup() {
    int groupIdx = getSetting(MagnitudeDrawMode) == 1 ? LayerGroups::GroupSpect : LayerGroups::GroupPhase;

    return meshLib->getLayerGroup(groupIdx);
}

MeshLibrary::Properties* Spectrum3D::getCurrentProperties() {
    int groupIdx = getSetting(MagnitudeDrawMode) == 1 ? LayerGroups::GroupSpect : LayerGroups::GroupPhase;

    return meshLib->getCurrentProps(groupIdx);
}

void Spectrum3D::changedToOrFromTimeDimension() {
//	phaseIcon.setApplicable(getSetting(CurrentMorphAxis) == Vertex::Time);
}

void Spectrum3D::populateLayerBox() {
//	panelControls->selectorPanel->populateLayerBox();
}

void Spectrum3D::scratchChannelSelected(int channel) {
    MeshLibrary::Properties* props = getCurrentProperties();

    if (props != nullptr) {
        props->scratchChan = channel;
    }
}

void Spectrum3D::updateScratchComboBox() {
    MeshLibrary::LayerGroup& group = getCurrentGroup();

    int scratchChannel = group.layers[group.current].props->scratchChan;
    panelControls->setScratchSelector(scratchChannel);
}

bool Spectrum3D::validateScratchChannels() {
    panelControls->populateScratchSelector();

    const bool changed = getObj(OscillatorLayerState).validateSpectralScratchChannels();

    updateScratchComboBox();

    return changed;
}

int Spectrum3D::getLayerScratchChannel() {
    return getCurrentProperties()->scratchChan;
}

int Spectrum3D::getNumActiveLayers() {
    const int group = getSetting(MagnitudeDrawMode) == 1 ? LayerGroups::GroupSpect : LayerGroups::GroupPhase;
    return getObj(OscillatorLayerState).activeCount(group);
}

void Spectrum3D::enablementsChanged() {
    const auto available = getObj(OscillatorLayerState).availability();
    phaseIcon.setPowered(available.phase);
    magsIcon.setPowered(available.magnitude);
}

juce::Component* Spectrum3D::getComponent(int which) {
    switch (which) {
        case CycleTour::TargDomains: 		return modeCO.get();
        case CycleTour::TargLayerMode: 		return operCO.get();
        case CycleTour::TargPan:			return layerPan;
        case CycleTour::TargRange:			return dynRangeKnob;
        case CycleTour::TargLayerEnable: 	return &panelControls->enableCurrent;
        case CycleTour::TargScratchBox:		return &panelControls->scratchSelector;
        case CycleTour::TargLayerAdder:		return &panelControls->addRemover;
        case CycleTour::TargLayerAddButton: return &panelControls->addRemover.add;
        case CycleTour::TargLayerRemoveButton: return &panelControls->addRemover.remove;
        case CycleTour::TargLayerMover:		return &panelControls->upDownMover;
        case CycleTour::TargLayerMoveUpButton: return &panelControls->upDownMover.up;
        case CycleTour::TargLayerMoveDownButton: return &panelControls->upDownMover.down;
        case CycleTour::TargLayerSlct:		return panelControls->layerSelector.get();
        case CycleTour::TargMeshSelector:	return meshSelector.get();
        default: break;
    }

    return nullptr;
}

void Spectrum3D::triggerButton(int button) {
    switch (button) {
        case CycleTour::IdBttnEnable: 		buttonClicked(&panelControls->enableCurrent); 		break;
        case CycleTour::IdBttnAdd: 	 		buttonClicked(&panelControls->addRemover.add); 		break;
        case CycleTour::IdBttnRemove: 		buttonClicked(&panelControls->addRemover.remove); 	break;
        case CycleTour::IdBttnMoveUp: 		buttonClicked(&panelControls->upDownMover.up); 		break;
        case CycleTour::IdBttnMoveDown: 	buttonClicked(&panelControls->upDownMover.down); 	break;
        case CycleTour::IdBttnModeAdditive: buttonClicked(&additiveIcon); 						break;
        case CycleTour::IdBttnModeFilter: 	buttonClicked(&subtractiveIcon); 					break;
        default: break;
    }
}

int Spectrum3D::getScaleFactor() const {
    return getObj(VisualDsp).getPhaseScaleFactor();
}

Buffer<float> Spectrum3D::getColumnArray() {
    return getObj(VisualDsp).getFreqArray();
}

const vector <Column>& Spectrum3D::getColumns() {
    return getObj(VisualDsp).getFreqColumns();
}

CriticalSection& Spectrum3D::getGridLock() {
    if (getSetting(DrawWave)) {
        return getObj(VisualDsp).getColumnLock(VisualDsp::FreqColType);
    }

    bool postFX = getSetting(ViewStage) >= ViewStages::PostFX;
    return getObj(VisualDsp).getColumnLock(postFX ? VisualDsp::FXColType : VisualDsp::FreqColType);
}

bool Spectrum3D::isSurfaceDetailReduced() {
    auto& rasterizer = getSetting(MagnitudeDrawMode) == 1
            ? getObj(SpectRasterizer)
            : getObj(PhaseRasterizer);
    return rasterizer.isDetailReduced();
}

bool Spectrum3D::willAdjustSurfaceColumns() {
    return !getSetting(DrawWave) && getSetting(CurrentMorphAxis) == Vertex::Red;
}
