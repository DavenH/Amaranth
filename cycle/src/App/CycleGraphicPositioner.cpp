#include "CycleGraphicPositioner.h"

#include "CycleMorphDocument.h"
#include "../UI/VisualDsp.h"

CycleGraphicPositioner::CycleGraphicPositioner(CycleMorphDocument& document, VisualDsp& visual) :
        document (document)
    ,   visual   (visual) {
}

MorphPosition CycleGraphicPositioner::getMorphPosition() { return document.getMorphPosition(); }
MorphPosition CycleGraphicPositioner::getOffsetPosition(bool withDepths) { return document.getOffsetPosition(withDepths); }
int CycleGraphicPositioner::getPrimaryDimension() { return document.getPrimaryDimension(); }
bool CycleGraphicPositioner::usesLineDepthFor(int dimension) { return document.usesLineDepthFor(dimension); }
float CycleGraphicPositioner::getDepth(int dimension) { return document.getDepth(dimension); }
float CycleGraphicPositioner::getValue(int dimension) { return document.getValue(dimension); }
float CycleGraphicPositioner::getYellow() { return document.getYellow(); }
float CycleGraphicPositioner::getRed() { return document.getRed(); }
float CycleGraphicPositioner::getBlue() { return document.getBlue(); }
float CycleGraphicPositioner::getDistortedTime(int channel) { return visual.getScratchPosition(channel); }
