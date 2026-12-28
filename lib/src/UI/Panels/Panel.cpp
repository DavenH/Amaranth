#include <utility>
#include "Panel.h"

#include <Definitions.h>
#include <App/AppConstants.h>

#include "CommonGfx.h"
#include "Texture.h"
#include "CursorHelper.h"
#include "../MiscGraphics.h"
#include "../Presentation/ViewportPresentation.h"
#include "../Presentation/SelectionOverlayPresentation.h"
#include "../Presentation/PencilPathPresentation.h"
#include "../../App/Settings.h"
#include "../../App/SingletonRepo.h"
#include "../../Binary/Images.h"
#include "../../Curve/Curve.h"
#include "../../Curve/GuideCurveProvider.h"
#include "../../Curve/Mesh/Intercept.h"
#include "../../Obj/Color.h"
#include "../../Obj/CurveLine.h"
#include "../../Inter/Interactor.h"
#include "../../Inter/Mesh2DSelection.h"
#include "../../Util/MicroTimer.h"
#include "../../Util/Util.h"

int panelCount = 0;

Panel::Panel(SingletonRepo* repo, const String& name, bool isTransparent) :
        SingletonAccessor       (repo, name)
    ,   isTransparent           (isTransparent)
    ,   alwaysDrawDepthLines    (false)
    ,   backgroundTempoSynced   (false)
    ,   backgroundTimeRelevant  (true)
    ,   guideCurveApplicable    (true)
    ,   doesDrawMouseHint       (false)
    ,   drawLinesAfterFill      (false)
    ,   pendingDeformUpdate       (true)
    ,   pendingContentImageUpdate (false)
    ,   pendingNameUpdate         (false)
    ,   pendingScaleUpdate        (false)
    ,   shouldBakeTextures      (true)
    ,   speedApplicable         (true)

    ,   numCornersOverlapped    (0)
    ,   vertPadding             (ViewportPresentation::defaultPanelPadding)
    ,   paddingLeft             (ViewportPresentation::defaultPanelPadding)
    ,   paddingRight            (ViewportPresentation::defaultPanelPadding)
    ,   maxWidth                (0)
    ,   lastFrameTime           (0)

    ,   minorBrightness         (0.085f)
    ,   majorBrightness         (0.14f)

    ,   bgPaddingLeft           (0.f)
    ,   bgPaddingRight          (0.f)
    ,   bgPaddingTop            (0.f)
    ,   bgPaddingBttm           (0.f)

    ,   interceptPointScale     (1.f)
    ,   vertexWhiteRadius       (2.f)
    ,   vertexSelectedRadius    (3.f)
    ,   vertexBlackRadius       (5.f)
    ,   vertexHighlightRadius   (7.f)

    ,   xBuffer                 (512)
    ,   yBuffer                 (512)
    ,   cBuffer                 (512)
    ,   bgLinesMemory           (2 * maxMajorSize + 2 * maxMinorSize + 1)

    ,   interactor              (nullptr)

    ,   nameTexA                (nullptr)
    ,   nameTexB                (nullptr)
    ,   guideCurveTex           (nullptr)
    ,   grabTex                 (nullptr)
    ,   scalesTex               (nullptr)
    ,   contentImageTex         (nullptr)

    ,   panelName               (name)
    ,   currentNameId           (NameTexture)
    ,   nameCornerPos           (-8, 5) {
    panelId        = panelCount++;
    grabImage      = PNGImageFormat::loadFrom(Images::grabtex_png, Images::grabtex_pngSize);

    vertMajorLines = bgLinesMemory.place(maxMajorSize);
    horzMajorLines = bgLinesMemory.place(maxMajorSize);
    horzMinorLines = bgLinesMemory.place(maxMinorSize);

    // Put the extra inclusive endpoint last: avoid overlap without shifting SIMD ramp alignment.
    vertMinorLines = bgLinesMemory.place(maxMinorSize + 1);
}

namespace {

PanelRenderer* getRenderer(Panel* panel) {
    return panel->getPanelRenderer();
}

bool shouldDrawPanelPass(const char* passName) {
    const char* ablation = std::getenv("CYCLE_PANEL_ABLATE");

    if (ablation == nullptr) {
        return true;
    }

    String flags(ablation);
    return ! flags.containsIgnoreCase("all")
        && ! flags.containsIgnoreCase(passName);
}

}

Panel::~Panel() {
    gfx = nullptr;
}

void Panel::setGraphicsHelper(CommonGfx* gfx) {
    this->gfx.reset(gfx);
}

void Panel::setComponent(Component* comp) {
    this->comp = comp;
    componentChanged();
    bindInteractorToComponent();
}

void Panel::setContentImage(Image image) {
    const ScopedLock lock(renderLock);
    contentImage = std::move(image);
    pendingContentImageUpdate = true;
    dirtyState.mark(PanelDirtyState::Flag::Resource);
}

void Panel::setInteractor(Interactor* itr) {
    interactor = itr;
    bindInteractorToComponent();
}

void Panel::setInteractorMouseListenerEnabled(bool enabled) {
    if (interactorMouseListenerEnabled == enabled) {
        return;
    }

    interactorMouseListenerEnabled = enabled;
    bindInteractorToComponent();
}

void Panel::repaint() {
    requestRepaint();
}

void Panel::requestRepaint(PanelDirtyState::Flag flag) {
    if (hostCallbacks.hasRepaintCallback()) {
        hostCallbacks.requestRepaint(this, flag);
        return;
    }

    if (comp != nullptr) {
        comp->repaint();
    }
}

void Panel::clear() {
    if (renderHelper != nullptr) {
        renderHelper->clear();
    }
}

void Panel::deactivateContext() {
    if (renderHelper != nullptr) {
        renderHelper->deactivate();
    }
}

void Panel::activateContext() {
    if (renderHelper != nullptr) {
        renderHelper->activate();
    }
}

bool Panel::isVisible() const {
    if (hasExplicitHostContext) {
        return hostContext.visible;
    }

    return comp != nullptr && comp->isVisible();
}

int Panel::getWidth() const {
    if (hasExplicitHostContext) {
        return roundToInt(hostContext.bounds.getWidth());
    }

    return comp != nullptr ? comp->getWidth() : 0;
}

int Panel::getHeight() const {
    if (hasExplicitHostContext) {
        return roundToInt(hostContext.bounds.getHeight());
    }

    return comp != nullptr ? comp->getHeight() : 0;
}

Rectangle<int> Panel::getBounds() const {
    if (hasExplicitHostContext) {
        return hostContext.bounds.getSmallestIntegerContainer();
    }

    return comp != nullptr ? comp->getBounds() : Rectangle<int>();
}

Rectangle<int> Panel::getLocalBounds() const {
    if (hasExplicitHostContext) {
        return Rectangle<int>(0, 0, getWidth(), getHeight());
    }

    return comp != nullptr ? comp->getLocalBounds() : Rectangle<int>();
}

bool Panel::isMouseOver() const {
    if (interactor != nullptr) {
        return interactor->state.mouseFlags[PanelState::MouseOver];
    }

    return comp != nullptr && comp->isMouseOver();
}

void Panel::bindInteractorToComponent() {
    if (interactor == nullptr || comp == nullptr) {
        return;
    }

    interactor->associateTo(this, interactorMouseListenerEnabled);
}

void Panel::render() {
    // should only be held on mesh deletions
    ScopedLock sl(renderLock);

    if (interactor == nullptr || getWidth() <= 0 || getHeight() <= 0 || !interactor->hasRasterizer()) {
        return;
    }

    if (panelRenderer != nullptr) {
        panelRenderer->beginPanelRender(createRenderContext());
    }

    handlePendingUpdates();

    PanelState& state = interactor->state;
    bool sharedCanvasBackground = usesSharedCanvasBackground();
    bool sharedCanvasSurface = usesSharedCanvasSurface();

    if (!sharedCanvasBackground && shouldDrawPanelPass("background")) {
        drawBackground();
    }

    if (shouldBakeTextures && usesCachedSurface() && !sharedCanvasSurface && shouldDrawPanelPass("baked-textures")) {
        bakeTextures();
    }

    const bool drawEditingOverlays = !hasExplicitHostContext || hostContext.editingOverlaysVisible;
    const bool drawVerts = drawEditingOverlays && PointOverlayPresentation::visible(
            getSetting(ViewVertsOnlyOnHover), mouseFlag(MouseOver));

    if (shouldDrawPanelPass("pre-draw")) {
        preDraw();
    }

    if(! drawLinesAfterFill && drawVerts && shouldDrawPanelPass("intercept-lines")) {
        drawInterceptLines();
    }

    if (shouldDrawPanelPass("curves")) {
        drawCurvesAndSurfaces();
    }

    if(drawLinesAfterFill && drawVerts && shouldDrawPanelPass("intercept-lines")) {
        drawInterceptLines();
    }

    if (shouldDrawPanelPass("outline")) {
        drawOutline();
    }

    if (shouldDrawPanelPass("post-curve")) {
        postCurveDraw();
    }

    if (drawEditingOverlays && (drawVerts || alwaysDrawDepthLines)
            && shouldDrawPanelPass("depth-lines")) {
        drawDepthLinesAndVerts();
    }

    if (drawVerts) {
        if (shouldDrawPanelPass("intercept-points")) {
            drawInterceptsAndHighlightClosest();
        }

        if (shouldDrawPanelPass("viewable-verts")) {
            drawViewableVerts();
        }

        if (shouldDrawPanelPass("selected-verts")) {
            highlightSelectedVerts();
        }
    }

    if (shouldDrawPanelPass("post-verts")) {
        postVertsDraw();
    }

    if (mouseFlag(MouseOver) && getSetting(DrawScales) && shouldDrawPanelPass("scales")) {
        PanelRenderer* renderer = getRenderer(this);
        jassert(renderer != nullptr);
        renderer->setCurrentColour(Color(1, 1, 1));
        renderer->drawTexture(currentNameId == NameTexture ? nameTexA : nameTexB);

        drawScales();
        drawGuideCurveTags();
    }

    if (mouseFlag(MouseOver) && shouldDrawPanelPass("final-selection")) {
        drawFinalSelection();
    }

    if (shouldDrawPanelPass("pencil")) {
        drawPencilPath();
    }

    if(actionIs(BoxSelecting) && shouldDrawPanelPass("selection-rect")) {
        drawSelectionRectangle();
    }

    if (panelRenderer != nullptr) {
        panelRenderer->endPanelRender();
      #ifdef JUCE_DEBUG
        panelRenderer->checkErrors();
      #endif
    }

    dirtyState.clear(PanelDirtyState::Flag::Layout);
    dirtyState.clear(PanelDirtyState::Flag::StaticVisual);
    dirtyState.clear(PanelDirtyState::Flag::Overlay);
    dirtyState.clear(PanelDirtyState::Flag::Full);
    hasExplicitHostContext = false;
}

void Panel::render(const PanelHostContext& context) {
    setHostContext(context);
    render();
}

void Panel::constrainZoom() {
    ViewportGeometry::constrainZoom(zoomPanel->rect);
}

void Panel::paintBackgroundGrid(juce::Graphics& graphics, float minorLevel, float majorLevel) const {
    juce::Graphics::ScopedSaveState saved(graphics);
    graphics.reduceClipRegion(getLocalBounds());
    const float top = jmin(sy(bgPaddingTop), sy(1.f - bgPaddingBttm));
    const float bottom = jmax(sy(bgPaddingTop), sy(1.f - bgPaddingBttm));
    const auto drawLines = [&](Buffer<float> vertical, Buffer<float> horizontal, float brightness) {
        graphics.setColour(juce::Colour::greyLevel(brightness));
        for (const float x : vertical) {
            graphics.drawVerticalLine(juce::roundToInt(sx(x)), top, bottom);
        }
        for (const float y : horizontal) {
            graphics.drawHorizontalLine(juce::roundToInt(sy(y)), sx(bgPaddingLeft), sx(1.f - bgPaddingRight));
        }
    };
    drawLines(vertMinorLines, horzMinorLines, minorLevel);
    drawLines(vertMajorLines, horzMajorLines, majorLevel);
}

void Panel::drawBackground(bool fillBackground) {
    drawBackground(getLocalBounds(), fillBackground);
}

void Panel::panelResized() {
    dirtyState.mark(PanelDirtyState::Flag::Layout);
    dirtyState.mark(PanelDirtyState::Flag::StaticVisual);

    if (interactor) {
        interactor->resizeFinalBoxSelection();
    }

    updateNameTexturePos();
    updateBackground();
    doExtraResized();
}

void Panel::updateNameTexturePos() {
    if (nameTexA == nullptr) {
        return;
    }

    bool fromBottom = nameCornerPos.getY() < 0;
    int wA = nameImage.getWidth() / textTextureScale;
    int hA = nameImage.getHeight() / textTextureScale;
    int wB = nameImageB.getWidth() > 0 ? nameImageB.getWidth() / textTextureScale : wA;
    int hB = nameImageB.getHeight() > 0 ? nameImageB.getHeight() / textTextureScale : hA;

    Rectangle<int> bounds = getLocalBounds();
    nameTexA->rect = (fromBottom ?  bounds.removeFromRight(wA).removeFromBottom(hA) :
                                    bounds.removeFromRight(wA).removeFromTop(hA)).toFloat();

    Point<float> offset = nameCornerPos;
    nameTexA->rect.translate(offset.getX(), offset.getY());

    bounds = getLocalBounds();
    nameTexB->rect = (fromBottom ?  bounds.removeFromRight(wB).removeFromBottom(hB) :
                                    bounds.removeFromRight(wB).removeFromTop(hB)).toFloat();
    nameTexB->rect.translate(offset.getX(), offset.getY());
}

void Panel::updateBackground(bool onlyVerticalBackground) {
    ScopedLock sl(renderLock);

    const ViewportGeometry::GridSpec spec {
        bgPaddingLeft, bgPaddingRight, bgPaddingTop, bgPaddingBttm, backgroundTimeRelevant
    };
    ViewportGeometry::updateGrid(
            getViewportBounds(), zoomPanel->rect, spec,
            { vertMajorLines, vertMinorLines, horzMajorLines, horzMinorLines },
            onlyVerticalBackground);

    pendingScaleUpdate = true;
    dirtyState.mark(PanelDirtyState::Flag::StaticVisual);
}

void Panel::applyScale(BufferXY& buff) {
    applyScaleX(buff.x);
    applyScaleY(buff.y);
}

void Panel::applyScaleX(Buffer<Float32> array) {
    ViewportGeometry::scaleX(array, getViewportBounds(), zoomPanel->rect);
}

void Panel::applyScaleY(Buffer<Float32> array) {
    ViewportGeometry::scaleY(array, getViewportBounds(), zoomPanel->rect);
}

void Panel::applyNoZoomScaleX(Buffer<Float32> array) {
    ViewportGeometry::scaleXNoZoom(array, getViewportBounds());
}

void Panel::drawViewableVerts() {
    if (interactor->depthVerts.empty()) {
        return;
    }

    {
        ScopedLock sl(interactor->getLock());
        PointOverlayPresentation::copyViewable(pointPositions, interactor->depthVerts);
    }
    auto points = pointPositions.buffers();
    drawOutlinedPoints(points);
}

void Panel::highlightSelectedVerts() {
    {
        ScopedLock sl(interactor->getLock());
        PointOverlayPresentation::copySelected(
                pointPositions, interactor->getSelected(), interactor->getSelectedMovingVerts(),
                interactor->dims, interactor->rasterizerWrapsVertices(),
                [this](const Vertex& vertex) { return shouldDrawSelectedVertex(vertex); });
    }
    if (pointPositions.empty()) {
        return;
    }
    auto points = pointPositions.buffers();
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(PointOverlayPresentation::Style().selected);
    renderer->drawPoints(vertexSelectedRadius, points, true);
}

void Panel::handlePendingUpdates() {
    if (Util::assignAndWereDifferent(pendingContentImageUpdate, false)
            && contentImageTex != nullptr) {
        contentImageTex->setImage(contentImage);

        PanelRenderer* renderer = getRenderer(this);
        jassert(renderer != nullptr);
        renderer->updateTexture(contentImageTex);
        dirtyState.clear(PanelDirtyState::Flag::Resource);
    }

    if (Util::assignAndWereDifferent(pendingScaleUpdate, false)) {
        createScales();
        scalesTex->setImage(scalesImage, textTextureScale);

        PanelRenderer* renderer = getRenderer(this);
        jassert(renderer != nullptr);
        renderer->updateTexture(scalesTex);
        dirtyState.clear(PanelDirtyState::Flag::StaticVisual);
    }

    if (Util::assignAndWereDifferent(pendingNameUpdate, false)) {
        nameTexA->setImage(nameImage, textTextureScale);
        nameTexB->setImage(nameImageB, textTextureScale);

        PanelRenderer* renderer = getRenderer(this);
        jassert(renderer != nullptr);
        renderer->updateTexture(nameTexA);
        renderer->updateTexture(nameTexB);
        updateNameTexturePos();
        dirtyState.clear(PanelDirtyState::Flag::StaticVisual);
    }

    if (Util::assignAndWereDifferent(pendingDeformUpdate, false)) {
        createGuideCurveTags();

        guideCurveTex->setImage(guideCurveImage, textTextureScale);

        PanelRenderer* renderer = getRenderer(this);
        jassert(renderer != nullptr);
        renderer->updateTexture(guideCurveTex);
        dirtyState.clear(PanelDirtyState::Flag::Resource);
    }
}

void Panel::drawInterceptsAndHighlightClosest() {
    auto snapshot = interactor->rasterizerSnapshot();
    const vector<Intercept>& intercepts = snapshot.intercepts();

    if (intercepts.empty() && interactor->depthVerts.empty()) {
        return;
    }

    // it's a bigger circle, so do it first
    highlightCurrentIntercept();
    PointOverlayPresentation::copyIntercepts(pointPositions, intercepts, interactor->dims.numHidden() > 0);
    auto points = pointPositions.buffers();
    drawOutlinedPoints(points);
}

void Panel::updateVertexSizes() {
    const auto sizes = PointOverlayPresentation::sizes(getSetting(PointSizeScale), interceptPointScale);
    vertexWhiteRadius = sizes.white;
    vertexSelectedRadius = sizes.selected;
    vertexBlackRadius = sizes.black;
    vertexHighlightRadius = sizes.highlight;
}

void Panel::vertexSizeChanged() {
    updateVertexSizes();
    triggerPendingScaleUpdate();
    triggerPendingDeformUpdate();
}

void Panel::setInterceptPointScale(float scale) {
    interceptPointScale = jmax(0.1f, scale);
    updateVertexSizes();
}

void Panel::drawScaledInterceptPoints(int size) {
    drawOutlinedPoints(xy);
}

void Panel::drawOutlinedPoints(BufferXY& points) {
    applyScale(points);
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    const PointOverlayPresentation::Style style;
    renderer->setCurrentColour(style.black);
    renderer->drawPoints(vertexBlackRadius, points, false);
    renderer->setCurrentColour(style.white);
    renderer->drawPoints(vertexWhiteRadius, points, false);
}

void Panel::drawPencilPath() {
    Vertex2 last;

    {
        ScopedLock sl(interactor->getLock());
        vector<Vertex2>& path = interactor->pencilPath;

        if(path.empty()) {
            return;
        }

        last = interactor->pencilPath.back();
        prepareAndCopy(path);
    }

    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    const auto tail = PencilPathPresentation::tail(last, interactor->state.currentMouse);
    renderer->setCurrentColour(tail.colour);
    renderer->drawLine(tail.x1, tail.y1, tail.x2, tail.y2, true);
    renderer->enableSmoothing();
    renderer->setCurrentColour(PencilPathPresentation::Style().body);
    renderer->drawLineStrip(xy, true);
}

void Panel::drawOutline() {
    const auto recipe = ViewportPresentation::outline(getViewportBounds());
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(recipe.maskColour);
    for (const auto& mask : recipe.masks) {
        renderer->fillRect(mask.x1, mask.y1, mask.x2, mask.y2, false);
    }
    if (recipe.border) {
        const auto& border = *recipe.border;
        renderer->disableSmoothing();
        renderer->setCurrentColour(border.colour);
        renderer->drawRect(border.x1, border.y1, border.x2, border.y2, true);
        renderer->enableSmoothing();
    }
}

void Panel::drawFinalSelection() {
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->drawFinalSelection();
}

void Panel::drawSelectionRectangle() {
    if (interactor == nullptr) {
        return;
    }
    const auto recipe = SelectionOverlayPresentation::marquee(interactor->selection.toFloat());
    const auto& fill = recipe.fill;
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->setCurrentColour(fill.colour);
    renderer->fillRect(fill.x1, fill.y1, fill.x2, fill.y2, false);
    renderer->disableSmoothing();
    renderer->setCurrentLineWidth(recipe.lineWidth);
    renderer->setCurrentColour(recipe.outline);
    renderer->drawRect(fill.x1, fill.y1, fill.x2, fill.y2, false);
    renderer->enableSmoothing();
}

void Panel::drawBackground(const Rectangle<int>& bounds, bool fillBackground) {
    PanelRenderer* renderer = getRenderer(this);
    jassert(renderer != nullptr);
    renderer->drawBackground(bounds, fillBackground);
  #ifdef JUCE_DEBUG
    renderer->checkErrors();
  #endif
}

void Panel::paintSharedCanvasBackground(juce::Graphics& g, const juce::Rectangle<int>& bounds) const {
    g.saveState();
    g.reduceClipRegion(bounds);

    g.setColour(juce::Colour::greyLevel(0.08f));
    g.fillRect(bounds);

    g.setColour(juce::Colour::greyLevel(0.12f));
    g.drawRect(bounds);

    g.restoreState();
}

void Panel::paintSharedCanvasSurface(juce::Graphics& g, const juce::Rectangle<int>& bounds) const {
    ignoreUnused(g, bounds);
}

bool Panel::paintSharedCanvasDebugOverlay(juce::Graphics& g, const juce::Rectangle<int>& bounds) const {
    ignoreUnused(g, bounds);
    return false;
}

void Panel::applyNoZoomScaleY(Buffer<float> array) {
    ViewportGeometry::scaleYNoZoom(array, getViewportBounds());
}

void Panel::bakeTexturesNextRepaint() {
    shouldBakeTextures = true;
    dirtyState.mark(PanelDirtyState::Flag::SurfaceCache);
}

PanelRenderContext Panel::createRenderContext() const {
    if (hasExplicitHostContext) {
        PanelHostContext context = hostContext;
        context.dirtyMask = dirtyState.mask();
        context.panelId = panelId;
        context.usesCachedSurface = usesCachedSurface();

        return context.createRenderContext();
    }

    return createComponentHostContext().createRenderContext();
}

PanelHostContext Panel::createComponentHostContext(float scaleFactor) const {
    PanelHostContext context;

    if (comp != nullptr) {
        context.bounds = comp->getLocalBounds().toFloat();
        context.clip = context.bounds;
    }

    context.dirtyMask = dirtyState.mask();
    context.panelId = panelId;
    context.scaleFactor = scaleFactor;
    context.usesCachedSurface = usesCachedSurface();
    context.visible = comp != nullptr && comp->isVisible();

    return context;
}

void Panel::setHostContext(const PanelHostContext& context) {
    hostContext = context;
    hasExplicitHostContext = true;

    if (context.callbacks.hasRepaintCallback()) {
        setHostCallbacks(context.callbacks);
    }
}

void Panel::setHostCallbacks(const PanelHostCallbacks& callbacks) {
    hostCallbacks = callbacks;
}

void Panel::setPanelMouseCursor(const MouseCursor& cursor) {
    if (hostCallbacks.hasCursorCallback()) {
        hostCallbacks.setMouseCursor(this, cursor);
        return;
    }

    if (comp != nullptr) {
        comp->setMouseCursor(cursor);
    }
}

void Panel::setCursor() {
    setPanelMouseCursor(CursorHelper::getCursor(repo, interactor));
}

LinePathPreparation::Context Panel::linePathContext() {
    LinePathPreparation::Context context;
    context.xDimension = interactor->dims.x;
    context.yDimension = interactor->dims.y;
    context.guideApplicable = guideCurveApplicable;
    context.speedApplicable = speedApplicable;
    context.morph = interactor->getMorphPosition();
    return context;
}

Buffer<Float32> Panel::getLineGuideTable(int channel) {
    if (GuideCurveProvider* provider = interactor->getGuideCurveProvider()) {
        return provider->getTable(channel);
    }
    return {};
}

void Panel::componentChanged() {
    if (comp != nullptr) {
        comp->setName(panelName);
    }
}

void Panel::createNameImage(const String& displayName, bool isSecondImage, bool brighter) {
    Font font(FontOptions(getStrConstant(FontFace), 16, Font::plain));

    String lcName   = displayName.toLowerCase();
    int width       = roundToInt(Util::getStringWidth(font, lcName));
    int pow2        = NumberUtils::nextPower2(width + 3);
    Image tempImg   = Image(Image::ARGB, pow2 * textTextureScale, 64 * textTextureScale, true);

    Rectangle r(0, 0, pow2 - 2, 64);

    {
        Graphics tempG(tempImg);
        tempG.addTransform(AffineTransform::scale((float) textTextureScale));
        tempG.setFont(font);
        tempG.setColour(Colours::black);
        tempG.drawText(lcName, r, Justification::topRight, false);
    }

    GlowEffect shadow;
    shadow.setGlowProperties(1.5f, Colours::black);
    Graphics tempG(tempImg);
    shadow.applyEffect(tempImg, tempG, 0.8f, 1.f);

    Image& dest = isSecondImage ? nameImageB : nameImage;
    dest = Image(Image::ARGB, pow2 * textTextureScale, 64 * textTextureScale, true);
    Graphics g(dest);

    g.drawImageAt(tempImg, 0, 0);
    g.addTransform(AffineTransform::scale((float) textTextureScale));
    g.setFont(font);
    g.setColour(Colour::greyLevel(1.f).withAlpha(brighter ? 0.65f : 0.6f));
    g.drawText(lcName, r, Justification::topRight, false);

    triggerPendingNameUpdate();
}

void Panel::createGuideCurveTags() {
    int position = 0;
    int fontScale = getSetting(PointSizeScale);
    auto& mg = getObj(MiscGraphics);
    Font& font = *mg.getAppropriateFont(fontScale);

    Image tempImage(Image::ARGB, 512 * textTextureScale, 16 * textTextureScale, true);
    Graphics tempG(tempImage);

    tempG.addTransform(AffineTransform::scale((float) textTextureScale));
    tempG.setFont(font);
    tempG.setColour(Colours::black);

    for (int i = 0; i < 32; ++i) {
        String number(i + 1);
        int width = roundToInt(Util::getStringWidth(font, number)) + 1;
        tempG.drawSingleLineText(number, position, (int) font.getHeight());

        position += width;
    }

    guideCurveImage = Image(Image::ARGB, 512 * textTextureScale, 16 * textTextureScale, true);
    Graphics g(guideCurveImage);

    g.drawImageAt(tempImage, 1, 1);
    g.addTransform(AffineTransform::scale((float) textTextureScale));
    g.setFont(font);
    g.setColour(Colour::greyLevel(1.f));

    position = 0;
    guideCurveTags.clear();

    for(int i = 0; i < 32; ++i) {
        String number(i + 1);
        int width = roundToInt(Util::getStringWidth(font, number)) + 1;
        Rectangle r(position, 0, width, (int) font.getHeight());
        g.drawSingleLineText(number, position, (int) font.getHeight());

        guideCurveTags.push_back(r.toFloat());
        position += width;
    }
}

void Panel::triggerZoom(bool in) {
    in ? zoomPanel->zoomIn(false, getWidth() / 2, getHeight() / 2) :
         zoomPanel->zoomOut(false, getWidth() / 2, getHeight() / 2);
}

ViewportGeometry::Bounds Panel::getViewportBounds() const {
    return { getWidth(), getHeight(), paddingLeft, paddingRight, vertPadding };
}

float Panel::sx(const float x) const {
    return ViewportGeometry::scaleX(x, getViewportBounds(), zoomPanel->rect);
}

float Panel::sxnz(const float x) const {
    return ViewportGeometry::scaleXNoZoom(x, getViewportBounds());
}

float Panel::invertScaleX(const int x) const {
    return ViewportGeometry::invertX(x, getViewportBounds(), zoomPanel->rect);
}

float Panel::invertScaleXNoZoom(const int x) const {
    return ViewportGeometry::invertXNoZoom(x, getViewportBounds());
}

float Panel::sy(const float y) const {
    return ViewportGeometry::scaleY(y, getViewportBounds(), zoomPanel->rect);
}

float Panel::synz(const float y) const {
    return ViewportGeometry::scaleYNoZoom(y, getViewportBounds());
}

float Panel::invertScaleY(const int y) const {
    return ViewportGeometry::invertY(y, getViewportBounds(), zoomPanel->rect);
}

float Panel::invertScaleYNoZoom(const int y) const {
    return ViewportGeometry::invertYNoZoom(y, getViewportBounds());
}

float Panel::invScaleXNoDisp(const int x) const {
    return ViewportGeometry::invertDeltaX(x, getViewportBounds(), zoomPanel->rect);
}

float Panel::invScaleYNoDisp(const int y) const {
    return ViewportGeometry::invertDeltaY(y, getViewportBounds(), zoomPanel->rect);
}

void Panel::doZoomExtra(bool commandDown) {
    interactor->doZoomExtra(commandDown);
}

void Panel::zoomUpdated(int updateSource) {
    repaint();
}
