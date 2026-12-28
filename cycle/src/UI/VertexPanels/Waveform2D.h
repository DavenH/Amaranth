#pragma once

#include <Obj/Ref.h>
#include <UI/Panels/Panel2D.h>

#include "../Presentation/WaveformProcessedPresentation.h"
#include "../Presentation/WaveformWaterfallPresentation.h"

class SingletonRepo;
class PlaybackPanel;

class Waveform2D :
        public Panel2D {
public:
    explicit Waveform2D(SingletonRepo* repo);

    bool shouldDrawCurve() override;
    bool isScratchApplicable() override;
    int getLayerScratchChannel() override;
    void componentChanged() override;
    void drawBackground(bool fillBackground) override;
    void drawCurvesAndSurfaces() override;
    void drawMouseHint();
    void init() override;
    void postCurveDraw() override;
    void preDraw() override;

    void doZoomExtra(bool commandDown) override;

private:
    Ref<PlaybackPanel> position;
    WaveformProcessedPresentation::Builder processedBuilder;
    WaveformWaterfallPresentation::Builder waterfallBuilder;
    WaveformProcessedPresentation::Frame processedFrame;

    void prepareProcessedFrame();
    void fillCurveFromGrid();
    void drawHistory();
    void drawIfftCycle();
};
