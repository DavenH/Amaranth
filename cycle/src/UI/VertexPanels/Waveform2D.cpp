#include <iostream>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/PitchedSample.h>
#include <Inter/Interactor.h>
#include <UI/ColorGradient.h>
#include <UI/Panels/CommonGfx.h>
#include <UI/Panels/Panel2D.h>
#include <UI/Panels/ScopedGL.h>

#include "Spectrum3D.h"
#include "Waveform2D.h"

#include <Definitions.h>

#include "../Panels/Morphing/MorphPanel.h"
#include "../Presentation/WaveformPresentation.h"
#include "../VertexPanels/Waveform3D.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/Panels/PlaybackPanel.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

using namespace gl;

Waveform2D::Waveform2D(SingletonRepo* repo) :
        SingletonAccessor (repo, "Waveform2D")
    ,   Panel2D           (repo, "Waveform2D", true, true)
    ,   waterfallBuilder  (processedBuilder) {
    const auto style = WaveformPresentation::style();
    vertPadding = 0;
    curveIsBipolar = style.bipolar;
    guideCurveApplicable = style.guidePathsApplicable;
    speedApplicable = style.speedPathsApplicable;
    paddingLeft = 0;
    paddingRight = 0;
    cyclicLines = true;
    doesDrawMouseHint = true;
    backgroundTimeRelevant = style.grid.timeRelevant;

    colorA = style.colourA;
    colorB = style.colourB;

    createNameImage(style.title);
}

void Waveform2D::init() {
    Panel2D::init();

    position = &getObj(PlaybackPanel);
    setInteractor(&getObj(WaveformInter2D));
}

void Waveform2D::preDraw() {
    if (getSetting(Waterfall)) {
        drawHistory();
    }
}

void Waveform2D::drawCurvesAndSurfaces() {
    prepareProcessedFrame();
    fillCurveFromGrid();
    Panel2D::drawCurvesAndSurfaces();
    drawIfftCycle();
}

void Waveform2D::prepareProcessedFrame() {
    const auto& columns = getObj(VisualDsp).getTimeColumns();
    WaveformProcessedPresentation::State state;
    state.viewStage = getSetting(ViewStage);
    state.columnCount = columns.size();
    state.drawWave = getSetting(DrawWave) != 0;
    state.waterfall = getSetting(Waterfall) != 0;
    state.meshEnabled = isMeshEnabled();
    state.mouseOver = interactor->mouseFlag(MouseOver);
    if (!WaveformProcessedPresentation::shouldDrawOutline(state)) {
        processedFrame = {};
        return;
    }
    if (!state.waterfall && state.columnCount >= 2) {
        state.drawGrid = getObj(Waveform3D).shouldDrawGrid();
    }

    const auto selection = WaveformProcessedPresentation::select(position->getProgress(), columns.size());
    if (selection.first < 0) {
        processedFrame = {};
        return;
    }
    const auto prepared = processedBuilder.prepare(columns[selection.first], columns[selection.second], selection.portion);
    processedFrame = processedBuilder.project(prepared, state, getViewportBounds(), getZoomPanel()->getZoomRect());
}

void Waveform2D::drawBackground(bool fillBackground) {
    Panel::drawBackground();

    for (const auto& band : WaveformPresentation::amplitudeBands(getViewportBounds(), getZoomPanel()->getZoomRect())) {
        gfx->setCurrentColour(band.colour);
        gfx->fillRect(band.x1, band.y1, band.x2, band.y2, false);
    }
}

void Waveform2D::postCurveDraw() {
}

void Waveform2D::fillCurveFromGrid() {
    const auto& fill = processedFrame.fill;
    if (!fill.positions.empty()) {
        gfx->fillAndOutlineColoured(fill.positions, fill.baseY, fill.baseAlpha, true, true);
    }
}

void Waveform2D::drawIfftCycle() {
    if (processedFrame.outline.empty()) {
        return;
    }
    prepareAndCopy(processedFrame.outline);
    gfx->enableSmoothing();
    gfx->setCurrentColour(processedFrame.outlineColour);
    gfx->drawLineStrip(xy, true, false);
}

void Waveform2D::drawHistory() {
    auto& waveform3D = getObj(Waveform3D);
    const ScopedLock columnsLock(waveform3D.getGridLock());
    const auto prepared = waterfallBuilder.prepare(waveform3D.getColumns(), position->getProgress(),
            getObj(MorphPanel).getDepth(getSetting(CurrentMorphAxis)));
    const WaveformWaterfallPresentation::State state {
        getSetting(DrawWave) != 0, interactor->mouseFlag(MouseOver) };
    const auto frame = waterfallBuilder.project(prepared, state, getViewportBounds(), getZoomPanel()->getZoomRect());
    if (frame.traces.empty()) {
        return;
    }
    gfx->setCurrentLineWidth(frame.lineWidth);
    if (frame.smoothing) {
        gfx->enableSmoothing();
    }
    ScopedEnableClientState glState(GL_VERTEX_ARRAY);
    for (const auto& trace : frame.traces) {
        prepareAndCopy(trace.points);
        gfx->setCurrentColour(trace.colour);
        gfx->drawLineStrip(xy, false, false);
    }
}

void Waveform2D::drawMouseHint() {
    if (interactor->state.actionState != PanelState::BoxSelecting
        && !ModifierKeys::getCurrentModifiers().isCommandDown()
        && getSetting(Tool) == Tools::Selector) {
        // gfx->drawVerticalLine();
    }
}

bool Waveform2D::shouldDrawCurve() {
    return true; //getSetting(ViewStage) == ViewStages::PreProcessing;
//			interactor->mouseFlag(MouseOver) || ;
}

bool Waveform2D::isScratchApplicable() {
    return WaveformPresentation::scratchApplicable(getSetting(ViewStage));
}

int Waveform2D::getLayerScratchChannel() {
    return getObj(Waveform3D).getLayerScratchChannel();
}

void Waveform2D::componentChanged() {
    Panel::componentChanged();
    setPanelMouseCursor(MouseCursor::CrosshairCursor);
}

void Waveform2D::doZoomExtra(bool commandDown) {
    ignoreUnused(commandDown);
}
