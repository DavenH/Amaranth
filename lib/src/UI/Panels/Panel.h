#pragma once

#include <iostream>
#include <vector>
#include "PanelRenderer.h"
#include "PanelDirtyState.h"
#include "PanelHostContext.h"
#include "PanelRenderContext.h"
#include "ZoomPanel.h"
#include "../Presentation/ViewportGeometry.h"
#include "../Presentation/LinePathPreparation.h"
#include "../Presentation/PointOverlayPresentation.h"
#include "JuceHeader.h"
#include "../../App/SingletonAccessor.h"
#include "../../App/VertexSizeListener.h"
#include "../../Array/BufferXY.h"
#include "../../Array/ScopedAlloc.h"
#include "../../Obj/Color.h"
#include "../../Obj/Ref.h"
#include "../../Util/Arithmetic.h"
#include "../../Util/CommonEnums.h"
#include "../../Util/MicroTimer.h"

using std::vector;

class Interactor;
class Interactor3D;
class Vertex;
class CommonGfx;
class Texture;

class Panel :
        public virtual SingletonAccessor
    ,   public ZoomPanel::ZoomListener
    ,   public VertexSizeListener {
public:
    static constexpr int linestripRes = LinePathPreparation::resolution;
    static constexpr int textTextureScale = 2;

    enum { maxMajorSize = ViewportGeometry::maxMajorLines, maxMinorSize = ViewportGeometry::maxMinorLines };
    enum { GrabTexture, NameTexture, NameTextureB, BackTexture, ScalesTexture, numTextures  };

    class Renderer {
    public:
        virtual ~Renderer() = default;

        virtual void deactivate()   = 0;
        virtual void activate()     = 0;
        virtual void clear()        = 0;
    };

    /* ----------------------------------------------------------------------------- */

    Panel(SingletonRepo* repo, const String& name, bool isTransparent = true);
    ~Panel() override;

    void bakeTexturesNextRepaint();
    void drawFinalSelection();
    void drawOutline();
    void drawPencilPath();
    void drawScaledInterceptPoints(int size);
    void drawSelectionRectangle();
    virtual void drawViewableVerts();
    virtual void highlightSelectedVerts();
    virtual bool shouldDrawSelectedVertex(const Vertex&) const { return true; }
    void render();
    void render(const PanelHostContext& context);
    void setCursor();
    void setInterceptPointScale(float scale);
    void triggerZoom(bool in);
    void updateNameTexturePos();
    void updateVertexSizes();
    void vertexSizeChanged() override;
    PanelRenderContext createRenderContext() const;
    PanelHostContext createComponentHostContext(float scaleFactor = 1.f) const;
    ViewportGeometry::Bounds getViewportBounds() const;

    void applyScale         (BufferXY& buff);
    void applyScaleX        (Buffer<float> array);
    void applyScaleY        (Buffer<float> array);
    void applyNoZoomScaleX  (Buffer<float> array);
    void applyNoZoomScaleY  (Buffer<float> array);

    void doZoomExtra(bool commandDown) override;
    void zoomUpdated(int updateSource) override;

    virtual Buffer<Float32> getLineGuideTable(int channel);

    void createNameImage(const String& displayName, bool isSecondImage = false, bool dark = false);

    /* ----------------------------------------------------------------------------- */

    float sx(float x)   const;
    float sxnz(float x) const;
    float invertScaleX(int x)   const;
    float invertScaleXNoZoom(int x)     const;
    float sy(float y)   const;
    float synz(float y) const;
    float invertScaleY(int y)   const;
    float invertScaleYNoZoom(int y)     const;
    float invScaleXNoDisp(int x) const;
    float invScaleYNoDisp(int y) const;

    void clear();
    void deactivateContext();
    void activateContext();
    void repaint();
    void requestRepaint(PanelDirtyState::Flag flag = PanelDirtyState::Flag::Full);

    int getNumCornersOverlapped() const     { return numCornersOverlapped;  }
    int getPanelId() const                  { return panelId;               }
    bool isVisible() const;
    int getWidth() const;
    int getHeight() const;
    Rectangle<int> getBounds() const;
    Rectangle<int> getLocalBounds() const;
    bool isMouseOver() const;

    Ref<Interactor> getInteractor()         { return interactor;            }
    const String& getName() override        { return panelName;             }
    CriticalSection& getRenderLock()        { return renderLock;            }
    bool isSpeedApplicable() const          { return speedApplicable;       }

    void setGraphicsHelper(CommonGfx* gfx);
    void setHostContext(const PanelHostContext& context);
    void setHostCallbacks(const PanelHostCallbacks& callbacks);
    void setInteractorMouseListenerEnabled(bool enabled);
    void setPanelMouseCursor(const MouseCursor& cursor);
    void setPanelRenderer(PanelRenderer* renderer) { panelRenderer = renderer; }
    void setRenderHelper(Renderer* util)    { renderHelper = util;          }
    void setSpeedApplicable(bool is)        { speedApplicable = is;         }
    void setNameTextureId(int id)           { currentNameId = id;           }
    void setNumCornersOverlapped(int num)   { numCornersOverlapped = num;   }
    void setComponent(Component* comp);
    void setContentImage(Image image);

    void triggerPendingNameUpdate()         { pendingNameUpdate = true; dirtyState.mark(PanelDirtyState::Flag::StaticVisual); }
    void triggerPendingScaleUpdate()        { pendingScaleUpdate = true; dirtyState.mark(PanelDirtyState::Flag::StaticVisual); }
    void triggerPendingDeformUpdate()       { pendingDeformUpdate = true; dirtyState.mark(PanelDirtyState::Flag::Resource); }
    void markDirty(PanelDirtyState::Flag flag) { dirtyState.mark(flag);     }

    bool isDirty(PanelDirtyState::Flag flag) const { return dirtyState.isDirty(flag); }

    Component* getComponent()               { return comp;                  }
    PanelDirtyState& getDirtyState()        { return dirtyState;            }
    const PanelDirtyState& getDirtyState() const { return dirtyState;       }
    PanelRenderer* getPanelRenderer()       { return panelRenderer;         }

    void prepareBuffers(int size, int colorSize = -1) {
        xBuffer.ensureSize(size);
        yBuffer.ensureSize(size);

        xy.x = xBuffer.withSize(size);
        xy.y = yBuffer.withSize(size);

        if(colorSize > 0)
            cBuffer.ensureSize(colorSize);
    }

    template<class T>
    void prepareAndCopy(const vector<T>& vec) {
        int size = (int) vec.size();
        xBuffer.ensureSize(size);
        yBuffer.ensureSize(size);

        xy.x = xBuffer.withSize(size);
        xy.y = yBuffer.withSize(size);

        for(int i = 0; i < size; ++i)
            xy.set(i, vec[i]);
    }

    /* ----------------------------------------------------------------------------- */

    virtual void drawDepthLinesAndVerts() = 0;
    virtual void bakeTextures()                 {}
    virtual void drawCurvesAndSurfaces()        {}
    virtual void drawGuideCurveTags()           {}
    virtual void drawInterceptLines()           {}
    virtual void drawVerticalLine()             {}
    virtual void highlightCurrentIntercept()    {}
    virtual void doExtraResized()               {}
    virtual void drawScales()                   {}
    virtual void postCurveDraw()                {}
    virtual void postVertsDraw()                {}
    virtual void preDraw()                      {}

    virtual void componentChanged();
    void constrainZoom() override;
    virtual void drawBackground(bool fillBackground = true);
    virtual void drawBackground(const Rectangle<int>& bounds, bool fillBackground);
    void paintBackgroundGrid(juce::Graphics& graphics, float minorLevel, float majorLevel) const;
    virtual void drawInterceptsAndHighlightClosest();
    virtual void paintSharedCanvasBackground(juce::Graphics& g, const juce::Rectangle<int>& bounds) const;
    virtual void paintSharedCanvasSurface(juce::Graphics& g, const juce::Rectangle<int>& bounds) const;
    virtual bool paintSharedCanvasDebugOverlay(juce::Graphics& g, const juce::Rectangle<int>& bounds) const;
    virtual void panelResized();
    virtual void updateBackground(bool onlyVerticalBackground = false);
    virtual bool usesSharedCanvasBackground() const { return false; }
    virtual bool usesSharedCanvasSurface() const { return false; }

    virtual bool isScratchApplicable()          { return false;             }
    virtual bool usesCachedSurface() const      { return false;             }
    virtual int getLayerScratchChannel()        { return CommonEnums::Null; }
    virtual void setInteractor(Interactor* itr);

protected:
    LinePathPreparation::Context linePathContext();

    void bindInteractorToComponent();
    void handlePendingUpdates();
    void createGuideCurveTags();
    void drawOutlinedPoints(BufferXY& points);
    virtual void createScales() {}

    /* ----------------------------------------------------------------------------- */

    bool alwaysDrawDepthLines;
    bool backgroundTempoSynced;
    bool backgroundTimeRelevant;
    bool doesDrawMouseHint;
    bool drawLinesAfterFill;
    bool isTransparent;
    bool pendingDeformUpdate;
    bool pendingContentImageUpdate;
    bool pendingNameUpdate;
    bool pendingScaleUpdate;
    bool shouldBakeTextures;

    bool guideCurveApplicable;
    bool speedApplicable;

    int currentNameId;
    int numCornersOverlapped;
    int paddingLeft;
    int paddingRight;
    int panelId;
    int vertPadding;

    int64 lastFrameTime;

    float maxWidth;
    float minorBrightness, majorBrightness;
    float bgPaddingLeft, bgPaddingRight, bgPaddingTop, bgPaddingBttm;
    float interceptPointScale;
    float vertexBlackRadius, vertexWhiteRadius, vertexHighlightRadius, vertexSelectedRadius;

    double averageFrameTime;

    Point<float> nameCornerPos;

    Texture* grabTex;
    Texture* nameTexA;
    Texture* guideCurveTex;
    Texture* nameTexB;
    Texture* scalesTex;
    Texture* contentImageTex;

    Image scalesImage;
    Image guideCurveImage;
    Image grabImage;
    Image nameImage;
    Image nameImageB;
    Image contentImage;

    BufferXY    xy;
    PointOverlayPresentation::Points pointPositions;
    PanelDirtyState dirtyState;
    String      panelName;
    MicroTimer  renderTime, frameTime;
    CriticalSection renderLock;

    Ref<Component>  comp;
    Ref<Interactor> interactor;
    Ref<PanelRenderer> panelRenderer;
    Ref<Renderer>   renderHelper;
    std::unique_ptr<CommonGfx> gfx;

    PanelHostContext hostContext;
    PanelHostCallbacks hostCallbacks;
    bool hasExplicitHostContext = false;
    bool interactorMouseListenerEnabled = true;

    Buffer<float> vertMajorLines, vertMinorLines, horzMajorLines, horzMinorLines;
    ScopedAlloc<float> xBuffer, yBuffer, cBuffer, spliceBuffer, bgLinesMemory;

    OwnedArray<Texture> textures;
    vector<Rectangle<float> > scales, guideCurveTags;

    /* ----------------------------------------------------------------------------- */

private:

    friend class Interactor;
    friend class Interactor3D;
    friend class CommonGfx;
    friend class CommonGL;
    friend class CommonJ;

    JUCE_LEAK_DETECTOR(Panel);
};
