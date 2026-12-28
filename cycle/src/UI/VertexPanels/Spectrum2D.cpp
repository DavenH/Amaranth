#include <type_traits>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <App/SpectrumGraphicSource.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/CommonGfx.h>
#include <UI/Panels/ScopedGL.h>
#include <UI/Panels/Texture.h>
#include <Util/LogRegions.h>
#include <Util/NumberUtils.h>
#include <Util/Util.h>

#include "Spectrum2D.h"
#include "Spectrum3D.h"
#include "../Presentation/SpectrumAuthoringPresentation.h"
#include "../Panels/Morphing/MorphPanel.h"
#include "../Panels/PlaybackPanel.h"
#include "../../Inter/SpectrumInter2D.h"
#include "../../UI/Panels/Console.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

using namespace gl;

Spectrum2D::Spectrum2D(SingletonRepo* repo) :
        SingletonAccessor (repo, "Spectrum2D")
    ,   Panel2D           (repo, "Spectrum2D", true, true) {
    const SpectrumAuthoringPresentation::Style style;
    cyclicLines = style.cyclicLines;
    alwaysDrawDepthLines = style.alwaysDrawDepthLines;
    guideCurveApplicable = style.guidePathsApplicable;
    speedApplicable = style.speedPathsApplicable;
}

void Spectrum2D::init() {
    Panel2D::init();

    position = &getObj(PlaybackPanel);
    spectrum3D = &getObj(Spectrum3D);
    f2Interactor = &getObj(SpectrumInter2D);
    console = &getObj(Console);
    setInteractor(f2Interactor);

    const auto recipe = Spectrum2DPresentation::viewport(getRealConstant(SpectralMargin));
    paddingLeft = recipe.paddingLeft;
    paddingRight = recipe.paddingRight;
    vertPadding = recipe.verticalPadding;
    zoomPanel->rect = recipe.initialZoom;
    zoomPanel->tendZoomToTop = recipe.zoomAnchors.top;
    zoomPanel->validateRect("Spectrum2D::init");
    createNameImage(recipe.title, false);
    createNameImage(Spectrum2DPresentation::phaseTitle, true);
}

void Spectrum2D::preDraw() {
    drawThres();
    drawPartials();
}

void Spectrum2D::refreshPresentation() {
    prepared.magnitude = getSetting(MagnitudeDrawMode) != 0;
    prepared.phaseScale = spectrum3D->getScaleFactor();
    prepared.amplitudeTension = getConstant(AmpTensionScale);
    prepared.frequencyLimits = interactor->vertexLimits[interactor->dims.x];
    presentationState.pointSizeScale = getSetting(PointSizeScale);
    prepared.currentMidiKey = getObj(MorphPanel).getCurrentMidiKey();
    presentationState.mouseOver = isMouseOver();
    {
        const ScopedLock lock(interactor->getLock());
        presentationState.closestHarmonic = f2Interactor->getClosestHarmonic();
    }
    prepared.column.clear();
    prepared.harmonicRamp.clear();
    prepared.selectedMidiKey = -1;
    {
        const ScopedLock lock(getObj(VisualDsp).getCalculationLock());
        const auto& columns = getObj(VisualDsp).getFreqColumns();
        const int index = SpectrumGraphicSource::displayedColumnIndex(position->getProgress(), columns.size());
        if (isPositiveAndBelow(index, int(columns.size()))) {
            const auto& column = columns[size_t(index)];
            prepared.selectedMidiKey = column.midiKey;
            const auto ramp = getObj(LogRegions).getRegion(column.midiKey < 0 ? prepared.currentMidiKey : column.midiKey);
            prepared.column.assign(column.get(), column.get() + jmin(column.size(), ramp.size()));
            prepared.harmonicRamp.assign(ramp.get(), ramp.get() + ramp.size());
        }
    }
    const ViewportGeometry::Bounds bounds { getWidth(), getHeight(), paddingLeft, paddingRight, vertPadding };
    presentationFrame = presentationBuilder.project(prepared, bounds, zoomPanel->rect, scaleAtlas, presentationState);
}

void Spectrum2D::drawPresentationLine(const Spectrum2DPresentation::Line& line) {
    gfx->drawLine(line.x1, line.y1, line.x2, line.y2, line.first, line.second);
}

void Spectrum2D::drawPresentation(const Spectrum2DPresentation::Drawing& drawing) {
    for (const auto& command : drawing) {
        std::visit([this](const auto& primitive) {
            using Primitive = std::decay_t<decltype(primitive)>;
            if constexpr (std::is_same_v<Primitive, Spectrum2DPresentation::Fill>) {
                gfx->fillRect(primitive.x1, primitive.y1, primitive.x2, primitive.y2, primitive.first, primitive.second);
            } else if constexpr (std::is_same_v<Primitive, Spectrum2DPresentation::Line>) {
                drawPresentationLine(primitive);
            } else {
                prepareBuffers(int(primitive.points.size()));
                for (int index = 0; index < int(primitive.points.size()); ++index) {
                    xy.x[index] = primitive.points[size_t(index)].x;
                    xy.y[index] = primitive.points[size_t(index)].y;
                }
                gfx->setCurrentColour(primitive.colour);
                gfx->drawLineStrip(xy, true, false);
            }
        }, command);
    }
}

void Spectrum2D::drawBackground(bool) {
    refreshPresentation();
    gfx->disableSmoothing();
    gfx->setCurrentLineWidth(1.f);
    drawPresentation(presentationFrame.background);
}

void Spectrum2D::drawPartials() {
    drawPresentation(presentationFrame.beforeTail);
    const auto& tail = presentationFrame.denseTail;
    gfx->fillAndOutlineColoured(tail.positions, tail.baseY, tail.baseAlpha, true, false);
    gfx->disableSmoothing();
    gfx->setCurrentLineWidth(1.f);
    for (const auto& line : presentationFrame.afterTail) {
        drawPresentationLine(line);
    }
}

void Spectrum2D::drawThres() {
    gfx->disableSmoothing();
    gfx->setCurrentLineWidth(1.f);
    drawPresentationLine(presentationFrame.threshold);
}

void Spectrum2D::drawHistory() {
    int midiKey = getObj(MorphPanel).getCurrentMidiKey();
    float width = getObj(MorphPanel).getDepth(getSetting(CurrentMorphAxis));
    float alphaA;
    float blueAlpha;

    Buffer<float> ramp = getObj(LogRegions).getRegion(midiKey);
    const vector<Column>& columns = getObj(VisualDsp).getFreqColumns();

    int size 			= columns.size();
    int historySize 	= width * size;
    int playbackIndex 	= int(position->getProgress() * size);
    int start 			= playbackIndex;
    int end 			= jmin(size - 1, playbackIndex + historySize);
    historySize 		= jmin(end - start, historySize);
    int decrement 		= jmax((int)1, historySize / 60);

    if(size == 0 || end == 0) {
        return;
    }

    // do in reverse due to transparency
    for (int col = end - 1; col > start + decrement; col -= decrement) {
        alphaA 		= (historySize - std::abs(playbackIndex - col)) / float(historySize);
        alphaA 		= alphaA * alphaA * 0.89f + 0.11f;
        blueAlpha 	= (historySize - 0.6f * std::abs(playbackIndex - col)) / float(historySize);
        blueAlpha 	= blueAlpha * blueAlpha * 0.89f + 0.11f;

        glColor4f(0.8f * alphaA, 0.9f * alphaA, blueAlpha, alphaA);

        ScopedElement gl(GL_LINE_STRIP);

        for(int i = 0; i < columns[col].size() - 1; ++i)
        {
            glVertex2f(sx(ramp[i]), sy(columns[col][i]));
            glVertex2f(sx(ramp[i + 1]), sy(columns[col][i]));
        }
    }

    gfx->checkErrors();
}

int Spectrum2D::getLayerScratchChannel() {
    return spectrum3D->getLayerScratchChannel();
}

bool Spectrum2D::isScratchApplicable() {
    return SpectrumAuthoringPresentation::scratchApplicable(getSetting(ViewStage));
}

void Spectrum2D::createScales() {
    prepared.amplitudeTension = getConstant(AmpTensionScale);
    presentationState.pointSizeScale = getSetting(PointSizeScale);
    prepared.currentMidiKey = getObj(MorphPanel).getCurrentMidiKey();
    prepared.currentHarmonicRamp.clear();
    if (prepared.currentMidiKey >= 0) {
        const auto ramp = getObj(LogRegions).getRegion(prepared.currentMidiKey);
        prepared.currentHarmonicRamp.assign(ramp.get(), ramp.get() + ramp.size());
    }
    auto& font = *getObj(MiscGraphics).getAppropriateFont(presentationState.pointSizeScale);
    scaleAtlas = Spectrum2DPresentation::scaleAtlas(prepared, presentationState, [&font](const String& text) {
        return Spectrum2DPresentation::TextExtent { Util::getStringWidth(font, text), font.getHeight() };
    });
    scalesImage = Image(Image::ARGB, Spectrum2DPresentation::scaleAtlasWidth * textTextureScale,
            Spectrum2DPresentation::scaleAtlasHeight * textTextureScale, true);
    Graphics g(scalesImage);
    g.addTransform(AffineTransform::scale(float(textTextureScale)));
    scales.clear();
    for (const auto& scale : scaleAtlas.scales) {
        MiscGraphics::drawShadowedText(g, scale.text, int(scale.inkBaseline.x), int(scale.inkBaseline.y),
                font, scaleAtlas.brightness);
        scales.push_back(scale.atlasBounds);
    }
}

void Spectrum2D::drawScales() {
    gfx->setCurrentColour(Color(1));
    for (const auto& label : presentationFrame.labels) {
        scalesTex->rect = label.bounds;
        gfx->drawSubTexture(scalesTex, label.atlasBounds);
    }
    gfx->checkErrors();
}
