#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Audio/PluginProcessor.h>
#include <UI/IConsole.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/CurvePanelDrawing.h>
#include <UI/Panels/CommonGfx.h>
#include <UI/Widgets/Knob.h>

#include "WaveshaperUI.h"

#include "../CycleDefs.h"
#include "../Dialogs/PresetPage.h"
#include "../Panels/Console.h"
#include "../Presentation/WaveshaperPresentation.h"
#include "../Widgets/Controls/MeshSelector.h"
#include "../Widgets/Controls/WaveshaperMeshSelectionClient.h"
#include "../Widgets/Controls/Spacers.h"
#include "../../App/CycleTour.h"
#include "../../App/WaveshaperGraphicSource.h"
#include "../../Audio/SynthAudioSource.h"

const int WaveshaperUI::oversampFactors[5] {
    WaveshaperPresentation::oversampFactors[0],
    WaveshaperPresentation::oversampFactors[1],
    WaveshaperPresentation::oversampFactors[2],
    WaveshaperPresentation::oversampFactors[3],
    WaveshaperPresentation::oversampFactors[4]
};

WaveshaperUI::WaveshaperUI(SingletonRepo* repo) :
        EffectPanel     (repo, "WaveshaperUI", true, &repo->get<Waveshaper>("Waveshaper").rasterizer())
    ,   SingletonAccessor(repo, "WaveshaperUI")
    ,   Worker          (repo, "WaveshaperUI")
    ,   title           (repo, "WAVESHAPER")
    ,   controls        (this, repo, true)
    ,   enabledButton   (5, 5, this, repo, "Enable effect")
    ,   waveshaper      (&repo->get<Waveshaper>("Waveshaper")) {
}

WaveshaperUI::~WaveshaperUI() {
    masterReference.clear();
    retirePreview();
}

void WaveshaperUI::init() {
    EffectPanel::init();
    meshSubscription.reset();
    meshSubscription = getObj(MeshLibrary).subscribe(*this);

    updateSource = UpdateSources::SourceWaveshaper;
    layerType = LayerGroups::GroupWaveshaper;

    const auto style = WaveshaperPresentation::style(getRealConstant(WaveshaperPadding));
    curveIsBipolar = style.bipolar;
    colorA = style.colourA;
    colorB = style.colourB;
    vertsAreWaveApplicable = true;
    nameCornerPos = style.nameCorner;

    bgPaddingRight = style.grid.paddingRight;
    bgPaddingLeft = style.grid.paddingLeft;
    bgPaddingTop = style.grid.paddingTop;
    bgPaddingBttm = style.grid.paddingBottom;

    zoomPanel->rect.x = style.initialZoom.x;
    zoomPanel->rect.w = style.initialZoom.w;
    zoomPanel->rect.y = style.initialZoom.y;
    zoomPanel->rect.h = style.initialZoom.h;

    oversampLabel.setText(style.oversampleCaption, dontSendNotification);
    oversampLabel.setEditable(false, false);
    oversampLabel.setColour(Label::textColourId, style.oversampleLabelInk);
    oversampLabel.setFont(*getObj(MiscGraphics).getSilkscreen());
    oversampLabel.setBorderSize(BorderSize<int>());

    for (int selectedId = 1; selectedId < numElementsInArray(oversampFactors); ++selectedId) {
        oversampleBox.addItem(String(oversampFactors[selectedId]), selectedId);
    }
    oversampleBox.addListener(this);
    oversampleBox.setSelectedId(1, dontSendNotification);

    for (int index = 0; index < Waveshaper::numWaveshaperParams; ++index) {
        const auto spec = WaveshaperPresentation::knob(index, controls.getWidth());
        auto* knob = new Knob(repo, index, spec.hint, WaveshaperState::resetValue(index));
        knob->setStringFunctions(spec.display, spec.console);
        paramGroup->addSlider(knob);

        auto& label = labels[index];
        label.setText(spec.caption, dontSendNotification);
        label.setEditable(false, false);
        label.setFont(*getObj(MiscGraphics).getSilkscreen());
        label.setColour(Label::textColourId, style.labelInk);
        label.setMinimumHorizontalScale(1.f);
        label.setBorderSize(BorderSize<int>());
    }

    paramGroup->listenToKnobs();
    createNameImage(style.title, false, true);

    paramGroup->setValueSource(waveshaper->parameters());
    refreshParameterDisplays();

    selectionClient = std::make_unique<WaveshaperMeshSelectionClient>(*this, *repo);
    selector = std::make_unique<MeshSelector<Mesh>>(repo, selectionClient.get(), "waveshaper", "mesh", false, true, true);

    const auto slots = WaveshaperPresentation::stripSlots();
    controls.addDynamicSizeComponent(new ClearSpacer(slots[WaveshaperPresentation::LeadingSpace].expandedSize, false));
    controls.addButton(&enabledButton);
    controls.addDynamicSizeComponent(new ClearSpacer(slots[WaveshaperPresentation::EnableSpace].expandedSize));
    controls.addDynamicSizeComponent(paramGroup->getKnob<Knob>(Waveshaper::Preamp), false);
    controls.addDynamicSizeComponent(new ClearSpacer(slots[WaveshaperPresentation::KnobSpace].expandedSize));
    controls.addDynamicSizeComponent(paramGroup->getKnob<Knob>(Waveshaper::Postamp), false);
    controls.addDynamicSizeComponent(new ClearSpacer(slots[WaveshaperPresentation::AntiAliasSpace].expandedSize, false));
    controls.addDynamicSizeComponent(selector.get(), false);

    for (int i = 0; i < (int) paramGroup->getNumParams(); ++i) {
        controls.addAndMakeVisible(paramGroup->getKnob<juce::Component>(i));
        controls.addAndMakeVisible(&labels[i]);
    }

    controls.addAndMakeVisible(selector.get());
    controls.addAndMakeVisible(&oversampLabel);
    controls.addAndMakeVisible(&oversampleBox);
    documentSubscription.reset();
    documentSubscription = getObj(CycleEffectsDocument).subscribe(*this);
}

void WaveshaperUI::effectRestored(const Effect* effect, CycleEffectsDocument::Format, bool) {
    if (effect == waveshaper.get()) {
        retirePreview();
        refreshParameterDisplays();
    }
}

void WaveshaperUI::preDraw() {
}

void WaveshaperUI::postCurveDraw() {
    CurvePanelDrawing::Canvas canvas {
        *gfx,
        getWidth(),
        getHeight(),
        [this](float x) { return sx(x); },
        [this](float y) { return sy(y); }
    };
    CurvePanelDrawing::drawWaveshaperBounds(
            canvas, (float) getRealConstant(WaveshaperPadding));
}

void WaveshaperUI::setMeshAndUpdate(Mesh* mesh) {
    waveshaper->setMeshAndUpdate(mesh);
    repaint();
}

void WaveshaperUI::previewMesh(Mesh* mesh) {
    selectionClient->previewMesh(mesh);
}

void WaveshaperUI::previewMeshEnded(Mesh* oldMesh) {
    selectionClient->previewMeshEnded(oldMesh);
}

void WaveshaperUI::retirePreview() {
    if (selectionClient != nullptr) {
        selectionClient->retirePreview();
    }
}

bool WaveshaperUI::canPasteMesh(const MeshLibrary& library) const {
    return selectionClient != nullptr && selectionClient->canPasteMesh(library);
}

void WaveshaperUI::effectiveMeshChanged(int layerGroup, Mesh* mesh) {
    if (layerGroup != layerType) {
        return;
    }

    ignoreUnused(mesh);
    repaint();
}

void WaveshaperUI::enterClientLock() {
    getObj(SynthAudioSource).getLock().enter();
    renderLock.enter();
}

void WaveshaperUI::exitClientLock() {
    renderLock.exit();
    getObj(SynthAudioSource).getLock().exit();
}

String WaveshaperUI::getKnobName(int index) const {
    return WaveshaperPresentation::knob(index, controls.getWidth()).caption;
}

void WaveshaperUI::doGlobalUIUpdate(bool force) {
    Interactor::doGlobalUIUpdate(force);
}

void WaveshaperUI::reduceDetail() {
    Interactor::reduceDetail();
}

void WaveshaperUI::restoreDetail() {
    Interactor::restoreDetail();
}

bool WaveshaperUI::updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) {
    return waveshaper->paramChanged(knobIndex, knobValue, doFurtherUpdate);
}

void WaveshaperUI::updateDspSync() {
    waveshaper->updateDspSync();
}

VertexTransformReplay WaveshaperUI::captureTransformReplay() {
    WaveshaperGraphicSource source(*repo);
    juce::WeakReference<WaveshaperUI> alive(this);
    auto& library = getObj(MeshLibrary);
    const auto target = library.currentLayerTarget(LayerGroups::GroupWaveshaper);
    const auto* expected = library.getCurrentMesh(LayerGroups::GroupWaveshaper);
    return {
        [source, alive, target, expected] {
            return alive != nullptr && source.isPreparedBinding(target, expected);
        },
        [source, alive, target, expected]() mutable {
            if (alive != nullptr) {
                source.prepareBoundEdit(target, expected);
            }
        }
    };
}

void WaveshaperUI::writeXML(XmlElement* registryElem) const {
    waveshaper->parameters().writeXML(registryElem);
}

bool WaveshaperUI::readXML(const XmlElement* registryElem) {
    const bool result = waveshaper->parameters().readXML(registryElem);
    effectRestored(waveshaper.get(), CycleEffectsDocument::Format::XML, result);
    return result;
}

var WaveshaperUI::writeJSON() const {
    return waveshaper->parameters().writeJSON();
}

bool WaveshaperUI::readJSON(const var& object) {
    const bool result = waveshaper->parameters().readJSON(object);
    effectRestored(waveshaper.get(), CycleEffectsDocument::Format::JSON, result);
    return result;
}

void WaveshaperUI::refreshParameterDisplays() {
    const auto values = waveshaper->parameters().snapshot();
    for (int index = 0; index < Waveshaper::numWaveshaperParams; ++index) {
        paramGroup->setKnobDisplayValue(index, values.parameterValue(index));
    }
    enabledButton.setHighlit(values.enabled);
    oversampleBox.setSelectedId(WaveshaperPresentation::oversampleSelectedIdForFactor(values.oversampleFactor),
                               dontSendNotification);
}

void WaveshaperUI::panelResized() {
    Panel::panelResized();
    controls.resized();

    WaveshaperPresentation::KnobWidths labelWidths;
    for (int index = 0; index < numElementsInArray(labels); ++index) {
        const auto& label = labels[index];
        labelWidths[index] = roundToInt(Util::getStringWidth(label.getFont(), label.getText(false)));
    }

    const auto frame = WaveshaperPresentation::frame(controls.getWidth(), controls.getHeight(),
                                                    controls.presentationFrame(), labelWidths);
    for (int index = 0; index < numElementsInArray(labels); ++index) {
        paramGroup->getKnob<Knob>(index)->setBounds(frame.knobs[index]);
        labels[index].setBounds(frame.labels[index]);
    }
    oversampLabel.setBounds(frame.oversampleLabel);
    oversampleBox.setBounds(frame.oversampleBox);
    oversampleBox.setWantsKeyboardFocus(false);
}

void WaveshaperUI::showCoordinates() {
    getObj(Console).write(WaveshaperPresentation::pointerCoordinates(
            state.currentMouse.x, state.currentMouse.y, getRealConstant(WaveshaperPadding)), IConsole::DefaultPriority);
}

void WaveshaperUI::buttonClicked(Button* button) {
    progressMark

    if (button == &enabledButton) {
        waveshaper->setEnabled(!isEffectEnabled(), true);
        enabledButton.setHighlit(isEffectEnabled());

        forceNextUIUpdate = true;
        triggerRefreshUpdate();
    }
}

bool WaveshaperUI::shouldTriggerGlobalUpdate(Slider* slider) {
    return isEffectEnabled();
}

void WaveshaperUI::doLocalUIUpdate() {
    repaint();
}

void WaveshaperUI::setEffectEnabled(bool enabled) {
    if (waveshaper->setEnabled(enabled)) {
        enabledButton.setHighlit(isEffectEnabled());

        triggerRefreshUpdate();
    }
}

CriticalSection& WaveshaperUI::getClientLock() {
    return getObj(SynthAudioSource).getLock();
}

void WaveshaperUI::comboBoxChanged(ComboBox* box) {
    if (box == &oversampleBox) {
        int id = box->getSelectedId();
        waveshaper->setPendingOversampleFactor(WaveshaperPresentation::oversampleFactorForSelectedId(id));
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);

      #if PLUGIN_MODE
        getObj(PluginProcessor).updateLatency();
      #endif

        triggerRefreshUpdate();
    }
}

juce::Component* WaveshaperUI::getComponent(int which) {
    switch (which) {
        case CycleTour::TargWaveshaperOvsp: return &oversampleBox;
        case CycleTour::TargWaveshaperPre: return paramGroup->getKnob<Knob>(Waveshaper::Preamp);
        case CycleTour::TargWaveshaperPost: return paramGroup->getKnob<Knob>(Waveshaper::Postamp);
        case CycleTour::TargWaveshaperSlct: return selector.get();
        case CycleTour::TargEffectEnable: return &enabledButton;
        default:
            break;
    }

    return nullptr;
}
