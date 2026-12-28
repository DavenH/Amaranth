#include "Panel2D.h"

#include <Definitions.h>
#include <memory>
#include <optional>

#include "OpenGLPanel.h"
#include "Panel3D.h"
#include "Texture.h"
#include "../../App/MeshLibrary.h"
#include "../../App/SingletonRepo.h"
#include "../../Array/Buffer.h"
#include "../../Curve/Curve.h"
#include "../../Curve/Mesh/Intercept.h"
#include "../../Curve/Mesh/PathRepo.h"
#include "../../Obj/ColorPoint.h"
#include "../../Obj/CurveLine.h"
#include "../../Inter/Interactor.h"
#include "../../Inter/Mesh2DSelection.h"
#include "../../Util/Geometry.h"
#include "../../UI/Layout/BoundWrapper.h"
#include "../Presentation/CurveGuideTagPresentation.h"
#include "../Presentation/CurvePresentation.h"

using std::ostream;

namespace {

PanelRenderer* getRenderer(Panel2D* panel) {
    return panel->getPanelRenderer();
}

bool shouldLogCurveDraw(const String& panelName) {
    return panelName == "WaveshaperUI"
        || panelName == "IrModellerUI"
        || panelName == "GuideCurvePanel";
}

}

Panel2D::Panel2D(SingletonRepo* repo,
                 const String& name,
                 bool curveIsBipolar,
                 bool haveVertZoom) :
        SingletonAccessor   (repo, name)
    ,   Panel               (repo, name)
    ,   curveIsBipolar      (curveIsBipolar)
    ,   haveVertZoom        (haveVertZoom)
    ,   cyclicLines         (false)
    ,   colorA              (0.6f, 0.6f, 0.6f)
    ,   colorB              (0.5f, 0.5f, 0.5f, 0.7f)
{
    alwaysDrawDepthLines = true;
}

Panel2D::~Panel2D() = default;

void Panel2D::init() {
    Panel::init();
    openGL    = std::make_unique<OpenGLPanel>(repo, this);
    wrapper   = std::make_unique<BoundWrapper>(openGL.get());
    zoomPanel = std::make_unique<ZoomPanel>(repo, ZoomContext(this, wrapper.get(), true, haveVertZoom));
    zoomPanel->panelComponentChanged(openGL.get());
    zoomPanel->addListener(this);

    openGL->init();
    openGL->attach();
}

void Panel2D::initWithExternalComponent(Component* hostComponent) {
    jassert(hostComponent != nullptr);

    Panel::init();
    setComponent(hostComponent);

    wrapper = std::make_unique<BoundWrapper>(hostComponent);
    zoomPanel = std::make_unique<ZoomPanel>(repo, ZoomContext(this, wrapper.get(), true, haveVertZoom));
    zoomPanel->panelComponentChanged(hostComponent);
    zoomPanel->addListener(this);
}

void Panel2D::contractToRange(bool includeX) {
    auto snapshot = interactor->rasterizerSnapshot();

    zoomPanel->contractToRange(snapshot.waveY());
}

void Panel2D::drawCurvesAndSurfaces() {
    if (!shouldDrawCurve()) {
        return;
    }

    const bool shouldLog = false; // shouldLogCurveDraw(panelName);
    Range<float> xLimit  = interactor->vertexLimits[interactor->dims.x];
    bool reduceAlpha     = !isMeshEnabled();
    Color colourA        = colorA.withAlpha(reduceAlpha ? 0.55f : 1.f);
    Color colourB        = colorB.withAlpha(reduceAlpha ? 0.55f : 1.f);
    auto snapshot = interactor->rasterizerSnapshot();

    Buffer<float> a;

    {
        Buffer<float> waveY;
        Buffer<float> waveX;

        waveX = snapshot.waveX();
        waveY = snapshot.waveY();

        const auto section = CurvePresentation::sourceSection(
                waveX, xLimit, snapshot.zeroIndex(), snapshot.oneIndex());

        if (section.size == 0) {
            if (shouldLog) {
                DBG(panelName + "::drawCurvesAndSurfaces skip waveX=" + String(waveX.size())
                    + " waveY=" + String(waveY.size())
                    + " zeroIndex=" + String(snapshot.zeroIndex())
                    + " oneIndex=" + String(snapshot.oneIndex()));
            }
            return;
        }

        waveX = waveX.section(section.start, section.size);
        waveY = waveY.section(section.start, section.size);

        if (shouldLog) {
            DBG(panelName + "::drawCurvesAndSurfaces raw section istart=" + String(section.start)
                + " iend=" + String(section.start + section.size)
                + " size=" + String(waveX.size())
                + " xLimit=[" + String(xLimit.getStart()) + "," + String(xLimit.getEnd()) + "]"
                + " extendsX=" + String((int) (xLimit.getLength() > 1.f))
                + " enabled=" + String((int) isMeshEnabled()));
        }

        int size = waveX.size();
        prepareBuffers(size, size);

        xy.copyFrom(waveX, waveY);
        a = cBuffer.withSize(size);
    }

    prepareAlpha    (xy.y, a, colourA.alpha());
    applyScaleX     (xy.x);
    applyScaleY     (xy.y);

    if (shouldLog && xy.size() > 0) {
        float minX = xy.x[0];
        float maxX = xy.x[0];
        float minY = xy.y[0];
        float maxY = xy.y[0];

        for (int i = 1; i < xy.size(); ++i) {
            minX = jmin(minX, xy.x[i]);
            maxX = jmax(maxX, xy.x[i]);
            minY = jmin(minY, xy.y[i]);
            maxY = jmax(maxY, xy.y[i]);
        }

        DBG(panelName + "::drawCurvesAndSurfaces scaled size=" + String(xy.size())
            + " screenX=[" + String(minX) + "," + String(maxX) + "]"
            + " screenY=[" + String(minY) + "," + String(maxY) + "]"
            + " panel=[" + String(getWidth()) + "x" + String(getHeight()) + "]");
    }

    drawCurvesFrom(xy, a, colourA, colourB);
}

void Panel2D::drawCurvesFrom(BufferXY& xy, Buffer<float> alpha,
                             const Color& colourA, const Color& colourB) {
    const auto product = CurvePresentation::colouredCurve(
            xy, alpha, getWidth(), sy(curveIsBipolar ? 0.5f : 0.f), curveIsBipolar, colourA, colourB);

    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentLineWidth(curveLineWidth());
    renderer->fillAndOutlineColoured(product.positions, product.baseY, product.baseAlpha, true, true);
    renderer->setCurrentLineWidth(1.f);
}

float Panel2D::curveLineWidth() const {
    return CurvePresentation::outlineWidth(interactor->mouseFlag(WithinReshapeThresh));
}

void Panel2D::drawInterceptLines() {
    {
        auto snapshot = interactor->rasterizerSnapshot();
        const vector<Intercept>& intercepts = snapshot.intercepts();

        if(intercepts.empty()) {
            return;
        }

        PointOverlayPresentation::interceptLine(pointPositions, intercepts, cyclicLines);
    }
    auto points = pointPositions.buffers();
    const PointOverlayPresentation::Style style;
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentLineWidth(style.lineWidth);
    renderer->setCurrentColour(style.line);
    renderer->enableSmoothing();
    renderer->drawLineStrip(points, true);
}

void Panel2D::highlightCurrentIntercept() {
    std::optional<Vertex2> point;
    {
        auto snapshot = interactor->rasterizerSnapshot();
        ScopedLock sl(interactor->getLock());
        point = PointOverlayPresentation::currentPoint(
                snapshot.intercepts(), interactor->depthVerts, interactor->state.currentIcpt,
                interactor->state.currentFreeVert, interactor->dims.numHidden() > 0);
    }
    if (point) {
        drawVertexHighlight(*point);
    }
}

void Panel2D::drawVertexHighlight(const Vertex2& point) {
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(PointOverlayPresentation::Style().highlight);
    renderer->drawPoint(vertexHighlightRadius, point, true);
}

ostream& operator<<(ostream& stream, const Vertex* vert) {
    stream << "vertex: " << vert->values[0] << ", "
           << vert->values[1] << ", " << vert->values[2] << ", "
           << vert->values[3] << ", " << vert->values[4];

    return stream;
}

void Panel2D::prepareAlpha(const Buffer<float>& y, Buffer<float> alpha, float baseAlpha) {
    CurvePresentation::prepareAlpha(y, alpha, baseAlpha);
}

void Panel2D::drawDepthLinesAndVerts() {
    auto snapshot = interactor->rasterizerSnapshot();
    if (snapshot.colorPoints().empty()) {
        return;
    }
    const auto points = snapshot.colorPoints();
    const auto admission = interactor->meshElementAdmission(snapshot);
    const int scratchChannel = getLayerScratchChannel();
    const bool haveSpeed = isScratchApplicable() && getObj(MeshLibrary).isScratchChannelActive(scratchChannel);
    DepthLinePresentation::Visibility visibility;
    for (int dimension = Vertex::Time; dimension <= Vertex::Blue; ++dimension) {
        visibility.lines[static_cast<std::size_t>(dimension)] = shouldDrawDepthLine(dimension);
        visibility.points[static_cast<std::size_t>(dimension)] = shouldDrawDepthPoint(dimension);
    }
    DepthLinePresentation::Prepared prepared;
    {
        LinePathPreparation::Resources resources;
        resources.guide = [this](int channel) { return getLineGuideTable(channel); };
        std::optional<ScopedLock> pathLock;
        if (haveSpeed && speedApplicable) {
            auto& paths = getObj(PathRepo);
            pathLock.emplace(paths.getLock());
            resources.scratchPanel = paths.getScratchContext(scratchChannel).panelBuffer;
        }
        prepared = depthLineBuilder.prepare(points, linePathContext(), resources, haveSpeed, visibility, admission.cube);
    }
    auto frame = DepthLinePresentation::project(prepared, getViewportBounds(), zoomPanel->rect, vertexWhiteRadius);
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentLineWidth(frame.lineWidth);
    for (auto& stroke : frame.strokes) {
        const auto& positions = stroke.positions;
        if (stroke.primitive == DepthLinePresentation::Primitive::Gradient) {
            renderer->drawLine(positions.x[0], positions.y[0], positions.x[1], positions.y[1],
                               stroke.firstColour, stroke.lastColour);
        } else {
            renderer->setCurrentColour(stroke.firstColour);
            if (stroke.primitive == DepthLinePresentation::Primitive::Line) {
                renderer->drawLine(positions.x[0], positions.y[0], positions.x[1], positions.y[1], false);
            } else {
                auto buffers = stroke.positions.buffers();
                renderer->drawLineStrip(buffers, false);
            }
        }
    }
    for (const auto& point : frame.points) {
        renderer->setCurrentColour(point.colour);
        renderer->drawPoint(frame.pointDiameter, point.position, false);
    }
}

void Panel2D::drawGuideCurveTags() {
    const auto snapshot = interactor->rasterizerSnapshot();
    const auto admission = interactor->meshElementAdmission(snapshot);
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(Color(1));
    if (guideCurveTags.empty()) {
        return;
    }
    const auto prepared = CurveGuideTagPresentation::prepare(snapshot.curves(), admission.cube);
    const auto frame = CurveGuideTagPresentation::project(prepared, getViewportBounds(), zoomPanel->rect, guideCurveTags);
    for (const auto& tag : frame.tags) {
        guideCurveTex->rect = tag.bounds;
        renderer->setCurrentColour(tag.colour);
        renderer->drawCachedTexture(guideCurveTex, tag.source);
    }
}

bool Panel2D::isMeshEnabled() {
    return interactor->isCurrentMeshActive();
}

void Panel2D::zoomUpdated(int updateSource) {
    if (updateSource == interactor->getUpdateSource()) {
        updateBackground(false);
        repaint();
    } else {
        Interactor* opposite = interactor->getOppositeInteractor();

        if (opposite != nullptr) {
            if (updateSource == opposite->getUpdateSource()) {
                auto* panel3D = dynamic_cast<Panel3D*>(opposite->panel.get());

                if (panel3D != nullptr) {
                    ZoomRect& rectSrc = panel3D->getZoomPanel()->rect;
                    ZoomRect& rectDst = getZoomPanel()->rect;

                    rectDst.h = rectSrc.w;
                    rectDst.y = (1 - rectDst.h) - rectSrc.x;

                    panel3D->updateBackground(false);
                    panel3D->bakeTexturesNextRepaint();
                    panel3D->repaint();
                }
            }

            repaint();
        }
    }
}
