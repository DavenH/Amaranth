#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>

#include <Design/Updating/Updater.h>
#include <UI/IConsole.h>
#include <UI/Panels/CommonGfx.h>

#include "GuideCurvePanel.h"

#include <UI/Panels/CurvePanelDrawing.h>

#include <Util/ScopedFunction.h>

#include "../Panels/VertexPropertiesPanel.h"
#include "../Widgets/Controls/LayerAddRemover.h"
#include "../Widgets/Controls/GuideMeshSelectionClient.h"
#include "../Widgets/Controls/MeshSelector.h"
#include "../Presentation/GuideCurvePresentation.h"
#include "../../App/CycleTour.h"
#include "../../App/GuideCurveGraphicSource.h"
#include "../../App/GuideLayerMembership.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../CycleDefs.h"
#include "../../Util/CycleEnums.h"

GuideCurvePanel::GuideCurvePanel(SingletonRepo* repo) :
        EffectPanel          (repo, "GuideCurvePanel", false,
                              &repo->get<GuideCurveGraphicSource>("GuideCurveGraphicSource").rasterizer())
    ,   LayerSelectionClient (repo)
    ,   SingletonAccessor    (repo, "GuideCurvePanel")
    ,   noise                (repo, GuideCurvePresentation::sliders()[0].name, GuideCurvePresentation::sliders()[0].hint)
    ,   vertOffset           (repo, GuideCurvePresentation::sliders()[1].name, GuideCurvePresentation::sliders()[1].hint)
    ,   phaseOffset          (repo, GuideCurvePresentation::sliders()[2].name, GuideCurvePresentation::sliders()[2].hint) {
}

GuideCurvePanel::~GuideCurvePanel() {
    masterReference.clear();
    retirePreview();
}

void GuideCurvePanel::init() {
    EffectPanel::init();

    meshLib = &getObj(MeshLibrary);
    meshLib->addListener(this);
    getObj(Document).addListener(this);

    updateSource           = UpdateSources::SourceGuideCurve;
    layerType              = LayerGroups::GroupGuideCurve;
    const auto style = GuideCurvePresentation::viewport(float(getRealConstant(GuideCurvePadding)));
    nameCornerPos          = style.nameCorner;
    curveIsBipolar         = style.bipolar;
    colorA                 = style.colourA;
    colorB                 = style.colourB;
    vertsAreWaveApplicable = true;

    bgPaddingRight = style.grid.paddingRight;
    bgPaddingLeft = style.grid.paddingLeft;
    zoomPanel->rect = style.initialZoom;

    const auto specs = GuideCurvePresentation::sliders();
    HSlider* sliders[] { &noise, &vertOffset, &phaseOffset };
    for (int index = 0; index < 3; ++index) {
        auto& slider = *sliders[index];
        const auto& spec = specs[static_cast<std::size_t>(index)];
        slider.addListener(this);
        slider.setRange(spec.minimum, spec.maximum, spec.interval);
        slider.setValue(spec.initialValue, dontSendNotification);
        slider.setColour(spec.colour);
        slider.setStringFunctions(spec.value, spec.console);
    }
    createNameImage(style.title);
    getObj(GuideCurveRuntime).ensureGuideCount();

    setMeshAndUpdate(meshLib->getEffectiveMesh(LayerGroups::GroupGuideCurve));

    selectionClient = std::make_unique<GuideMeshSelectionClient>(*this, *repo);
    meshSelector = std::make_unique<MeshSelector<Mesh>>(repo, selectionClient.get(), "guide-curves", "mesh", true, false, true);

    panelControls = std::make_unique<PanelControls>(repo, this, this, this, "Guide Curve");
    panelControls->addLayerItems(this, false, true);
    panelControls->addSlider(&noise);
    panelControls->addSlider(&vertOffset);
    panelControls->addSlider(&phaseOffset);
    panelControls->addMeshSelector(meshSelector.get());
}


void GuideCurvePanel::updateDspSync() {
    rasterizeTable();
}

VertexTransformReplay GuideCurvePanel::captureTransformReplay() {
    auto& library = getObj(MeshLibrary);
    auto& graphics = getObj(GuideCurveGraphicSource);
    juce::WeakReference<GuideCurvePanel> alive(this);
    const auto target = library.currentLayerTarget(LayerGroups::GroupGuideCurve);
    auto* expected = library.getCurrentMesh(LayerGroups::GroupGuideCurve);
    return {
        [&library, alive, target, expected] {
            return alive != nullptr && library.isLayerTarget(target)
                    && library.getMesh(target.group, target.layer) == expected;
        },
        [&graphics, target, expected] { graphics.prepareEditedTable(target, expected); }
    };
}

void GuideCurvePanel::rasterizeAllTables() {
    ScopedLambda lock([this] { enterClientLock(); }, [this] { exitClientLock(); });
    getObj(GuideCurveGraphicSource).prepareAllTables();
    repaint();
}

void GuideCurvePanel::rasterizeTable() {
    ScopedLambda lock([this] { enterClientLock(); }, [this] { exitClientLock(); });
    getObj(GuideCurveGraphicSource).prepareSelectedTable();
}

void GuideCurvePanel::preDraw() {
    int currentLayer = meshLib->getLayerGroup(LayerGroups::GroupGuideCurve).current;
    const auto props = getObj(GuideCurveRuntime).parameters(currentLayer);
    CurvePanelDrawing::Canvas canvas {
        *gfx,
        getWidth(),
        getHeight(),
        [this](float x) { return sx(x); },
        [this](float y) { return sy(y); }
    };
    CurvePanelDrawing::drawGuideBackground(canvas, {
        (float) getRealConstant(GuideCurvePadding),
        props.noiseLevel,
        props.verticalOffsetLevel,
        props.phaseOffsetLevel
    });
}

bool GuideCurvePanel::isEffectEnabled() const {
    return true;
}

void GuideCurvePanel::buttonClicked(Button* button) {
    if (button != &panelControls->addRemover.add && button != &panelControls->addRemover.remove) {
        return;
    }
    juce::WeakReference<GuideCurvePanel> alive(this);
    auto& library = *meshLib;
    const auto result = changeMembership(button == &panelControls->addRemover.add);
    if (alive == nullptr || !result || result.previous.generation != library.getLoadGeneration()) {
        return;
    }
    getObj(VertexPropertiesPanel).updateComboBoxes();
    if (alive != nullptr && library.isCurrentLayerTarget(result.current)) {
        panelControls->layerSelector->refresh(result.kind != GuideLayerMembership::Kind::Append && result.previous.layer == 0);
        if (alive != nullptr) {
            alive->repaint();
        }
    }
    if (alive != nullptr && result.previous.generation == library.getLoadGeneration() && result.globalRefresh) {
        getObj(Updater).update(UpdateSources::SourceWaveform3D);
    }
}

GuideLayerMembership::Result GuideCurvePanel::changeMembership(bool adding) {
    juce::WeakReference<GuideCurvePanel> alive(this);
    auto& library = *meshLib;
    auto& watcher = getObj(EditWatcher);
    const auto context = library.currentLayerTarget(layerType);
    GuideLayerMembership owner(*repo, getObj(GuideCurveGraphicSource));
    GuideLayerMembership::Result result;
    bool gated {};
    auto& runtime = getObj(GuideCurveRuntime);
    auto& render = renderLock;
    const auto releaseGate = [&] {
        if (gated) {
            runtime.endAccess();
            render.exit();
            gated = false;
        }
    };
    const auto prepared = [&](const GuideLayerMembership::Result&) { releaseGate(); };
    {
        ScopedLambda balance([] {}, releaseGate);
        const auto accepted = [alive, &watcher, &gated, &runtime, &render, &releaseGate, &owner](
                GuideLayerMembership::Kind kind, const auto& target) {
            if (alive == nullptr) {
                return false;
            }
            if (kind != GuideLayerMembership::Kind::Append) {
                render.enter();
                runtime.beginAccess();
                gated = true;
                alive->clearSelectedAndCurrent(releaseGate);
            }
            if (alive == nullptr || !owner.canMutate(target)) {
                return false;
            }
            render.enter();
            runtime.beginAccess();
            gated = true;
            watcher.setHaveEditedWithoutUndo(true);
            return alive != nullptr;
        };
        result = adding ? owner.add(context, accepted, prepared) : owner.remove(context, accepted, prepared);
    }
    return result;
}

void GuideCurvePanel::sliderDragEnded(Slider* slider) {
    // this usually gets updated in updateDspSync, via postUpdateMessage,
    // but when we're no updating in realtime there are none of these calls
    if (!getSetting(UpdateGfxRealtime) && getObj(GuideCurveLevelState).isCurrentTarget(levelTarget)) {
        rasterizeTable();
    }
    levelGestureActive = false;
    levelTarget = {};
    triggerRestoreUpdate();
}

void GuideCurvePanel::sliderDragStarted(Slider* slider) {
    levelGestureActive = true;
    levelTarget = getObj(GuideCurveLevelState).snapshot().target;
    if (getSetting(UpdateGfxRealtime)) {
        triggerReduceUpdate();
    }
}

void GuideCurvePanel::sliderValueChanged(Slider* slider) {
    auto& owner = getObj(GuideCurveLevelState);
    const auto target = levelGestureActive ? levelTarget : owner.snapshot().target;
    const auto parameter = slider == &noise ? GuideCurveLevelState::Parameter::Noise
            : slider == &vertOffset ? GuideCurveLevelState::Parameter::VerticalOffset
                                    : GuideCurveLevelState::Parameter::PhaseOffset;
    const auto result = owner.setParameter(target, parameter, slider->getValue());
    if (!result.accepted) {
        updateKnobsImplicit();
        return;
    }
    if (result.targetChanged) {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
    }
    if (result.targetChanged && getSetting(UpdateGfxRealtime)) {
        postUpdateMessage();
    }
}

void GuideCurvePanel::layerChanged() {
    progressMark

    getObj(GuideCurveGraphicSource).bindSelected();
    clearSelectedAndCurrent();

    meshLib->layerChanged(LayerGroups::GroupGuideCurve, -1);
    updateKnobsImplicit();
    getEffectRasterizer()->performUpdate(Update);
    performUpdate(Update);
    // this should only trigger updates to self if before envelope viewstage
    //	postUpdateMessage();
}

void GuideCurvePanel::updateKnobsImplicit() {
    const auto snapshot = getObj(GuideCurveLevelState).snapshot();
    if (!snapshot.valid()) {
        return;
    }
    noise.setValue(snapshot.values[0], dontSendNotification);
    vertOffset.setValue(snapshot.values[1], dontSendNotification);
    phaseOffset.setValue(snapshot.values[2], dontSendNotification);
}

void GuideCurvePanel::prepareForPopup() {
    selectionClient->prepareForPopup();
}

void GuideCurvePanel::previewMesh(Mesh* mesh) {
    selectionClient->previewMesh(mesh);
}

void GuideCurvePanel::previewMeshEnded(Mesh* original) {
    selectionClient->previewMeshEnded(original);
}

void GuideCurvePanel::retirePreview() {
    if (selectionClient != nullptr) {
        selectionClient->retirePreview();
    }
}

void GuideCurvePanel::effectiveMeshChanged(int layerGroup, Mesh* mesh) {
    if (layerGroup != layerType || mesh != meshLib->getEffectiveMesh(layerGroup)) {
        return;
    }

    ScopedLambda lock([this] { enterClientLock(); }, [this] { exitClientLock(); });
    setMeshAndUpdate(mesh);
}

void GuideCurvePanel::effectiveMeshChanged(int layerGroup, Mesh* mesh, MeshLibrary::ChangeCause cause) {
    if (cause != MeshLibrary::ChangeCause::PreparedMembership && cause != MeshLibrary::ChangeCause::PreparedContent
            && cause != MeshLibrary::ChangeCause::Preview) {
        effectiveMeshChanged(layerGroup, mesh);
    }
}

void GuideCurvePanel::documentAboutToLoad() {
    retirePreview();
}

void GuideCurvePanel::documentHasLoaded() {
    reset();
    updateKnobsImplicit();
    setMeshAndUpdate(meshLib->getEffectiveMesh(layerType));
}

void GuideCurvePanel::setMeshAndUpdate(Mesh* mesh) {
    getObj(GuideCurveGraphicSource).bindAndUpdate(mesh);
    repaint();
}

void GuideCurvePanel::enterClientLock() {
    getObj(SynthAudioSource).getLock().enter();
    renderLock.enter();
    getObj(GuideCurveRuntime).beginAccess();
}

void GuideCurvePanel::exitClientLock() {
    getObj(GuideCurveRuntime).endAccess();
    renderLock.exit();
    getObj(SynthAudioSource).getLock().exit();
}

Mesh* GuideCurvePanel::getCurrentMesh() {
    return meshLib->getEffectiveMesh(layerType);
}


void GuideCurvePanel::reset() {
    //	panelControls->resetLayerBox();

    panelControls->layerSelector->reset();
}

juce::Component* GuideCurvePanel::getComponent(int which) {
    switch (which) {
        case CycleTour::TargDfrmNoise: 		return &noise;
        case CycleTour::TargDfrmOffset: 	return &vertOffset;
        case CycleTour::TargDfrmPhase: 		return &phaseOffset;
        case CycleTour::TargDfrmMeshSlct: 	return meshSelector.get();
        case CycleTour::TargDfrmLayerAdd:	return &panelControls->addRemover;
        case CycleTour::TargLayerAddButton: return &panelControls->addRemover.add;
        case CycleTour::TargLayerRemoveButton: return &panelControls->addRemover.remove;
        case CycleTour::TargDfrmLayerSlct:	return panelControls->layerSelector.get();
        default:
            break;
    }

    return nullptr;
}

void GuideCurvePanel::triggerButton(int id) {
    switch (id) {
        case CycleTour::IdBttnAdd:      buttonClicked(&panelControls->addRemover.add);    break;
        case CycleTour::IdBttnRemove:   buttonClicked(&panelControls->addRemover.remove); break;
        default:
            break;
    }
}

void GuideCurvePanel::showCoordinates() {
    showConsoleMsg(GuideCurvePresentation::pointerCoordinates(
            state.currentMouse.x, state.currentMouse.y, getRealConstant(GuideCurvePadding)));
}
