#include <cstdlib>
#include <optional>
#include <utility>

#include "Panel3D.h"
#include "Texture.h"
#include "ZoomPanel.h"
#include "OpenGLPanel3D.h"
#include "../../App/MeshLibrary.h"
#include "../../App/Settings.h"
#include "../../App/SingletonRepo.h"
#include "../../Curve/Mesh/PathRepo.h"
#include "../../Inter/Interactor3D.h"
#include "../../Inter/Mesh2DSelection.h"
#include "../../UI/Presentation/AxeOverlayPresentation.h"
#include "../../UI/Layout/BoundWrapper.h"
#include "../../Util/CommonEnums.h"
#include "../../Util/LogRegions.h"
#include "../../Util/ScopedFunction.h"

namespace {

PanelRenderer* getPanelRenderer(Panel3D* panel) {
    return panel->getPanelRenderer();
}

bool shouldDumpPanel3DDiagnostics() {
    static bool shouldDump = std::getenv("CYCLE_DUMP_3D_GRIDS") != nullptr;
    return shouldDump;
}

void drawSurfaceStroke(PanelRenderer& renderer, SurfaceOverlayPresentation::Stroke& stroke) {
    if (stroke.originalWorldLine) {
        const auto& points = *stroke.originalWorldLine;
        renderer.drawLine(points[0].x, points[0].y, points[1].x, points[1].y, true);
    } else if (stroke.primitive == SurfaceOverlayPresentation::Primitive::Line) {
        const auto& points = stroke.positions;
        renderer.drawLine(points.x[0], points.y[0], points.x[1], points.y[1], false);
    } else {
        auto points = stroke.positions.buffers();
        renderer.drawLineStrip(points, false);
    }
}

void paintSurfaceStroke(PanelRenderer& renderer, SurfaceOverlayPresentation::Stroke& stroke) {
    if (stroke.smoothingBefore == SurfaceOverlayPresentation::Smoothing::Enable) {
        renderer.enableSmoothing();
    } else if (stroke.smoothingBefore == SurfaceOverlayPresentation::Smoothing::Disable) {
        renderer.disableSmoothing();
    }
    if (stroke.widthBefore) {
        renderer.setCurrentLineWidth(*stroke.widthBefore);
    }
    if (stroke.setColourBefore) {
        renderer.setCurrentColour(stroke.colour);
    }
    drawSurfaceStroke(renderer, stroke);
    if (stroke.colourAfter) {
        renderer.setCurrentColour(*stroke.colourAfter);
    }
    if (stroke.widthAfter) {
        renderer.setCurrentLineWidth(*stroke.widthAfter);
    }
}

}

Panel3D::Panel3D(
    SingletonRepo* repo,
    const String& name,
    DataRetriever* retriever,
    int updateSource,
    bool isTransparent,
    bool haveHorzZoom
) :
        Panel               (repo, name, isTransparent)
    ,   SingletonAccessor   (repo, name)
    ,   haveLogarithmicY    (false)
    ,   haveHorzZoom        (haveHorzZoom)
    ,   updateSource        (updateSource)
    ,   volumeScale         (1.f)
    ,   volumeTrans         (0.5f)
    ,   dataRetriever       (retriever) {
}

Panel3D::~Panel3D() = default;

void Panel3D::setUseVertices(bool use) {
    jassert(use);
    juce::ignoreUnused(use);
}

void Panel3D::init() {
    Panel::init();

    openGL      = std::make_unique<OpenGLPanel3D>(repo, this, dataRetriever);
    wrapper     = std::make_unique<BoundWrapper>(openGL.get());
    zoomPanel   = std::make_unique<ZoomPanel>(repo, ZoomContext(this, wrapper.get(), haveHorzZoom, true));
    zoomPanel->panelComponentChanged(openGL.get());
    zoomPanel->addListener(this);
    openGL->init();

    drawLinesAfterFill = true;
}

void Panel3D::initWithExternalComponent(Component* hostComponent) {
    jassert(hostComponent != nullptr);

    Panel::init();
    setComponent(hostComponent);
    setUseVertices(true);

    wrapper     = std::make_unique<BoundWrapper>(hostComponent);
    zoomPanel   = std::make_unique<ZoomPanel>(repo, ZoomContext(this, wrapper.get(), haveHorzZoom, true));
    zoomPanel->panelComponentChanged(hostComponent);
    zoomPanel->addListener(this);

    drawLinesAfterFill = true;
}

void Panel3D::bakeTextures() {
    shouldBakeTextures = false;
    dirtyState.clear(PanelDirtyState::Flag::SurfaceCache);

    drawSurface();

    PanelRenderer* panelRenderer = ::getPanelRenderer(this);
    jassert(panelRenderer != nullptr);
    panelRenderer->finishSurfaceBake();
}

void Panel3D::drawDepthLinesAndVerts() {
    // just don't draw them
}

SurfaceOverlayPresentation::Prepared Panel3D::prepareSurfaceLines(
        const vector<SimpleIcpt>& pairs, const std::function<bool(VertCube*)>& cubeAdmitted) {
    const int scratchChannel = getLayerScratchChannel();
    const bool haveSpeed = isScratchApplicable() && getObj(MeshLibrary).isScratchChannelActive(scratchChannel);
    const SurfaceOverlayPresentation::Context context { linePathContext(), interceptLinePrimaryDimension() };
    SurfaceOverlayPresentation::Resources resources;
    resources.guide = [this](int channel) { return getLineGuideTable(channel); };
    resources.withScratch = [this](const SurfaceOverlayPresentation::ScratchWork& work) {
        auto& paths = getObj(PathRepo);
        std::optional<ScopedLock> pathLock;
        pathLock.emplace(paths.getLock());
        const auto scratch = paths.getScratchContext(getLayerScratchChannel()).panelBuffer;
        if (scratch.empty()) {
            pathLock.reset();
        }
        return work(scratch);
    };
    return overlayBuilder.prepareLines(pairs, context, resources, haveSpeed, cubeAdmitted);
}

Vertex2 Panel3D::displayIntercept(Vertex2 point) const {
    return isPrimaryAxisVertical() ? Vertex2(point.y, point.x) : point;
}

void Panel3D::drawInterceptLines() {
    auto* itr3D = dynamic_cast<Interactor3D*>(interactor.get());
    vector<SimpleIcpt> interceptPairs;
    Mesh2DSelection::Admission admission;
    {
        ScopedLock sl(itr3D->getLock());
        interceptPairs = itr3D->getInterceptPairs();
        admission = itr3D->meshElementAdmission();
    }
    if (interceptPairs.empty()) {
        return;
    }
    VertCube* currentCube = nullptr;
    if (Interactor* opposite = interactor->getOppositeInteractor()) {
        currentCube = opposite->state.currentCube;
    }
    const auto prepared = prepareSurfaceLines(interceptPairs, admission.cube);
    const auto currentPair = [&](std::size_t index) { return currentCube == interceptPairs[index].parent; };
    auto frame = SurfaceOverlayPresentation::projectLines(
            prepared, getViewportBounds(), zoomPanel->rect, currentPair, isPrimaryAxisVertical());
    if (frame.strokes.empty()) {
        return;
    }
    PanelRenderer* renderer = ::getPanelRenderer(this);
    jassert(renderer != nullptr);
    for (auto& stroke : frame.strokes) {
        paintSurfaceStroke(*renderer, stroke);
    }
}

void Panel3D::drawInterceptsAndHighlightClosest() {
    // it's a bigger circle, so do it first
    highlightCurrentIntercept();

    auto* itr3D = dynamic_cast<Interactor3D*>(interactor.get());

    vector<SimpleIcpt> interceptPairs;

    {
        ScopedLock sl(itr3D->getLock());
        interceptPairs = itr3D->getInterceptPairs();
    }

    if (interceptPairs.empty()) {
        return;
    }

    PointOverlayPresentation::copyIntercepts(pointPositions, interceptPairs);
    auto points = pointPositions.buffers();
    if (isPrimaryAxisVertical()) {
        std::swap(points.x, points.y);
    }
    drawOutlinedPoints(points);
}

void Panel3D::drawAxe() {
    const bool mouseOver = interactor->state.mouseFlags[PanelState::MouseOver];
    const auto line = AxeOverlayPresentation::preview(getSetting(Tool) == Tools::Axe, mouseOver,
            interactor->state.currentMouse, interactor->realValue(PencilRadius));
    if (!line) {
        return;
    }
    PanelRenderer* renderer = ::getPanelRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(line->colour);
    renderer->drawLine(line->start.x, line->start.y, line->end.x, line->end.y, true);
}

int Panel3D::interceptLinePrimaryDimension() {
    return getSetting(CurrentMorphAxis);
}

void Panel3D::dumpGridPngOnce(const vector<Column>& grid) {
    if (!shouldDumpPanel3DDiagnostics() || hasDumpedGridPng || grid.empty()) {
        return;
    }

    ++gridDumpDraws;

    int width = (int) grid.size();
    int height = 0;
    bool hasFiniteValue = false;
    float minValue = 1.e30f;
    float maxValue = -1.e30f;

    for (const Column& column: grid) {
        height = jmax(height, column.size());

        for (int row = 0; row < column.size(); ++row) {
            float value = column[row];

            if (value == value) {
                hasFiniteValue = true;
                minValue = jmin(minValue, value);
                maxValue = jmax(maxValue, value);
            }
        }
    }

    if (width <= 0 || height <= 0 || !hasFiniteValue) {
        return;
    }

    if (gridDumpDraws > gridDumpFrameCount) {
        return;
    }

    float maxAbsValue = jmax(maxValue, -minValue);
    float valueRange = maxValue - minValue;
    bool isNearZero = maxAbsValue < 1.e-9f && valueRange < 1.e-9f;
    if (isNearZero) {
        ++gridDumpZeroCount;
    }

    Image image(Image::RGB, width, height, true);
    Image::BitmapData bitmap(image, Image::BitmapData::writeOnly);
    float scale = maxValue > minValue ? 1.f / (maxValue - minValue) : 1.f;

    for (int col = 0; col < width; ++col) {
        const Column& column = grid[col];

        for (int row = 0; row < column.size(); ++row) {
            float value = column[row];
            int y = height - 1 - row;

            if (value != value) {
                bitmap.setPixelColour(col, y, Colours::magenta);
                continue;
            }

            float normalized = maxValue > minValue ? (value - minValue) * scale : value;
            uint8 level = (uint8) roundToInt(jlimit(0.f, 1.f, normalized) * 255.f);
            bitmap.setPixelColour(col, y, Colour(level, level, level));
        }
    }

    File file = File("/tmp").getChildFile(
        "cycle-grid-" + getName() + "-draw" + String(gridDumpDraws).paddedLeft('0', 3) + ".png");
    (void) file.deleteFile();

    std::unique_ptr<FileOutputStream> stream(file.createOutputStream());
    if (stream != nullptr) {
        PNGImageFormat png;
        bool wrote = png.writeImageToStream(image, *stream);

        if (wrote && gridDumpDraws >= gridDumpFrameCount) {
            File finalFile = File("/tmp").getChildFile("cycle-grid-" + getName() + ".png");
            (void) finalFile.deleteFile();
            (void) file.copyFileTo(finalFile);
            hasDumpedGridPng = true;
        }
    }

    DBG("Panel3D::dumpGridPngOnce"
        + String(" panel=") + getName()
        + " path=" + file.getFullPathName()
        + " width=" + String(width)
        + " height=" + String(height)
        + " draws=" + String(gridDumpDraws)
        + " zeroSkips=" + String(gridDumpZeroCount)
        + " min=" + String(minValue, 6)
        + " max=" + String(maxValue, 6)
        + " nearZero=" + String(isNearZero ? 1 : 0)
        + " wrote=" + String(hasDumpedGridPng ? 1 : 0));
}

void Panel3D::dumpSurfaceColumnPngOnce(int column, const ColumnSurfacePresentation::Strip& strip) {
    if (!shouldDumpPanel3DDiagnostics() || hasDumpedSurfaceColumnPng || surface.colours.empty()) {
        return;
    }

    const int stride = surface.colourStride;
    Image image(Image::RGB, 2, strip.rows + 1, true);
    Image::BitmapData bitmap(image, Image::BitmapData::writeOnly);
    Int8u* colorPtr = surface.colours.data() + strip.firstVertex * stride;

    for (int row = 0; row < strip.rows + 1; ++row) {
        int y = strip.rows - row;
        Colour left(colorPtr[0], colorPtr[1], colorPtr[2]);
        colorPtr += stride;

        Colour right(colorPtr[0], colorPtr[1], colorPtr[2]);
        colorPtr += stride;

        bitmap.setPixelColour(0, y, left);
        bitmap.setPixelColour(1, y, right);
    }

    File file = File("/tmp").getChildFile("cycle-surface-colours-" + getName() + ".png");
    (void) file.deleteFile();

    std::unique_ptr<FileOutputStream> stream(file.createOutputStream());
    if (stream != nullptr) {
        PNGImageFormat png;
        hasDumpedSurfaceColumnPng = png.writeImageToStream(image, *stream);
    }

    DBG("Panel3D::dumpSurfaceColumnPngOnce"
        + String(" panel=") + getName()
        + " path=" + file.getFullPathName()
        + " column=" + String(column)
        + " sizeY=" + String(strip.rows)
        + " stride=" + String(stride)
        + " wrote=" + String(hasDumpedSurfaceColumnPng ? 1 : 0));
}

void Panel3D::logGridNaNsOnce(const vector<Column>& grid) {
    if (hasLoggedGridNaN) {
        return;
    }

    for (int col = 0; col < (int) grid.size(); ++col) {
        const Column& column = grid[col];

        for (int row = 0; row < column.size(); ++row) {
            float value = column[row];

            if (value != value) {
                hasLoggedGridNaN = true;
                DBG("Panel3D::drawSurface grid contains NaN"
                    + String(" panel=") + getName()
                    + " col=" + String(col)
                    + " row=" + String(row)
                    + " cols=" + String((int) grid.size())
                    + " rows=" + String(column.size()));
                return;
            }
        }
    }
}

vector<Color>& Panel3D::getGradientColours() {
    return gradient.getColours();
}

void Panel3D::drawCurvesAndSurfaces() {
    PanelRenderer* panelRenderer = ::getPanelRenderer(this);
    jassert(panelRenderer != nullptr);

    if (usesCachedSurface()) {
        panelRenderer->drawSurfaceCache();
    } else {
        drawSurface();
    }
}

void Panel3D::paintSharedCanvasSurface(juce::Graphics& g, const juce::Rectangle<int>& bounds) const {
    if (openGL != nullptr && openGL->paintSharedCanvasSurface(g, bounds)) {
        return;
    }

    g.saveState();
    g.reduceClipRegion(bounds);

    juce::ColourGradient gradient(
        juce::Colour(22, 28, 36),
        bounds.getX(),
        (float) bounds.getBottom(),
        juce::Colour(54, 78, 108),
        (float) bounds.getRight(),
        (float) bounds.getY(),
        false
    );
    gradient.addColour(0.55, juce::Colour(116, 146, 171));

    g.setGradientFill(gradient);
    g.fillRect(bounds.reduced(1));

    g.setColour(juce::Colour::fromRGBA((juce::uint8) 255, (juce::uint8) 255, (juce::uint8) 255, (juce::uint8) 28));

    const int numVerticals = 9;
    for (int i = 1; i < numVerticals; ++i) {
        float x = bounds.getX() + bounds.getWidth() * (float) i / (float) numVerticals;
        g.drawVerticalLine((int) x, (float) bounds.getY(), (float) bounds.getBottom());
    }

    const int numHorizontals = 7;
    for (int i = 1; i < numHorizontals; ++i) {
        float y = bounds.getY() + bounds.getHeight() * (float) i / (float) numHorizontals;
        g.drawHorizontalLine((int) y, (float) bounds.getX(), (float) bounds.getRight());
    }

    g.setColour(juce::Colour::fromRGBA((juce::uint8) 255, (juce::uint8) 255, (juce::uint8) 255, (juce::uint8) 90));
    g.setFont(juce::Font(juce::FontOptions(13.f)));
    g.drawText(panelName, bounds.reduced(10, 8), juce::Justification::topLeft, false);

    g.restoreState();
}

bool Panel3D::paintSharedCanvasDebugOverlay(juce::Graphics& g, const juce::Rectangle<int>& bounds) const {
    if (openGL == nullptr || !openGL->paintSharedCanvasSurface(g, bounds)) {
        return false;
    }

    g.saveState();
    g.reduceClipRegion(bounds);
    g.setColour(juce::Colour::fromRGBA((juce::uint8) 120, (juce::uint8) 210, (juce::uint8) 255, (juce::uint8) 180));
    g.drawRect(bounds, 2);
    g.setColour(juce::Colour::fromRGBA((juce::uint8) 120, (juce::uint8) 210, (juce::uint8) 255, (juce::uint8) 220));
    g.setFont(juce::Font(juce::FontOptions(11.f)));
    auto labelBounds = bounds;
    g.drawText("snapshot", labelBounds.removeFromTop(18).reduced(6, 2), juce::Justification::centredRight, false);
    g.restoreState();
    return true;
}

const vector<Column>& Panel3D::getColumns() const {
    jassert(dataRetriever != nullptr);
    return dataRetriever->getColumns();
}

CriticalSection& Panel3D::getGridLock() {
    jassert(dataRetriever != nullptr);
    return dataRetriever->getGridLock();
}

void Panel3D::drawSurface() {
    if (!shouldDrawGrid()) {
        return;
    }

    const vector<Column>& grid = getColumns();

    if (grid.empty()) {
        return;
    }

    ScopedLock sl(getGridLock());
    logGridNaNsOnce(grid);
    dumpGridPngOnce(grid);

    if (drawScalarSurface(grid)) {
        return;
    }

    const bool uniformColumns = dataRetriever == nullptr || dataRetriever->hasUniformColumnSpacing();
    const ColumnSurfacePresentation::Style style {
        haveLogarithmicY, willAdjustSurfaceColumns(), isSurfaceDetailReduced(),
        volumeScale, volumeTrans, isTransparent ? 4 : 3,
        shouldStepSurfaceRows(), uniformColumns
    };
    const ColumnSurfacePresentation::Input input {
        grid, gradient.getPixels(), getViewportBounds(), zoomPanel->rect, style,
        [this](int key) { return getObj(LogRegions).getRegion(key); }
    };
    if (surfaceBuilder.build(input, surface) == ColumnSurfacePresentation::Status::Ready) {
        submitSurface();
    } else if (surface.status != ColumnSurfacePresentation::Status::Empty) {
        DBG("Panel3D::drawSurface unsupported column presentation: " + getName()
                + " status=" + String(int(surface.status)));
        jassertfalse;
    }
}

void Panel3D::submitSurface() {
    auto* renderer = ::getPanelRenderer(this);
    jassert(renderer != nullptr);
    ScopedFunction submission(renderer, &PanelRenderer::beginSurfaceGrid, &PanelRenderer::finishSurfaceGrid);
  #ifdef JUCE_DEBUG
    renderer->checkErrors();
  #endif
    int column = 1;
    for (const auto& strip : surface.strips) {
        const int count = strip.vertexCount();
        Buffer<Int8u> colours(surface.colours.data() + strip.firstVertex * surface.colourStride,
                count * surface.colourStride);
        Buffer<float> vertices(surface.vertices.data() + 2 * strip.firstVertex, 2 * count);
        dumpSurfaceColumnPngOnce(column++, strip);
        renderer->drawSurfaceColumn(colours, vertices, surface.colourStride, strip.rows);
      #ifdef JUCE_DEBUG
        renderer->checkErrors();
      #endif
    }
}

bool Panel3D::drawScalarSurface(const vector<Column>& grid) {
    ScalarSurfaceMaterial material;
    if (!getScalarSurfaceMaterial(material)) {
        return false;
    }

    for (const Column& column : grid) {
        if (column.size() != grid.front().size()) {
            return false;
        }
    }

    Buffer<float> values = dataRetriever->getScalarSurfaceArray();
    ScalarSurfaceRenderData data;
    data.values = values.get();
    data.valueCount = values.size();
    data.bounds = Rectangle<float>::leftTopRightBottom(
            sx(grid.front().x),
            sy(1.f),
            sx(grid.back().x),
            sy(0.f));
    data.material = material;
    data.revision = dataRetriever->getScalarSurfaceRevision();
    data.columns = int(grid.size());
    data.rows = grid.front().size();
    data.valueScale = volumeScale;
    data.valueOffset = volumeTrans;
    data.hasStableRevision = dataRetriever->hasStableScalarSurfaceRevision();
    if (!dataRetriever->hasUniformColumnSpacing()) {
        scalarColumnPositions.ensureSize(data.columns);
        auto positions = scalarColumnPositions.withSize(data.columns);
        for (int index = 0; index < data.columns; ++index) {
            positions[index] = grid[(size_t) index].x;
        }
        applyScaleX(positions);
        data.columnPositions = positions.get();
    }

    PanelRenderer* renderer = ::getPanelRenderer(this);
    jassert(renderer != nullptr);
    return renderer->drawScalarSurface(data);
}

void Panel3D::postVertsDraw() {
    drawAxe();
}

void Panel3D::highlightCurrentIntercept() {
    std::optional<Vertex2> point;
    {
        ScopedLock sl(interactor->getLock());
        auto* itr3D = dynamic_cast<Interactor3D*>(interactor.get());
        point = PointOverlayPresentation::currentPoint(
                itr3D->getInterceptPairs(), interactor->depthVerts,
                interactor->state.currentIcpt, interactor->state.currentFreeVert);
    }
    if (!point) {
        return;
    }
    PanelRenderer* renderer = ::getPanelRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(PointOverlayPresentation::Style().highlight);
    renderer->drawPoint(vertexHighlightRadius, displayIntercept(*point), true);
}

void Panel3D::doExtraResized() {
    shouldBakeTextures = true;
    dirtyState.mark(PanelDirtyState::Flag::SurfaceCache);
}

void Panel3D::freeResources() {
    surface = {};
    surfaceBuilder.clear();
    scalarColumnPositions.clear();
}

void Panel3D::drawGuideCurveTags() {
    vector<SimpleIcpt> interceptPairs;
    Mesh2DSelection::Admission admission;
    {
        ScopedLock sl(interactor->getLock());
        interceptPairs = interactor3D->getInterceptPairs();
        admission = interactor->meshElementAdmission();
    }
    const auto prepared = overlayBuilder.prepareTags(interceptPairs, admission.cube);
    const auto frame = SurfaceOverlayPresentation::projectTags(
            prepared, getViewportBounds(), zoomPanel->rect, guideCurveTags, isPrimaryAxisVertical());
    if (frame.tags.empty()) {
        return;
    }
    PanelRenderer* renderer = ::getPanelRenderer(this);
    jassert(renderer != nullptr);
    for (const auto& tag : frame.tags) {
        guideCurveTex->rect = tag.bounds;
        renderer->setCurrentColour(tag.colour);
        renderer->drawCachedTexture(guideCurveTex, tag.source);
    }
}

void Panel3D::zoomUpdated(int updateSource) {
    if (updateSource == interactor->getUpdateSource()) {
        updateBackground(false);
        bakeTexturesNextRepaint();
        repaint();
    } else {
        Interactor* opposite = interactor->getOppositeInteractor();
        if (opposite != nullptr) {
            if (updateSource == opposite->getUpdateSource()) {
                ZoomRect& rectSrc = opposite->panel->getZoomPanel()->rect;
                ZoomRect& rectDst = getZoomPanel()->rect;

                rectDst.h = rectSrc.w;
                rectDst.y = (1 - rectDst.h) - rectSrc.x;

                 opposite->panel->repaint();
            }

            updateBackground(false);
        }

        bakeTexturesNextRepaint();
        repaint();
    }
}

void Panel3D::dragStarted() {
    getObj(Updater).update(updateSource, ReduceDetail);
}

void Panel3D::dragEnded() {
    getObj(Updater).update(updateSource, RestoreDetail);
}
