#include <Algo/AutoModeller.h>
#include <App/EditWatcher.h>

#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/PluginProcessor.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Obj/ColorPos.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/CommonGfx.h>
#include <UI/Panels/Texture.h>
#include <UI/Panels/ZoomPanel.h>
#include <UI/Widgets/CalloutUtils.h>

#include "Envelope2D.h"
#include "Spectrum3D.h"
#include "../Presentation/EnvelopeControlsPresentation.h"
#include "../Presentation/EnvelopeCurvePresentation.h"
#include "../Presentation/PlaybackPresentation.h"

#include "../CycleGraphicsUtils.h"
#include "../Widgets/Controls/MeshSelector.h"
#include "../Widgets/Controls/EnvelopeMeshSelectionClient.h"

#include "../../Audio/SynthAudioSource.h"
#include "../../App/CycleTour.h"
#include "../../Curve/Rasterization/Rasterizer/E3Rasterizer.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../Inter/EnvelopeInter3D.h"
#include "../../UI/Panels/PlaybackPanel.h"


Envelope2D::Envelope2D(SingletonRepo* repo) :
        SingletonAccessor(repo, "Envelope2D")
    ,	Panel2D		(repo, "Envelope2D", true, true)
    ,	controls	(repo, this)
    ,	envSelectCO	(nullptr)
    ,	envSelectPO	(nullptr)
    ,	loopCO		(nullptr)
    ,	loopPO		(nullptr)
    ,	scrollListener(this) {
}

Envelope2D::~Envelope2D() {
    documentSubscription.reset();
    controls.destroy();

    meshSelector.reset();
    selectionClient.reset();
    masterReference.clear();
}

void Envelope2D::init() {
    Panel2D::init();
    documentSubscription = getObj(CycleMeshDocument).subscribe(*this);

    const auto presentation = EnvelopeCurvePresentation::viewport();
    vertPadding = presentation.verticalPadding;
    doesDrawMouseHint 	= true;
    curveIsBipolar 		= false;
    const auto paths = EnvelopeCurvePresentation::pathStyle();
    speedApplicable = paths.speedPathsApplicable;
    guideCurveApplicable = paths.guidePathsApplicable;
    e2Interactor		= &getObj(EnvelopeInter2D);
    setInteractor(e2Interactor);

    zoomPanel->rect.w = 1.;
    zoomPanel->tendZoomToRight = false;
    zoomPanel->rect.xMaximum = presentation.initialZoom.xMaximum;

    colorA = presentation.colourA;
    colorB = presentation.colourB;

    createNameImage(presentation.title);

    selectionClient = std::make_unique<EnvelopeMeshSelectionClient>(*this, *e2Interactor, *repo);
    meshSelector = std::make_unique<MeshSelector<EnvelopeMesh>>(repo, selectionClient.get(), "envelope", "env", true, false, false, false);

    EnvelopeInter2D* e2 = e2Interactor;

    juce::Component* tempEnv[] 	= { &e2->volumeIcon, &e2->scratchIcon, &e2->pitchIcon, 	&e2->wavePitchIcon  };
    juce::Component* tempLoop[] 	= { &e2->loopIcon, 	 &e2->sustainIcon };

    int envSize = numElementsInArray(tempEnv);

    CalloutUtils::addRetractableCallout(envSelectCO, envSelectPO, repo, 2, 4, tempEnv, envSize, &controls, false);
    CalloutUtils::addRetractableCallout(loopCO, loopPO, repo, 4, 3, tempLoop, numElementsInArray(tempLoop), &controls, false);

    controls.addAndMakeVisible(&e2->configIcon);
    controls.init();

    envSelectCO->addMouseListener(&scrollListener, true);
    setSelectorVisibility(false, false);
}

void Envelope2D::ScrollListener::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    float yInc = wheel.deltaY;

    if (panel->envSelectCO->isParentOf(e.eventComponent)) {
        int env = panel->getSetting(CurrentEnvGroup);

        int meshes[] = {
            LayerGroups::GroupVolume, LayerGroups::GroupScratch,
            LayerGroups::GroupPitch, LayerGroups::GroupWavePitch
        };

        if (yInc > 0) {
            for (int i = 1; i < numElementsInArray(meshes); ++i) {
                if (env == meshes[i]) {
                    panel->e2Interactor->switchedEnvelope(meshes[i - 1], true);
                    break;
                }
            }
        } else if (yInc < 0) {
            for (int i = 0; i < numElementsInArray(meshes) - 1; ++i) {
                if (env == meshes[i]) {
                    if (meshes[i + 1] == LayerGroups::GroupWavePitch && !panel->e2Interactor->wavePitchIcon.
                        isApplicable())
                        break;

                    panel->e2Interactor->switchedEnvelope(meshes[i + 1], true);
                    break;
                }
            }
        }
    }
}

void Envelope2D::drawBackground(bool fill) {
    Panel::drawBackground();

    if (const auto tint = EnvelopeCurvePresentation::background(getViewportBounds(), zoomPanel->rect)) {
        gfx->setCurrentColour(tint->colour);
        gfx->fillRect(tint->x1, tint->y1, tint->x2, tint->y2, false);
    }
}

void Envelope2D::updateBackground(bool verticalOnly) {
    int currentEnv = getSetting(CurrentEnvGroup);
    MeshLibrary::EnvProps* props = getObj(MeshLibrary).getCurrentEnvProps(currentEnv);

    if (props == nullptr) {
        return;
    }

    const auto grid = EnvelopeCurvePresentation::horizontalGrid(props->logarithmic);
    Panel::updateBackground(grid.has_value());
    if (grid) {
        ViewportGeometry::setHorizontalGrid(
                { vertMajorLines, vertMinorLines, horzMajorLines, horzMinorLines }, *grid);
    }

    repaint();
}

void Envelope2D::drawRatioLines() {
}

void Envelope2D::panelResized() {
    Panel::panelResized();
}

void Envelope2D::dimensionsChanged() {
}

void Envelope2D::drawCurvesAndSurfaces() {
    const auto publication = e2Interactor->getGraphicSource().preparedCurrent({});
    using Status = EnvelopeGraphicSource::Status;
    if (publication.status == Status::MissingMesh || publication.status == Status::GuidesUnavailable
            || publication.status == Status::InvalidGroup) {
        return;
    }
    if (!publication.envelope) {
        Panel2D::drawCurvesAndSurfaces();
        return;
    }

    const auto waveX = publication.snapshot.waveX();
    const auto waveY = publication.snapshot.waveY();
    const auto section = EnvelopeCurvePresentation::sourceSection(waveX.size(), publication.snapshot.zeroIndex());
    if (section.size == 0 || publication.snapshot.intercepts().empty()) {
        return;
    }

    const auto colours = EnvelopeCurvePresentation::colours(
            { publication.loopStart, publication.sustain }, publication.end, publication.active, colorB.alpha());
    prepareBuffers(section.size, section.size);
    xy.copyFrom(waveX.offset(section.start), waveY.offset(section.start));
    auto alpha = cBuffer.withSize(section.size);
    CurvePresentation::prepareAlpha(xy.y, alpha, colours.initialColour.alpha());
    applyScale(xy);

    const auto scaledColours = CurvePresentation::scaleSegments(colours, getViewportBounds(), zoomPanel->rect);
    const auto product = CurvePresentation::segmentedCurve(
            xy, alpha, sy(publication.bipolar ? 0.5f : 0.f), publication.bipolar, scaledColours);
    gfx->setCurrentLineWidth(curveLineWidth());
    gfx->fillAndOutlineColoured(product.positions, product.baseY, product.baseAlpha, true, true);
    gfx->setCurrentLineWidth(1.f);
}

void Envelope2D::componentChanged() {
    Panel::componentChanged();
}

void Envelope2D::drawMouseHint() {
    drawVerticalLine();
}

void Envelope2D::getLoopPoints(float& loopStart, float& sustain) {
    const auto publication = e2Interactor->getGraphicSource().preparedCurrent({});
    loopStart = publication.loopStart;
    sustain = publication.sustain;
}

void Envelope2D::zoomAndRepaint() {
    contractToRange(true);
    zoomPanel->panelZoomChanged(false);
    repaint();
}

void Envelope2D::setSelectorVisibility(bool isVisible, bool doRepaint) {
    controls.setSelectorVisibility(isVisible, doRepaint);
}


Envelope2D::Controls::Controls(SingletonRepo* repo, Envelope2D* panel) :
        SingletonAccessor(repo, "Envelope2DControls")
    ,	panel				(panel)
    ,	showLayerSelector	(false)
{
}

void Envelope2D::Controls::paintOverChildren(Graphics& g) {
    Image pullout = getObj(MiscGraphics).getIcon(7, 6);
    Component& icon = getObj(EnvelopeInter2D).configIcon;

    g.drawImageAt(pullout, icon.getX(), icon.getY());
}

void Envelope2D::Controls::setSelectorVisibility(bool isVisible, bool doRepaint) {
    showLayerSelector = isVisible;
    EnvelopeInter2D* e2 = panel->e2Interactor;

    if (isVisible) {
        addAndMakeVisible(&e2->addRemover);
        addAndMakeVisible(&e2->layerSelector);
    } else {
        removeChildComponent(&e2->addRemover);
        removeChildComponent(&e2->layerSelector);
    }

    resized();

    if (doRepaint) {
        repaint();
    }
}

void Envelope2D::Controls::destroy() {
    removeChildComponent(&panel->e2Interactor->addRemover);
    removeChildComponent(&panel->e2Interactor->layerSelector);
    removeChildComponent(panel->meshSelector.get());
}

void Envelope2D::Controls::init() {
    EnvelopeInter2D* e2 = panel->e2Interactor;

    addAndMakeVisible(panel->meshSelector.get());
    addAndMakeVisible(e2->getEnableButton());
}

void Envelope2D::Controls::paint(Graphics& g) {
    getObj(CycleGraphicsUtils).fillBlackground(this, g);

    auto& e2 = *panel->e2Interactor;
    const auto frame = EnvelopeControlsPresentation::frame(getWidth(), getHeight(), showLayerSelector,
            { panel->envSelectCO->getExpandedSize(), panel->loopCO->getExpandedSize(),
              e2.addRemover.getExpandedSize(), e2.layerSelector.getExpandedSize() });
    for (const auto& outline : frame.outlines) {
        if (outline.bounds.isEmpty()) {
            continue;
        }
        Path strokePath;
        strokePath.addRoundedRectangle(outline.bounds, outline.cornerRadius);
        g.setColour(outline.ink);
        g.strokePath(strokePath, PathStrokeType(outline.thickness));
    }
}

void Envelope2D::Controls::resized() {
    auto& e2 = *panel->e2Interactor;
    const auto frame = EnvelopeControlsPresentation::frame(getWidth(), getHeight(), showLayerSelector,
            { panel->envSelectCO->getExpandedSize(), panel->loopCO->getExpandedSize(),
              e2.addRemover.getExpandedSize(), e2.layerSelector.getExpandedSize() });
    e2.getEnableButton()->setBounds(frame.enable);
    panel->envSelectCO->setBounds(frame.groupSelector);
    panel->loopCO->setBounds(frame.loopSelector);
    if (showLayerSelector) {
        e2.addRemover.setBounds(frame.addRemove);
        e2.layerSelector.setBounds(frame.layerSelector);
    }
    panel->meshSelector->setBounds(frame.meshChooser);
    e2.configIcon.setBounds(frame.configuration);
}


void Envelope2D::createScales() {
    info("creating scales for " << panelName << "\n");

    const int currentGroup = getSetting(CurrentEnvGroup);
    const auto* props = getObj(MeshLibrary).getCurrentEnvProps(currentGroup);

    if (props == nullptr) {
        return;
    }

    std::vector<Rectangle<float>> newScales;

    const int fontScale = getSetting(PointSizeScale);
    auto& graphics = getObj(MiscGraphics);
    const auto& font = *graphics.getAppropriateFont(fontScale);
    const auto textStyle = EnvelopeCurvePresentation::durationStyle(fontScale);
    int position = 0;
    int beats = 4;

  #if PLUGIN_MODE
    AudioPlayHead::CurrentPositionInfo info = getObj(PluginProcessor).getCurrentPosition();
    beats = info.timeSigNumerator;
  #endif

    const float lengthSecs = EnvelopeCurvePresentation::durationSeconds(
            getObj(SynthAudioSource).getVoiceLengthSeconds(), props->tempoSync,
            props->scale, props->getEffectiveScale(), beats);

    scalesImage = Image(Image::ARGB, 256 * textTextureScale, 16 * textTextureScale, true);
    Graphics g(scalesImage);
    g.addTransform(AffineTransform::scale(float(textTextureScale)));
    g.setFont(font);

    for (float vertMajorLine : vertMajorLines) {
        const String text = EnvelopeCurvePresentation::durationText(vertMajorLine * lengthSecs);
        const int width = Util::getStringWidth(font, text);

        MiscGraphics::drawShadowedText(g, text, position, int(font.getHeight()), font, textStyle.brightness);
        newScales.emplace_back(float(position), 0.f, float(width), font.getHeight());

        position += width + 2;
    }

    ScopedLock sl(renderLock);
    scales = newScales;
}

void Envelope2D::drawScales() {
    gfx->setCurrentColour(Color(1));
    const int fontScale = getSetting(PointSizeScale);
    for (int i = 0; i < int(scales.size()); ++i) {
        const auto& rect = scales[i];
        const auto position = EnvelopeCurvePresentation::durationPosition(
                vertMajorLines[i], getViewportBounds(), zoomPanel->rect, fontScale);
        scalesTex->rect = Rectangle<float>(position.x, position.y, rect.getWidth(), rect.getHeight());
        gfx->drawSubTexture(scalesTex, rect);
    }
}

void Envelope2D::postCurveDraw() {
    const auto cursor = PlaybackPresentation::projectEnvelopeCursor(
            PlaybackPresentation::envelopeCursor(getObj(PlaybackPanel).getEnvelopePos()),
            getViewportBounds(), zoomPanel->rect);
    gfx->setCurrentLineWidth(cursor.lineWidth);
    gfx->setCurrentColour(cursor.brightness, cursor.brightness, cursor.brightness);
    gfx->setOpacity(cursor.opacity);
    gfx->drawLine(cursor.first.x, cursor.first.y, cursor.second.x, cursor.second.y, false);
}

juce::Component* Envelope2D::getComponent(int which) {
    switch (which) {
        case CycleTour::TargVol: 		return &e2Interactor->volumeIcon;
        case CycleTour::TargScratch:	return &e2Interactor->scratchIcon;
        case CycleTour::TargPitch:		return &e2Interactor->pitchIcon;
        case CycleTour::TargWavPitch:	return &e2Interactor->wavePitchIcon;
        case CycleTour::TargScratchLyr:	return &e2Interactor->layerSelector;
        case CycleTour::TargSustLoop:	return loopCO.get();
        default: break;
    }

    return nullptr;
}

// EnvRasterizer::LayerProps& Envelope2D::getScratchProps(int index) {
//     int scratchEnv = index;
//
//     if (index < 0) {
//         scratchEnv = getObj(MeshLibrary).getCurrentIndex(LayerGroups::GroupScratch);
//     }
//
//     if (isPositiveAndBelow(scratchEnv, scratchProps.size()))
//         return scratchProps.getReference(scratchEnv);
//
//     return defaultProps;
// }
//
// void Envelope2D::removeScratchProps(int index) {
//     if (isPositiveAndBelow(index, scratchProps.size())) {
//         scratchProps.remove(index);
//
//         if (scratchProps.size() == 1) {
//             scratchProps.add(defaultProps);
//         }
//     }
// }

void Envelope2D::envelopesRestored() {
    // Model completion follows guide preparation; presentation never restores document state.
    e2Interactor->rebindRasterizersToCurrentMeshes();
    for (int groupId : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        auto* rast = e2Interactor->getRast(groupId);
        jassert(rast != nullptr);
        rast->performUpdate(Update);
    }
    e2Interactor->enablementsChanged();
    e2Interactor->switchedEnvelope(getSetting(CurrentEnvGroup), false, true);
}
