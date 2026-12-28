#pragma once


#include <Obj/Ref.h>
#include <UI/Panels/Panel2D.h>


#include "../Presentation/Spectrum2DPresentation.h"

class Spectrum3D;
class Console;
class SpectrumInter2D;
class PlaybackPanel;

class Spectrum2D :
        public Panel2D {
public:
    void init() override;

    void preDraw() override;
    void drawBackground(bool fillBackground) override;
    void drawPartials();
    void drawThres();
    void drawHistory();
    void drawScales() override;
    void createScales() override;
    bool isScratchApplicable() override;
    int getLayerScratchChannel() override;

    explicit Spectrum2D(SingletonRepo* repo);
    ~Spectrum2D() override = default;

private:
    void refreshPresentation();
    void drawPresentation(const Spectrum2DPresentation::Drawing& drawing);
    void drawPresentationLine(const Spectrum2DPresentation::Line& line);

    Ref<PlaybackPanel> position;
    Ref<Spectrum3D> spectrum3D;
    Ref<SpectrumInter2D> f2Interactor;
    Ref<Console> console;
    Spectrum2DPresentation::Prepared prepared;
    Spectrum2DPresentation::State presentationState;
    Spectrum2DPresentation::ScaleAtlas scaleAtlas;
    Spectrum2DPresentation::Builder presentationBuilder;
    Spectrum2DPresentation::Frame presentationFrame;
};
