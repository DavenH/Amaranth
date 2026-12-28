#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <Design/Updating/Updater.h>

#include "VisualDspUpdater.h"
#include "../UI/VertexPanels/Spectrum3D.h"
#include "../UI/VertexPanels/Waveform3D.h"
#include "../Util/CycleEnums.h"

VisualDspUpdater::VisualDspUpdater(SingletonRepo* repo) :
        SingletonAccessor (repo, "VisualDspUpdater")
    ,   envProcessor      (*this, repo, VisualDsp::EnvStage)
    ,   fftProcessor      (*this, repo, VisualDsp::FFTStage)
    ,   fxProcessor       (*this, repo, VisualDsp::FXStage)
    ,   timeProcessor     (*this, repo, VisualDsp::TimeStage) {
}

void VisualDspUpdater::init() {
    processor = &getObj(VisualDsp);
    surface = &getObj(Waveform3D);
}

VisualDspUpdater::GraphicProcessor::GraphicProcessor(
        VisualDspUpdater& updater, SingletonRepo* repo, VisualDsp::StageType stage) :
        SingletonAccessor (repo, "GraphicProcessor")
    ,   updater           (updater)
    ,   stage             (stage) {
}

void VisualDspUpdater::GraphicProcessor::performUpdate(UpdateType updateType) {
    if (updateType == Update) {
        updater.prepareStage(stage);
    }
}

void VisualDspUpdater::prepareStage(VisualDsp::StageType stage) {
    ScopedLock lock(processor->getCalculationLock());

    const VisualDsp::Preparation preparation {
        surface->getWindowWidthPixels(),
        { timeProcessor.isDetailReduced(), envProcessor.isDetailReduced(),
          fftProcessor.isDetailReduced(), fxProcessor.isDetailReduced() }
    };
    processor->prepareStage(stage, preparation);

    getObj(Waveform3D).bakeTexturesNextRepaint();
    getObj(Spectrum3D).bakeTexturesNextRepaint();
    getObj(Waveform3D).repaint();
    getObj(Spectrum3D).repaint();
}

void VisualDspUpdater::surfaceResized() {
    stopTimer();
    startTimer(200);
}

void VisualDspUpdater::timerCallback() {
    int widthPixels = surface->getWindowWidthPixels();

    if (widthPixels == processor->getEnvelopeResolution()) {
        stopTimer();
    } else {
        getObj(Updater).update(UpdateSources::SourceMorph);
    }
}
