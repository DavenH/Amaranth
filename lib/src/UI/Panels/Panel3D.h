#pragma once
#include <UI/Layout/Dragger.h>

#include "Panel.h"

#include "../../UI/ColorGradient.h"
#include "../../Array/Column.h"
#include "../Presentation/ColumnSurfacePresentation.h"
#include "../Presentation/SurfaceOverlayPresentation.h"

using std::vector;

class Interactor3D;
class OpenGLPanel3D;
class BoundWrapper;

class Panel3D :
        public Panel
    ,   public Dragger::Listener
{
public:
    class ContextHelper : public Panel::Renderer {
    public:
        void deactivate()   override = 0;
        void activate()     override = 0;
        void clear()        override = 0;
    };

    class DataRetriever {
    public:
        virtual Buffer<float> getColumnArray() = 0;
        virtual Buffer<float> getScalarSurfaceArray() { return getColumnArray(); }
        virtual const vector<Column>& getColumns() = 0;
        virtual CriticalSection& getGridLock() = 0;
        virtual uint64_t getScalarSurfaceRevision() const { return 0; }
        virtual bool hasStableScalarSurfaceRevision() const { return false; }
        virtual bool hasUniformColumnSpacing() const { return true; }
    };

    /* ----------------------------------------------------------------------------- */

    Panel3D(
        SingletonRepo* repo,
        const String& name,
        DataRetriever* dataRetriever,
        int updateSource,
        bool isTransparent,
        bool haveHorzZoom
    );

    ~Panel3D() override;
    void init() override;
    void initWithExternalComponent(Component* hostComponent);

    void dragStarted() override;
    void dragEnded() override;
    void zoomUpdated(int updateSource) override;
    void bakeTextures() override;
    void doExtraResized() override;
    void drawAxe();
    void drawGuideCurveTags() override;
    void drawDepthLinesAndVerts() override;
    void drawInterceptLines() override;
    void drawInterceptsAndHighlightClosest() override;
    virtual void drawSurface();
    void freeResources();
    void highlightCurrentIntercept() override;
    bool paintSharedCanvasDebugOverlay(juce::Graphics& g, const juce::Rectangle<int>& bounds) const override;
    void paintSharedCanvasSurface(juce::Graphics& g, const juce::Rectangle<int>& bounds) const override;

    virtual vector<Color>& getGradientColours();

    void drawCurvesAndSurfaces() override;
    void setContextHelper(ContextHelper* helper)    { contextHelper = helper; }

    // All current hosts submit vertex strips; the unused float-texture path is retired.
    void setUseVertices(bool use);
    ContextHelper* getContextHelper() const     { return contextHelper; }
    OpenGLPanel3D* getOpenglPanel() const       { return openGL.get(); }
    bool usesCachedSurface() const override     { return true; }
    bool usesSharedCanvasSurface() const override { return false; }

    virtual Buffer<float> getColumnArray()          { jassert(dataRetriever != nullptr); return dataRetriever->getColumnArray(); }
    virtual const vector<Column>& getColumns() const;
    virtual CriticalSection& getGridLock();
    virtual bool isSurfaceDetailReduced()           { return false; }
    virtual bool shouldDrawGrid()                   { return true; }
    virtual bool willAdjustSurfaceColumns()         { return false; }
    virtual bool getScalarSurfaceMaterial(ScalarSurfaceMaterial&) const { return false; }
    virtual bool shouldStepSurfaceRows() const         { return false; }
    virtual int interceptLinePrimaryDimension();
    virtual bool isPrimaryAxisVertical() const { return false; }
    Vertex2 displayIntercept(Vertex2 point) const;

    void postVertsDraw() override;

protected:
    SurfaceOverlayPresentation::Prepared prepareSurfaceLines(
            const vector<SimpleIcpt>& pairs, const std::function<bool(VertCube*)>& cubeAdmitted = {});
    void dumpGridPngOnce(const vector<Column>& grid);
    void dumpSurfaceColumnPngOnce(int column, const ColumnSurfacePresentation::Strip& strip);
    void logGridNaNsOnce(const vector<Column>& grid);
    void submitSurface();
    ScopedAlloc<float> scalarColumnPositions;
    bool drawScalarSurface(const vector<Column>& grid);

    /* ----------------------------------------------------------------------------- */

    static const int gridDumpFrameCount = 4;

    bool haveLogarithmicY;
    bool haveHorzZoom;
    bool hasLoggedGridNaN = false;
    bool hasDumpedGridPng = false;
    bool hasDumpedSurfaceColumnPng = false;
    int gridDumpDraws = 0;
    int gridDumpZeroCount = 0;
    int updateSource;
    float volumeScale;
    float volumeTrans;

    DataRetriever* dataRetriever;
    Ref<Interactor3D> interactor3D;
    ContextHelper* contextHelper = nullptr;
    std::unique_ptr<OpenGLPanel3D> openGL;
    std::unique_ptr<BoundWrapper> wrapper;

    ColorGradient gradient;
    SurfaceOverlayPresentation::Builder overlayBuilder;
    ColumnSurfacePresentation::Builder surfaceBuilder;
    ColumnSurfacePresentation::Product surface;

    /* ----------------------------------------------------------------------------- */

    friend class OpenGLPanel3D;

    JUCE_LEAK_DETECTOR(Panel3D);
};
