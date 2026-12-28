#include "Panel.h"
#include "ZoomPanel.h"

#include <Definitions.h>

#include "../IConsole.h"
#include "../Presentation/ViewportPresentation.h"
#include "../../App/SingletonRepo.h"
#include "../../Inter/Interactor.h"


float ZoomPanel::zoomRatio = ViewportGeometry::defaultZoomRatio;

namespace {

void logZoomRect(ZoomPanel* panel, const char* source, const char* level) {
    auto& rect = panel->getZoomRect();
    String panelName = panel->getZoomContext().panel != nullptr ? panel->getZoomContext().panel->getName() : "null";
    DBG("ZoomPanel " + String(level) + " at " + String(source)
        + " panel=" + panelName
        + " rect=(" + String(rect.x) + "," + String(rect.y) + "," + String(rect.w) + "," + String(rect.h) + ")"
        + " xLimits=(" + String(rect.xMinimum) + "," + String(rect.xMaximum) + ")"
        + " yLimits=(" + String(rect.yMinimum) + "," + String(rect.yMaximum) + ")");
}

}

bool ZoomPanel::validateRect(const char* source, bool assertOnFailure) const {
    const bool valid = ViewportGeometry::isValidZoom(rect);

    if (!valid) {
        logZoomRect(const_cast<ZoomPanel*>(this), source, "invalid");
        if (assertOnFailure) {
            jassertfalse;
        }
    }

    return valid;
}

ZoomPanel::ZoomPanel(SingletonRepo* repo, ZoomContext context) :
        Bounded()
    ,   SingletonAccessor(repo, "ZoomPanel")
    ,   context         (context)
    ,   horz            (false)
    ,   vert            (true)
    ,   tendZoomToBottom(true)
    ,   tendZoomToTop   (true)
    ,   tendZoomToLeft  (true)
    ,   tendZoomToRight (true)
    ,   tendZoomToCentre(true) {

    if(context.haveHorz) {
        validateRect("ctor-horz");
        horz.setRangeLimits(rect.xMinimum, rect.xMaximum);
        horz.setCurrentRange(rect.x, rect.w);
        horz.addListener(this);
        horz.addMouseListener(this, false);
        horz.setMouseCursor(MouseCursor::LeftRightResizeCursor);
        horz.setAutoHide(false);

        addAndMakeVisible(&horz);
    }

    if (context.haveVert) {
        validateRect("ctor-vert");
        vert.setRangeLimits(rect.yMinimum, rect.yMaximum);
        vert.setCurrentRange(rect.y, rect.h);
        vert.addListener(this);
        vert.addMouseListener(this, false);
        vert.setMouseCursor(MouseCursor::UpDownResizeCursor);
        vert.setAutoHide(false);

        addAndMakeVisible(&vert);
    }
}

ZoomPanel::~ZoomPanel() {
    horz.removeListener(this);
    vert.removeListener(this);

    horz.removeMouseListener(this);
    vert.removeMouseListener(this);

    listeners.clear();
}

void ZoomPanel::setBounds(int x, int y, int width, int height) {
    jassert(context.panel != nullptr);

    Component::setBounds(x, y, width, height);
}

void ZoomPanel::resized() {
    const auto layout = ViewportPresentation::layout(
            getWidth(), getHeight(),
            context.haveHorz && scrollbarsVisible, context.haveVert && scrollbarsVisible, scrollbarWidth);
    context.bounded->setBounds(layout.plot);

    if (context.haveHorz) {
        horz.setBounds(layout.horizontal);
    }

    if (context.haveVert) {
        vert.setBounds(layout.vertical);
    }
}

void ZoomPanel::setScrollbarsVisible(bool visible) {
    if (scrollbarsVisible == visible) {
        return;
    }
    scrollbarsVisible = visible;
    horz.setVisible(visible && context.haveHorz);
    vert.setVisible(visible && context.haveVert);
    resized();
}

void ZoomPanel::mouseEnter(const MouseEvent& e) {
    auto& console = repo->getConsole();

    if(e.originalComponent == &horz) {
        console.setMouseUsage(false, false, true, false);
        console.setKeys(String());
    } else if (e.originalComponent == &vert) {
        console.setMouseUsage(false, false, true, false);

        String cmdStr("ctrl");
      #ifdef JUCE_MAC
        cmdStr = L"\u2318";
      #endif

        console.setKeys(cmdStr);
    }

    console.write(String());
}

void ZoomPanel::scrollBarMoved(ScrollBar* bar, double newRangeStart) {
    validateRect("scrollBarMoved-before", false);

    if (bar == &horz) {
        rect.x = newRangeStart;
        rect.w = horz.getCurrentRangeSize();
    } else if (bar == &vert) {
        rect.y = newRangeStart;
        rect.h = vert.getCurrentRangeSize();
    }

    validateRect("scrollBarMoved-after");

    int updateSource = context.panel->getInteractor()->getUpdateSource();
    listeners.call(&ZoomListener::zoomUpdated, updateSource);
}

void ZoomPanel::panHorizontal(float wheelDelta) {
    if (!context.haveHorz || wheelDelta == 0.f) {
        return;
    }

    horz.setCurrentRangeStart(ViewportGeometry::horizontalPanStart(rect, wheelDelta), sendNotificationSync);
}

int ZoomPanel::getX()       { return Component::getX();         }
int ZoomPanel::getY()       { return Component::getY();         }
int ZoomPanel::getWidth()   { return Component::getWidth();     }
int ZoomPanel::getHeight()  { return Component::getHeight();    }

void ZoomPanel::panelZoomChanged(bool commandDown) {
    validateRect("panelZoomChanged-entry", false);
    listeners.call(&ZoomListener::constrainZoom);
    validateRect("panelZoomChanged-after-constrain");
    listeners.call(&ZoomListener::doZoomExtra, commandDown);
    validateRect("panelZoomChanged-after-extra");

    updateScrollbars();
}

void ZoomPanel::updateScrollbars() {
    if(context.haveHorz) {
        validateRect("panelZoomChanged-horz");
        horz.removeListener (this);
        horz.setRangeLimits (rect.xMinimum, rect.xMaximum);
        horz.setCurrentRange(rect.x, rect.w);
        horz.addListener    (this);
    }

    if (context.haveVert) {
        validateRect("panelZoomChanged-vert");
        vert.removeListener (this);
        vert.setRangeLimits (rect.yMinimum, rect.yMaximum);
        vert.setCurrentRange(rect.y, rect.h);
        vert.addListener    (this);
    }
}

void ZoomPanel::updateRange(double newLimit) {
    horz.setCurrentRange(0, newLimit);

    panelZoomChanged(false);
}

void ZoomPanel::panelComponentChanged(Component* newComponent, Component* oldComponent) {
    jassert(newComponent != nullptr);

    if(oldComponent != nullptr) {
        removeChildComponent(oldComponent);
    }

    addAndMakeVisible(newComponent);
}

ViewportGeometry::ZoomAnchors ZoomPanel::getZoomAnchors() const {
    return { tendZoomToBottom, tendZoomToCentre, tendZoomToLeft, tendZoomToRight, tendZoomToTop };
}

void ZoomPanel::zoomIn(bool cmdDown, int mouseX, int mouseY, float ratio) {
    validateRect("zoomIn-entry");
    ViewportGeometry::zoomIn(
            rect, context.panel->getViewportBounds(),
            cmdDown ? ViewportGeometry::Axis::Vertical : ViewportGeometry::Axis::Horizontal,
            mouseX, mouseY, ratio, getZoomAnchors());

    validateRect("zoomIn-before-panelZoomChanged", false);
    panelZoomChanged(cmdDown);
}

void ZoomPanel::zoomOut(bool cmdDown, int mouseX, int mouseY, float ratio) {
    ViewportGeometry::zoomOut(
            rect, context.panel->getViewportBounds(),
            cmdDown ? ViewportGeometry::Axis::Vertical : ViewportGeometry::Axis::Horizontal,
            mouseX, mouseY, ratio);
    panelZoomChanged(cmdDown);
}

void ZoomPanel::contractToRange(Buffer<float> y) {
    if (ViewportGeometry::contractToRange(rect, y)) {
        panelZoomChanged(false);
    }
}

void ZoomPanel::zoomToAttack() {
    doZoomAction(ZoomToAttack);
}

void ZoomPanel::zoomToFull() {
    doZoomAction(ZoomToFull);
}

void ZoomPanel::doZoomAction(int action) {
    if (action == ZoomToAttack) {
        ViewportGeometry::zoomToAttack(rect);
    } else if (action == ZoomToFull) {
        ViewportGeometry::zoomToFull(rect, context.haveHorz, context.haveVert);
    }

    panelZoomChanged(false);
}

/*
 * void Updater::zoomUpdated(UpdateSource source)
{
    Ref<Cross> cross = &getObject(Cross);
    Ref<PlaybackPanel> playback = &getObject(PlaybackPanel);

    ZoomRect& surf      = surface       ->getZoomRect();
    ZoomRect& crossRect = cross         ->getZoomRect();
    ZoomRect& f3Rect    = fourier3D     ->getZoomRect();
    ZoomRect& f2Rect    = fourier2D     ->getZoomRect();
    ZoomRect& e2Rect    = envelopePanel ->getZoomRect();

    ZoomPanel* surfZoom = surface       ->getZoomPanel();
    ZoomPanel* crsZoom  = cross         ->getZoomPanel();
    ZoomPanel* f3Zoom   = fourier3D     ->getZoomPanel();
    ZoomPanel* f2Zoom   = fourier2D     ->getZoomPanel();
    ZoomPanel* e2Zoom   = envelopePanel ->getZoomPanel();
    ZoomPanel* e3Zoom   = e3Panel       ->getZoomPanel();

    if(source == CrossUpdate)
    {
        surf.h = crossRect.w;
        surf.y = (1 - surf.h) - crossRect.x;

        crsZoom->panelZoomChanged();
        surfZoom->panelZoomChanged();

        surface->bakeTexturesNextRepaint();

        getObject(DerivativePanel).repaint();
        cross->repaint();
        surface->repaint();

    }
    else if(source == Fourier2DUpdate)
    {
        f3Rect.h = f2Rect.w;
        f3Rect.y = (1 - f3Rect.h) - f2Rect.x;

        f2Zoom->panelZoomChanged();
        f3Zoom->panelZoomChanged();

        fourier3D->bakeTexturesNextRepaint();
        fourier2D->repaint();
        fourier3D->repaint();
    }
    else if(source == SurfaceUpdate || source == Fourier3DUpdate)
    {
        ZoomRect& sourceRect = source == SurfaceUpdate ? surf : f3Rect;

        surf.x = sourceRect.x;
        surf.w = sourceRect.w;

        f3Rect.x = sourceRect.x;
        f3Rect.w = surf.w;

        e2Rect.x = sourceRect.x;
        e2Rect.w = surf.w;

        surfZoom->panelZoomChanged();
        crsZoom->panelZoomChanged();
        e2Zoom->panelZoomChanged();
        playback->repaint();

        updateTimeBackgrounds(true);
    }
    else if(source == Env2DUpdate || source == ScratchUpdate)
    {
        envelopePanel->updateBackground(false);
        e2Zoom->panelZoomChanged();
        envelopePanel->repaint();
    }
    else if(source == Env3DUpdate)
    {
        e3Zoom->panelZoomChanged();
        e3Panel->bakeTexturesNextRepaint();
        e3Panel->repaint();
    }
    else if(source == GuideUpdate)
    {
        guidePanel->updateBackground(false);
        guidePanel->repaint();
        guidePanel->getZoomPanel()->panelZoomChanged();
    }
    else if(source == WaveshapeUpdate)
    {
        waveShaperCmpt->updateBackground(false);
        waveShaperCmpt->repaint();
        waveShaperCmpt->getZoomPanel()->panelZoomChanged();
    }
    else if(source == TubeModelUpdate)
    {
        tubeModelCmpt->updateBackground(false);
        tubeModelCmpt->repaint();
        tubeModelCmpt->getZoomPanel()->panelZoomChanged();
    }
}
 */
