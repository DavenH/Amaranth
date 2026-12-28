#include <App/Settings.h>
#include <Util/CycleEnums.h>
#include <UI/MiscGraphics.h>
#include <UI/Panels/Panel.h>

#include "MorphSlider.h"
#include "../Presentation/MorphSliderPresentation.h"
#include "../../App/CycleMorphDocument.h"

#include "../Panels/Console.h"
#include "../Panels/Morphing/MorphPanel.h"
#include "../Panels/PlaybackPanel.h"
#include "../../Inter/WaveformInter3D.h"
#include "../VertexPanels/Waveform2D.h"
#include "../VertexPanels/Spectrum2D.h"

#include <Definitions.h>


MorphSlider::MorphSlider(
        SingletonRepo* repo
    ,	const String& name
    ,	const String& message
    ,	bool horizontal) :
            HSlider(repo, name, message, horizontal) {
    eye = getObj(MiscGraphics).getIcon(3, 7);
    usesRightClick = true;
}

void MorphSlider::paintSpecial(Graphics& g) {
    HSliderPresentation::Input input;
    input.width = getWidth();
    input.height = getHeight();
    input.horizontal = hztl;
    input.value = getValue();
    input.maximum = getMaximum();
    const auto overlay = MorphSliderPresentation::overlay(input, getObj(CycleMorphDocument).getDepth(dim),
                                                         { eye.getWidth(), eye.getHeight() });
    g.setColour(overlay.ink);
    g.fillRect(overlay.bounds);

    Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(overlay.bounds);
    g.drawImageAt(eye, overlay.eyePosition.x, overlay.eyePosition.y);
}

void MorphSlider::paint(Graphics& g) {
    paintFirst(g);
    paintSpecial(g);
    paintSecond(g);
}

void MorphSlider::mouseDown(const MouseEvent& e) {
    if (e.mods.isRightButtonDown()) {
        setDepth(e);
    } else {
        HSlider::mouseDown(e);
    }
}

void MorphSlider::mouseDrag(const MouseEvent& e) {
    if (e.mods.isRightButtonDown()) {
        setDepth(e);
    } else {
        if (!e.mods.isRightButtonDown())
            HSlider::mouseDrag(e);
//		getObj(MorphPanel).showMessage(e.x / float(getWidth()), this);
    }
}

void MorphSlider::mouseEnter(const MouseEvent& e) {
    HSlider::mouseEnter(e);

    String keys;
    switch (dim) {
        case Vertex::Time:	keys = "PgUp, PgDn, Home, End";				break;
        case Vertex::Red:	keys = "(Shft +) PgUp, PgDn, Home, End";	break;
        case Vertex::Blue:	keys = "(Cmd +) PgUp, PgDn, Home, End";		break;
        default: break;
    }

    getObj(Console).setKeys(keys);
}

void MorphSlider::setDepth(const MouseEvent& e) {
    auto* projection = findParentComponentOfClass<MorphPanel>();
    if (projection == nullptr) {
        return;
    }
    projection->setDepth(dim, MorphSliderPresentation::depthFromPointer(float(e.x), float(getWidth()), getValue()));

    repaint();

    if(dim == getSetting(CurrentMorphAxis)) {
        getObj(PlaybackPanel).repaint();
    }

    getObj(Waveform2D).repaint();
    getObj(Spectrum2D).repaint();
}

