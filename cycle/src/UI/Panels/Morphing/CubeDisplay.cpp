#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/VertCube.h>
#include <Definitions.h>

#include "CubeDisplay.h"
#include "MorphPanel.h"
#include "Util/CommonEnums.h"
#include "../../VisualDsp.h"

namespace {

void fillFace(Graphics& g, const CubeDisplayPresentation::Face& face) {
    Path path;
    path.startNewSubPath(face.points[0]);
    for (int i = 1; i < 4; ++i) {
        path.lineTo(face.points[i]);
    }
    path.closeSubPath();
    g.setGradientFill(ColourGradient(face.inner, face.centre, face.outer, face.edge, true));
    g.fillPath(path);
}

}

CubeDisplay::CubeDisplay(SingletonRepo* repo) :
        SingletonAccessor  (repo, "CubeDisplay")
    ,   lastScratchChannel (CommonEnums::Null) {
}

void CubeDisplay::paint(Graphics& g) {
    g.drawImageAt(backImage, 0, 0);
    presentation.time = pos.time;
    presentation.red = pos.red;
    presentation.blue = pos.blue;
    const auto foreground = CubeDisplayPresentation::foreground(presentation);
    for (const auto& axis : foreground.axes) {
        g.setColour(axis.ink);
        g.drawLine(axis.from.x, axis.from.y, axis.to.x, axis.to.y, axis.thickness);
    }
    g.setColour(foreground.cursorInk);
    g.fillEllipse(foreground.cursor);
    if (foreground.hasSelection) {
        for (const auto& face : foreground.faces) {
            fillFace(g, face);
        }
        for (int i = 0; i < foreground.markerCount; ++i) {
            const auto& marker = foreground.markers[i];
            g.setColour(marker.outerInk);
            g.fillEllipse(marker.outer);
            g.setColour(marker.innerInk);
            g.fillEllipse(marker.inner);
        }
    }
}

void CubeDisplay::resized() {
    presentation.width = getWidth();
    presentation.height = getHeight();
    backImage = Image(Image::ARGB, getWidth(), getHeight(), true);
    Graphics g(backImage);
    for (const auto& face : CubeDisplayPresentation::background(getWidth(), getHeight())) {
        fillFace(g, face);
    }
}

void CubeDisplay::update(VertCube* cube, int selectedIdx, int scratchChannel, bool isEnvelope) {
    presentation.envelope = isEnvelope;
    lastScratchChannel = scratchChannel;
    presentation.selectedCorner = cube == nullptr ? -1 : selectedIdx;
    if (cube == nullptr) {
        presentation.corners.reset();
    } else {
        presentation.corners.emplace();
        for (int i = 0; i < VertCube::numVerts; ++i) {
            const auto* values = cube->lineVerts[i]->values;
            (*presentation.corners)[i] = { values[Vertex::Time], values[Vertex::Red], values[Vertex::Blue] };
        }
    }
    linkingChanged();
    repaint();
}

void CubeDisplay::linkingChanged() {
    presentation.linkTime = getSetting(LinkYellow) == 1;
    presentation.linkRed = getSetting(LinkRed) == 1;
    presentation.linkBlue = getSetting(LinkBlue) == 1;
    repaint();
}

void CubeDisplay::handleAsyncUpdate() {
    pos = getObj(MorphPanel).getMorphPosition();
    if (presentation.envelope) {
        pos.time = 0;
    } else if (lastScratchChannel != CommonEnums::Null) {
        pos.time = getObj(VisualDsp).getScratchPosition(lastScratchChannel);
    }
    repaint();
}
