#include <App/CycleLayerGroups.h>
#include <App/EditWatcher.h>
#include <App/IrModellerGraphicSource.h>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Algo/FFT.h>
#include <Algo/AutoModeller.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Obj/Ref.h>
#include <UI/Widgets/CalloutUtils.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/CommonGfx.h>
#include <UI/Panels/Texture.h>
#include <UI/Panels/ZoomPanel.h>
#include <Util/Arithmetic.h>
#include <Util/Util.h>

#include "IrModellerUI.h"

#include <UI/Panels/CurvePanelDrawing.h>

#include <Util/StatusChecker.h>

#include "../Dialogs/PresetPage.h"
#include "../Panels/PlaybackPanel.h"
#include "../Presentation/IrModellerGraphicPresentation.h"
#include "../Presentation/IrModellerPresentation.h"
#include "../Widgets/Controls/MeshSelector.h"
#include "../Widgets/Controls/IrModellerMeshSelectionClient.h"

#include "../VertexPanels/Waveform3D.h"


#include "../../App/CycleTour.h"
#include "../../App/Dialogs.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"

#define componentName "IrModellerUI"

namespace {
    namespace Presentation = IrModellerPresentation;
    namespace GraphicPresentation = IrModellerGraphicPresentation;

    const auto loadWaveAction = Presentation::action(Presentation::Action::LoadWave);
    const auto unloadWaveAction = Presentation::action(Presentation::Action::UnloadWave);
    const auto modelWaveAction = Presentation::action(Presentation::Action::ModelWave);
    const auto attackZoomAction = Presentation::action(Presentation::Action::ZoomAttack);
    const auto fullZoomAction = Presentation::action(Presentation::Action::ZoomFull);

    String describeEffectMesh(Mesh* mesh) {
        if (mesh == nullptr) {
            return "mesh=null";
        }

        return "mesh=" + String::toHexString((pointer_sized_int) mesh)
            + " verts=" + String(mesh->getNumVerts())
            + " cubes=" + String(mesh->getNumCubes());
    }
}

IrModellerUI::IrModellerUI(SingletonRepo* repo) :
        EffectPanel       (repo, componentName, true, &repo->get<IrModeller>("IrModeller").rasterizer())
    ,   SingletonAccessor (repo, componentName)
    ,   Worker            (repo, componentName)
    ,   irModeller        (&repo->get<IrModeller>("IrModeller"))
    ,   openWave          (loadWaveAction.iconX, loadWaveAction.iconY, this, repo, loadWaveAction.hint)
    ,   removeWave        (unloadWaveAction.iconX, unloadWaveAction.iconY, this, repo, unloadWaveAction.hint)
    ,   modelWave         (modelWaveAction.iconX, modelWaveAction.iconY, this, repo, modelWaveAction.hint)
    ,   impulseMode       (3, 4, this, repo, "Impulse Mode")
    ,   freqMode          (5, 5, this, repo, "Filter Mode")
    ,   attkZoomIcon      (attackZoomAction.iconX, attackZoomAction.iconY, this, repo, attackZoomAction.hint)
    ,   zoomOutIcon       (fullZoomAction.iconX, fullZoomAction.iconY, this, repo, fullZoomAction.hint)
    ,   bufSizeLabel      ({}, "Buf size")
    ,   spacer8           (8)
    ,   spacer2           (2)
    ,   title             (repo, Presentation::style().controlsTitle) {
    updateSource 			= UpdateSources::SourceIrModeller;
    layerType 				= LayerGroups::GroupIrModeller;
    doesDrawMouseHint 		= true;
    vertsAreWaveApplicable 	= true;

    const auto style = Presentation::style();
    curveIsBipolar = style.bipolar;
    colorA = style.colourA;
    colorB = style.colourB;
    paddingLeft = style.paddingLeft;
    paddingRight = style.paddingRight;
    vertPadding = style.verticalPadding;
    bgPaddingLeft = style.grid.paddingLeft;
    bgPaddingRight = style.grid.paddingRight;
    bgPaddingTop = style.grid.paddingTop;
    bgPaddingBttm = style.grid.paddingBottom;
    backgroundTimeRelevant = style.grid.timeRelevant;
    nameCornerPos = style.nameCorner;

    HSlider* sliders[IrModeller::numTubeParams];
    for (int index = 0; index < IrModeller::numTubeParams; ++index) {
        const auto spec = Presentation::parameter(index, 64);
        auto* slider = new HSlider(repo, spec.caption, spec.hint);
        slider->setStringFunctions(spec.display, spec.console);
        paramGroup->addSlider(slider);
        sliders[index] = slider;
    }
    lengthSlider = sliders[IrModeller::Length];
    gainSlider = sliders[IrModeller::Postamp];
    hpSlider = sliders[IrModeller::Highpass];
    hpSlider->setValue(IrModellerState::resetValue(IrModeller::Highpass), dontSendNotification);

    this->interactor = this;
    lengthSlider->setValue(IrModellerState::resetValue(IrModeller::Length), dontSendNotification);

    paramGroup->listenToKnobs();
    paramGroup->setValueSource(irModeller->parameters());
    createNameImage(style.title);
}

IrModellerUI::~IrModellerUI() {
    masterReference.clear();
    retirePreview();
}

void IrModellerUI::init() {
    EffectPanel::init();

    meshSubscription.reset();
    meshSubscription = getObj(MeshLibrary).subscribe(*this);

    const auto anchors = Presentation::style().zoomAnchors;
    zoomPanel->tendZoomToBottom = anchors.bottom;
    zoomPanel->tendZoomToCentre = anchors.centre;
    zoomPanel->tendZoomToLeft = anchors.left;
    zoomPanel->tendZoomToRight = anchors.right;
    zoomPanel->tendZoomToTop = anchors.top;

    selectionClient = std::make_unique<IrModellerMeshSelectionClient>(*this, *repo);
    selector = std::make_unique<MeshSelector<Mesh>>(repo.get(), selectionClient.get(), "ir-modeller", "mesh", true, false, true);

    juce::Component* wavArr[] = { &openWave, &removeWave, &modelWave };
    juce::Component* zoomArr[]= { &attkZoomIcon, &zoomOutIcon };

    panelControls = std::make_unique<PanelControls>(repo, this, this, nullptr, "Impulse Modeller");
    panelControls->addEnablementIcon();

    CalloutUtils::addRetractableCallout(zoomCO, zoomPO, repo, 6, 2, zoomArr, numElementsInArray(zoomArr), panelControls.get(), false);
    CalloutUtils::addRetractableCallout(waveCO, wavePO, repo, 0, 5, wavArr, numElementsInArray(wavArr), panelControls.get(), false);

    panelControls->addLeftItem(zoomCO.get(), true);
    panelControls->addRightItem(waveCO.get(), true);
    panelControls->addSlider(lengthSlider);
    panelControls->addSlider(gainSlider);
    panelControls->addSlider(hpSlider);
    panelControls->addMeshSelector(selector.get());

    refreshParameterDisplays();

    bufSizeLabel.setFont(*getObj(MiscGraphics).getSilkscreen());
    bufSizeLabel.setColour(Label::textColourId, Colour::greyLevel(0.55f));
    bufSizeLabel.setEditable(false, false);
    bufSizeLabel.setBorderSize(BorderSize<int>());
    documentSubscription.reset();
    documentSubscription = getObj(CycleEffectsDocument).subscribe(*this);
}

void IrModellerUI::effectRestored(const Effect* effect, CycleEffectsDocument::Format, bool) {
    if (effect == irModeller.get()) {
        retirePreview();
        refreshParameterDisplays();
    }
}

void IrModellerUI::initControls() {
}

void IrModellerUI::previewMesh(Mesh* mesh) {
    selectionClient->previewMesh(mesh);
}

void IrModellerUI::previewMeshEnded(Mesh* oldMesh) {
    selectionClient->previewMeshEnded(oldMesh);
}

void IrModellerUI::retirePreview() {
    if (selectionClient != nullptr) {
        selectionClient->retirePreview();
    }
}

bool IrModellerUI::canPasteMesh(const MeshLibrary& library) const {
    return selectionClient != nullptr && selectionClient->canPasteMesh(library);
}

void IrModellerUI::effectiveMeshChanged(int groupId, Mesh* mesh) {
    if (groupId != layerType) {
        return;
    }

    ignoreUnused(mesh);
    repaint();
}

void IrModellerUI::doGlobalUIUpdate(bool force) {
    Interactor::doGlobalUIUpdate(force);
}

void IrModellerUI::reduceDetail() {
    Interactor::reduceDetail();
}

void IrModellerUI::restoreDetail() {
    Interactor::restoreDetail();
}

bool IrModellerUI::paramTriggersAggregateUpdate(int knobIndex) {
    return !paramGroup->updatingAllSliders;
}

void IrModellerUI::setMeshAndUpdate(Mesh* mesh, bool doRepaint) {
    DBG("IrModellerUI::setMeshAndUpdate " + describeEffectMesh(mesh)
        + " repaint=" + String((int) doRepaint));
    irModeller->setMeshAndUpdate(mesh);

    if (doRepaint) {
        repaint();
    }
}

void IrModellerUI::preDraw() {
    const auto product = irModeller->graphicProduct();
    if (product == nullptr) {
        return;
    }
    const auto prepared = GraphicPresentation::prepare(
            product->magnitudes(), product->impulse(), getConstant(FreqTensionScale));
    if (prepared == nullptr) {
        return;
    }
    auto frame = GraphicPresentation::project(*prepared, getViewportBounds(), zoomPanel->rect);

    for (const auto& mask : frame.underlayMasks) {
        gfx->setCurrentColour(mask.colour);
        gfx->fillRect(mask.x1, mask.y1, mask.x2, mask.y2, false);
    }
    gfx->disableSmoothing();
    for (const auto& line : frame.underlayLines) {
        gfx->setCurrentColour(line.colour);
        gfx->drawLine(line.x1, line.y1, line.x2, line.y2, false);
    }
    gfx->enableSmoothing();
    const Buffer<float> gradientY(frame.gradientY.data(), int(frame.gradientY.size()));
    gfx->drawVerticalGradient(frame.firstX, frame.lastX, gradientY, frame.gradientColors);

    BufferXY impulse {
        { frame.impulseX.data(), int(frame.impulseX.size()) },
        { frame.impulseY.data(), int(frame.impulseY.size()) }
    };
    gfx->enableSmoothing();
    gfx->setCurrentLineWidth(frame.strokeWidth);
    gfx->setCurrentColour(frame.strokeColor);
    gfx->drawLineStrip(impulse, true, false);
    gfx->setCurrentLineWidth(1.f);
}

void IrModellerUI::postCurveDraw() {
    const auto style = Presentation::style();
    const auto wave = irModeller->waveProduct();
    if (irModeller->isWavLoaded() && wave != nullptr && !wave->samples().empty()) {
        const auto samples = wave->samples();
        prepareBuffers(samples.size(), samples.size());
        const auto alpha = cBuffer.withSize(samples.size());
        Presentation::prepareSampleOverlay(samples, xy, alpha);
        applyScaleX(xy.x);
        applyScaleY(xy.y);
        drawCurvesFrom(xy, alpha, style.sampleColour, style.sampleColour);
    }

    CurvePanelDrawing::Canvas canvas {
        *gfx,
        getWidth(),
        getHeight(),
        [this](float x) { return sx(x); },
        [this](float y) { return sy(y); }
    };
    CurvePanelDrawing::drawImpulseResponseBounds(canvas, style.domainPadding);
}

bool IrModellerUI::updateDsp(int knobIndex, double knobValue, bool doFurtherUpdate) {
    const bool changed = irModeller->setParameter(knobIndex, knobValue, doFurtherUpdate);
    if (changed && knobIndex == IrModeller::Length) {
        displayedImpulseLength = irModeller->commandedImpulseLength();
        triggerPendingScaleUpdate();
    }
    return changed;
}

void IrModellerUI::updateDspSync() {
    irModeller->updateDspSync();
}

VertexTransformReplay IrModellerUI::captureTransformReplay() {
    IrModellerGraphicSource source(*repo);
    juce::WeakReference<IrModellerUI> alive(this);
    auto& library = getObj(MeshLibrary);
    const auto target = library.currentLayerTarget(LayerGroups::GroupIrModeller);
    const auto* expected = library.getCurrentMesh(LayerGroups::GroupIrModeller);
    return {
        [source, alive, target, expected] {
            return alive != nullptr && source.isCurrentBinding(target, expected);
        },
        [source, alive, target, expected]() mutable {
            if (alive != nullptr) {
                source.prepareAuthoredEdit(target, expected);
            }
        }
    };
}

std::function<void()> IrModellerUI::captureScalarPreparation() {
    return captureTransformReplay().prepare;
}

void IrModellerUI::buttonClicked(Button* button) {

    progressMark

    if (button == &openWave || button == &modelWave) {
        const auto action = button == &openWave ? Dialogs::LoadIRWave : Dialogs::ModelIRWave;
        getObj(Dialogs).showOpenWaveDialog(
                [owner = irModeller.get()](const String& path) { return owner->loadWaveSource(path); },
                "impulses", DialogActions::LoadImpulse, action);
    } else if (button == &removeWave) {
        irModeller->setPendingAction(IrModeller::unloadWav);
    }

    if (button == &attkZoomIcon) {
        panel->getZoomPanel()->zoomToAttack();
    }

    else if (button == &zoomOutIcon) {
        panel->getZoomPanel()->zoomToFull();
    } else if (button == &panelControls->enableCurrent) {
        irModeller->setEnabled(!isEffectEnabled(), true);
        panelControls->enableCurrent.setHighlit(isEffectEnabled());

        forceNextUIUpdate = true;
        triggerRefreshUpdate();
    } else if (button == &impulseMode || button == &freqMode) {
        if (button == &impulseMode) {
        }
    }

    if(button != &panelControls->enableCurrent) {
        repaint();
    }
}

void IrModellerUI::panelResized() {
    //	progressMark

    Panel::panelResized();
}

String IrModellerUI::getKnobName(int index) const {
    switch (index) {
        case IrModeller::Length: 	return "Size";
        case IrModeller::Postamp: 	return "Post";
        case IrModeller::Highpass: 	return "HighPass";
        default:
            break;
    }

    return {};
}

void IrModellerUI::showCoordinates() {
    showConsoleMsg(Presentation::pointerCoordinates(state.currentMouse.x, state.currentMouse.y,
            getRealConstant(IrModellerPadding), irModeller->commandedImpulseLength()));
}

void IrModellerUI::writeXML(XmlElement* registryElem) const {
    irModeller->parameters().writeXML(registryElem);
}

bool IrModellerUI::readXML(const XmlElement* registryElem) {
    const bool restored = irModeller->parameters().readXML(registryElem);
    effectRestored(irModeller.get(), CycleEffectsDocument::Format::XML, restored);
    return restored;
}

var IrModellerUI::writeJSON() const {
    return irModeller->parameters().writeJSON();
}

bool IrModellerUI::readJSON(const var& object) {
    const bool restored = irModeller->parameters().readJSON(object);
    effectRestored(irModeller.get(), CycleEffectsDocument::Format::JSON, restored);
    return restored;
}

void IrModellerUI::refreshParameterDisplays() {
    const auto state = irModeller->parameters().snapshot();
    const int length = IrModeller::calcLength(state.commands[IrModeller::Length]);
    if (displayedImpulseLength != length) {
        displayedImpulseLength = length;
        triggerPendingScaleUpdate();
    }
    for (int index = 0; index < state.parameterCount(); ++index) {
        paramGroup->setKnobDisplayValue(index, state.parameterValue(index));
    }
    if (panelControls != nullptr) {
        panelControls->enableCurrent.setHighlit(state.enabled);
    }
}

void IrModellerUI::setWaveImpulsePath(const String& filename) {
    irModeller->parameters().setWavePath(filename);
}

bool IrModellerUI::shouldTriggerGlobalUpdate(Slider* slider) {
    return isEffectEnabled();
}

void IrModellerUI::setEffectEnabled(bool value) {
    if (irModeller->setEnabled(value)) {
        panelControls->enableCurrent.setHighlit(isEffectEnabled());
        triggerRefreshUpdate();
    }
}

void IrModellerUI::doLocalUIUpdate() {
    repaint();
}

void IrModellerUI::enterClientLock() {
    getObj(SynthAudioSource).getLock().enter();
    renderLock.enter();
}

void IrModellerUI::exitClientLock() {
    renderLock.exit();
    getObj(SynthAudioSource).getLock().exit();
}

void IrModellerUI::modelLoadedWave() {
    const IrModeller::ResourceAccess access(*irModeller);
    PitchedSample& wav = irModeller->getWrapper();

    if(wav.audio.size() < 64) {
        return;
    }

    irModeller->trimWave();

    Buffer<float> channel = wav.audio.left;

    int size = channel.size();
    channel.mul(0.7f);

    int greaterPow2 = Arithmetic::getNextPow2((float) size);
    float scaleRatio = size / float(greaterPow2);
    CriticalSection& audioLock = getObj(SynthAudioSource).getLock();
    Mesh* mesh = getMesh();

    float padding = getRealConstant(IrModellerPadding);
    AutoModeller modeller;
    modeller.modelToInteractor(channel, this, false, padding, 0.1f);

    {
        ScopedLock sl(audioLock);
        ScopedLock sl2(vertexLock);

        mesh->getVerts().push_back(new Vertex(padding - 0.0001f, 0.5f));
        mesh->getVerts().push_back(new Vertex(padding - 0.01f, 	0.5f));

        for (auto& vert: mesh->getVerts()) {
            float& val = vert->values[dims.x];
            val = (val - getRealConstant(IrModellerPadding)) * scaleRatio + getRealConstant(IrModellerPadding);
        }
    }

    // resizes buffers
    paramGroup->setKnobValue(IrModeller::Length, irModeller->calcKnobValue(greaterPow2), false);
    clearSelectedAndCurrent();

    irModeller->audioFileModelled();

    flag(DidMeshChange) = true;
    refresh();	// xxx need both??

    getObj(EditWatcher).setHaveEditedWithoutUndo(true);
}

void IrModellerUI::loadWaveFile() {
    irModeller->doPostWaveLoad();
    refreshParameterDisplays();

    getObj(EditWatcher).setHaveEditedWithoutUndo(true);
}

void IrModellerUI::deconvolve() {
    PitchedSample* wav = getObj(Multisample).getCurrentSample();

    if(wav == nullptr) {
        return;
    }

    float position = getObj(PlaybackPanel).getProgress();

    if(wav->periods.size() < 2) {
        return;
    }

    Buffer<float> waveSource;
    Buffer<float> wavBuffer = wav->audio.left;

    int cycSize = 512;

    float invSize = 1 / float(wav->size());

    int i = 1;
    for (; i < (int) wav->periods.size(); ++i) {
        if (wav->periods[i].sampleOffset * invSize > position) {
            cycSize = wav->periods[i].sampleOffset - wav->periods[i - 1].sampleOffset;
            waveSource = wavBuffer.section(wav->periods[i - 1].sampleOffset, cycSize + cycSize / 4);

            break;
        }
    }

    if (waveSource.empty()) {
        showImportant("Audio file is too short");
        return;
    }

    if (waveSource.max() < 0.005) {
        showImportant("Audio file is silent at this position");
        return;
    }

    int pow2Size = NumberUtils::nextPower2((int) cycSize);

    int quarter = cycSize / 4;
    ScopedAlloc<float> fadeMem(quarter * 6 + cycSize);

    Buffer<float> fadeInUp 		= fadeMem.place(quarter);
    Buffer<float> fadeInDown 	= fadeMem.place(quarter);
    Buffer<float> fadeOutUp 	= fadeMem.place(quarter);
    Buffer<float> fadeOutDown 	= fadeMem.place(quarter);
    Buffer<float> quarterBuf 	= fadeMem.place(quarter);
    Buffer<float> fadedCyc 		= fadeMem.place(cycSize + quarter);

    fadeOutUp	.ramp().sqr();
    VecOps::subCRev(fadeOutUp, 1.f, fadeOutDown);
    VecOps::flip(fadeOutDown, fadeInUp);
    VecOps::subCRev(fadeInUp, 1.f, fadeInDown);

    waveSource	.copyTo(fadedCyc);
    fadedCyc	.mul(fadeInUp);

    VecOps::mul(fadedCyc + cycSize, fadeInDown, quarterBuf);
    fadedCyc.add(quarterBuf);

    int hSize = pow2Size / 2;

    ScopedAlloc<Complex32> freqBuffer(hSize);
    ScopedAlloc<Float32> timeBuffer(pow2Size * 4);

    Buffer<float> 	paddedWav 	= timeBuffer.place(pow2Size);
    Buffer<float> 	synthRast 	= timeBuffer.place(pow2Size);
    Buffer<float>	impSignal	= timeBuffer.place(pow2Size);
    Buffer<float>	paddedMag	= timeBuffer.place(hSize);
    Buffer<float>	paddedPhs	= timeBuffer.place(hSize);
    Buffer<Complex32> impComplex  = freqBuffer.withSize(hSize);

    paddedWav.zero();
    fadedCyc.withSize(cycSize).copyTo(paddedWav);

    Transform wavFFT;
    wavFFT.allocate(pow2Size);
    wavFFT.forward(paddedWav);
    Buffer<Complex32> waveComplex = wavFFT.getComplex() + 1;	// +1 removes dc offset bytes

    synthRast.ramp(1, -2 / float(pow2Size));

    Transform fft;
    fft.allocate(pow2Size);
    fft.forward(synthRast);

    Buffer<Complex32> synthComplex = fft.getComplex();

    jassert(synthComplex.size() == waveComplex.size() + 1);

    // ippsThreshold_32fc_I(synthComplex, synthComplex.size(), 1e-6f, ippCmpLess);
    synthComplex.threshLT({1e-6f, 1e-6f});
    VecOps::div(waveComplex, synthComplex, impComplex);

    impComplex.copyTo(fft.getComplex());
    fft.inverse(impSignal);

    impSignal.offset(cycSize).zero();
    impSignal.mul(0.5 / impSignal.max());

    {
        ScopedLock sl(vertexLock);

        clearSelectedAndCurrent();
    }

    AutoModeller modeller;
    modeller.modelToInteractor(impSignal, this, false, getRealConstant(IrModellerPadding), 0.1f);

    float scaleFactor = pow2Size / float(cycSize);
    Mesh* mesh = getMesh();

    for(auto& vert : mesh->getVerts()) {
        float& phase = vert->values[Vertex::Phase];
        phase = (phase - getRealConstant(IrModellerPadding)) * scaleFactor + getRealConstant(IrModellerPadding);
    }

    paramGroup->setKnobValue(IrModeller::Length, irModeller->calcKnobValue(pow2Size), false);
    irModeller->doPostDeconvolve(pow2Size);

    flag(DidMeshChange) = true;
    refresh();

    getObj(EditWatcher).setHaveEditedWithoutUndo(true);
}

void IrModellerUI::doZoomAction(int action) {
    ZoomPanel* zoomPanel = getZoomPanel();

    if (action == ZoomPanel::ZoomToAttack) {
        zoomPanel->rect = Presentation::domainZoom(zoomPanel->rect, Presentation::Action::ZoomAttack);
    } else if (action == ZoomPanel::ZoomToFull) {
        zoomPanel->rect = Presentation::domainZoom(zoomPanel->rect, Presentation::Action::ZoomFull);
    }

    zoomPanel->panelZoomChanged(false);
}

juce::Component* IrModellerUI::getComponent(int which) {
    switch (which) {
        case CycleTour::TargImpLength: 		return lengthSlider;
        case CycleTour::TargImpGain:		return gainSlider;

        case CycleTour::TargImpHP:			return hpSlider;
        case CycleTour::TargImpZoom:		return zoomCO.get();

        case CycleTour::TargImpLoadWav:		return &openWave;
        case CycleTour::TargImpUnloadWav:	return &removeWave;
        case CycleTour::TargImpModelWav:	return &modelWave;
        default:
            break;
    }

    return nullptr;
}

void IrModellerUI::createScales() {
    vector<Rectangle<float> > newScales;

    auto& mg = getObj(MiscGraphics);
    int fontScale 	 = getSetting(PointSizeScale);
    Font& font 		 = *mg.getAppropriateFont(fontScale);
    float alpha 	 = fontScale == ScaleSizes::ScaleSmall ? 0.65f : 0.85f;

    scalesImage = Image(Image::ARGB, 256 * textTextureScale, 16 * textTextureScale, true);
    Graphics g(scalesImage);
    g.addTransform(AffineTransform::scale((float) textTextureScale));
    g.setFont(font);

    int position = 0;
    int size = irModeller->commandedImpulseLength();

    for (float vertMajorLine: vertMajorLines) {
        const auto tick = Presentation::lengthTick(vertMajorLine, size);
        const auto& text = tick.text;

        int width = Util::getStringWidth(font, text) + 1;
        MiscGraphics::drawShadowedText(g, text, position + 1, font.getHeight(), font, alpha);
        newScales.emplace_back(position, 0, width, font.getHeight());

        position += width + 2;
    }

    ScopedLock sl(renderLock);
    scales = newScales;
}

void IrModellerUI::drawScales() {
    float fontOffset = 7 + jmin(11.f, getSetting(PointSizeScale) * 4.f);
    gfx->setCurrentColour(Color(1));

    for (int i = 0; i < (int) scales.size(); ++i) {
        Rectangle<float>& rect = scales[i];
        float x = vertMajorLines[i];

        scalesTex->rect = Rectangle<float>(sx(x), getHeight() - fontOffset, rect.getWidth(), rect.getHeight());
        gfx->drawSubTexture(scalesTex, rect);
    }
}
