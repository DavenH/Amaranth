#include "PanelPair.h"
#include "PanelSplitGeometry.h"
#include "../../App/SingletonRepo.h"

PanelPair::PanelPair(SingletonRepo* repo, Bounded* a, Bounded* b,
                     bool sideBySide, float portion, const String& name,
                     int border, int min1, int max1, int min2, int max2) :
        SingletonAccessor(repo, name)
    ,   Bounded()
    ,   one         (a)
    ,   two         (b)
    ,   portion     (portion)
    ,   border      (border)
    ,   sideBySide  (sideBySide) {
    childrenEnabled = false;
    dragger         = nullptr;

    minWidthOne  = sideBySide ? min1 : 0;
    minHeightOne = sideBySide ? 0 : min1;
    minWidthTwo  = sideBySide ? min2 : 0;
    minHeightTwo = sideBySide ? 0 : min2;
    maxWidthOne  = sideBySide ? max1 : INT_MAX;
    maxHeightOne = sideBySide ? INT_MAX : max1;
    maxWidthTwo  = sideBySide ? max2 : INT_MAX;
    maxHeightTwo = sideBySide ? INT_MAX : max2;

    x      = 0;
    y      = 0;
    width  = 0;
    height = 0;
}

void PanelPair::setDragger(Dragger* dragger) {
    this->dragger = dragger;
    this->dragger->setPanelPair(this);
}

void PanelPair::setBounds(int x, int y, int width, int height) {
    this->x = x;
    this->y = y;
    this->width = width;
    this->height = height;

    const PanelSplitGeometry::Constraints constraints {
        sideBySide ? minWidthOne : minHeightOne,
        sideBySide ? maxWidthOne : maxHeightOne,
        sideBySide ? minWidthTwo : minHeightTwo,
        sideBySide ? maxWidthTwo : maxHeightTwo
    };
    const auto layout = PanelSplitGeometry::splitBounds(
            { x, y, width, height }, sideBySide, portion, border, constraints);

    one->setBounds(layout.first.x, layout.first.y, layout.first.width, layout.first.height);
    two->setBounds(layout.second.x, layout.second.y, layout.second.width, layout.second.height);

    if (dragger) {
        dragger->setBounds(layout.dragger.x, layout.dragger.y, layout.dragger.width, layout.dragger.height);
    }
}

void PanelPair::setExactWidth(int widthOfFirst, int widthOfSecond) {
    setMinWidth(widthOfFirst, widthOfSecond);
    setMaxWidth(widthOfFirst, widthOfSecond);
}

void PanelPair::setExactHeight(int heightOfFirst, int heightOfSecond) {
    setMinHeight(heightOfFirst, heightOfSecond);
    setMaxHeight(heightOfFirst, heightOfSecond);
}

void PanelPair::setMinWidth(int widthOfFirst, int widthOfSecond) {
    if (widthOfFirst > 0) minWidthOne = widthOfFirst;
    if (widthOfSecond > 0) minWidthTwo = widthOfSecond;
}

void PanelPair::setMinHeight(int heightOfFirst, int heightOfSecond) {
    if (heightOfFirst > 0) minHeightOne = heightOfFirst;
    if (heightOfSecond > 0) minHeightTwo = heightOfSecond;
}

void PanelPair::setMaxWidth(int widthOfFirst, int widthOfSecond) {
    if (widthOfFirst > 0) maxWidthOne = widthOfFirst;
    if (widthOfSecond > 0) maxWidthTwo = widthOfSecond;
}

void PanelPair::setMaxHeight(int heightOfFirst, int heightOfSecond) {
    if (heightOfFirst > 0) maxHeightOne = heightOfFirst;
    if (heightOfSecond > 0) maxHeightTwo = heightOfSecond;
}
