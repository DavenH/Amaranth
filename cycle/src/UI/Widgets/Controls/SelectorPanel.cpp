#include <UI/MiscGraphics.h>
#include <UI/Presentation/SelectorPresentation.h>
#include <UI/IConsole.h>
#include <App/SingletonAccessor.h>

#include "SelectorPanel.h"
#include "../../Panels/Console.h"
#include <Definitions.h>
#include <App/SingletonRepo.h>
#include <Util/Util.h>

SelectorPanel::SelectorPanel(SingletonRepo* repo) :
        SingletonAccessor (repo, "SelectorPanel")
    ,   currentIndex      (0) {
    setRepaintsOnMouseActivity(true);
    setMouseCursor(MouseCursor::UpDownResizeCursor);

    itemName = "Layer";
    neverCollapsed = true;
    const auto cell = SelectorPresentation::arrowAtlasCell();
    arrowImg = getObj(MiscGraphics).getIcon(cell.x, cell.y);
}

int SelectorPanel::getExpandedSize() const {
    return SelectorPresentation::expandedSize;
}

int SelectorPanel::getCollapsedSize() const {
    return getExpandedSize();
}

void SelectorPanel::paint(Graphics& g) {
    const int candidate = currentIndex + inputState.indexDragged;
    const int count = getSize();
    auto labels = SelectorPresentation::labels(getLocalBounds(), candidate, count, 0);
    const Font font(FontOptions(labels.currentHeight));
    labels = SelectorPresentation::labels(getLocalBounds(), candidate, count,
            int(Util::getStringWidth(font, labels.current)));
    g.setFont(font);
    g.setColour(labels.currentInk);
    g.drawSingleLineText(labels.current, labels.currentBaseline.x, labels.currentBaseline.y);
    g.setFont(*getObj(MiscGraphics).getSilkscreen());
    g.setColour(labels.totalInk);
    g.drawSingleLineText(labels.total, labels.totalBaseline.x, labels.totalBaseline.y);

    const auto frame = SelectorPresentation::frame(getLocalBounds());
    const auto top = arrowImg.getClippedImage(SelectorPresentation::topArrowSource());
    const auto bottom = arrowImg.getClippedImage(SelectorPresentation::bottomArrowSource());
    g.setColour(Colours::white);
    g.drawImageAt(top, frame.topArrow.getX(), frame.topArrow.getY());
    g.drawImageAt(bottom, frame.bottomArrow.getX(), frame.bottomArrow.getY());
}

void SelectorPanel::mouseEnter(const MouseEvent& e) {
    const int listSize = getSize();
    const String message = itemName + " " + String(currentIndex + 1) + " of " + String(listSize);

    getObj(Console).updateAll(message, String(), MouseUsage(true, true, false, false));
}

void SelectorPanel::mouseDrag(const MouseEvent& e) {
    if (e.mods.isLeftButtonDown()) {
        SelectorInput::drag(inputState, currentIndex, getSize(), e.getDistanceFromDragStartY());
        publishPreview();
    }
}

void SelectorPanel::mouseDown(const MouseEvent& e) {
    if (e.mods.isLeftButtonDown()) {
        currentIndex = getCurrentIndexExternal();
    } else if (e.mods.isRightButtonDown()) {
        menu.clear();

        for (int index = 0; index < getSize(); ++index) {
            menu.addItem(index + 1, String(index + 1), true, false);
        }

        SafePointer safeThis(this);
        const auto click = e.getScreenPosition();
        const auto options = PopupMenu::Options().withTargetComponent(this)
                .withTargetScreenArea({ click.x, click.y, 1, 1 });
        menu.showMenuAsync(options, [safeThis](int id) {
            if (safeThis == nullptr || id <= 0) {
                return;
            }

            safeThis->clickedOnRow(id - 1);
        });
    }
}

void SelectorPanel::mouseUp(const MouseEvent& e) {
    doSelectionChange();
}

void SelectorPanel::clickedOnRow(int row) {
    constrainIndex(row);
    currentIndex = row;

    rowClicked(row);
    selectionChanged();
    repaint();
}

void SelectorPanel::resized() {
    const auto frame = SelectorPresentation::frame(getLocalBounds());
    prevRect = frame.previousRegion;
    nextRect = frame.nextRegion;
}

void SelectorPanel::setBoundsDelegate(int x, int y, int w, int h) {
    setBounds(x, y, w, h);
}

Rectangle<int> SelectorPanel::getBoundsInParentDelegate() const {
    return getBoundsInParent();
}

int SelectorPanel::getXDelegate() {
    return getX();
}

int SelectorPanel::getYDelegate() {
    return getY();
}

void SelectorPanel::refresh(bool forceUpdate) {
    const int oldCurrent = currentIndex;
    currentIndex = getCurrentIndexExternal();
    repaint();

    if (oldCurrent != currentIndex || forceUpdate) {
        selectionChanged();
    }
}

void SelectorPanel::constrainIndex(int& num) {
    num = SelectorInput::constrainedIndex(num, getSize());
}

void SelectorPanel::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    const auto offset = SelectorInput::wheelOffset(inputState, wheel.deltaY, wheel.isInertial, getWheelStepThreshold());
    if (offset.has_value()) {
        draggedListIndex(*offset);
        doSelectionChange();
    }
}

void SelectorPanel::draggedListIndex(int index) {
    SelectorInput::preview(inputState, currentIndex, getSize(), index);
    publishPreview();
}

void SelectorPanel::publishPreview() {
    showConsoleMsg(String("Current ") + itemName + " " + String(currentIndex + inputState.indexDragged + 1));
    repaint();
}

void SelectorPanel::doSelectionChange() {
    const auto selected = SelectorInput::release(inputState, currentIndex, getSize());
    if (selected.has_value()) {
        currentIndex = *selected;
        rowClicked(currentIndex);
        selectionChanged();
    }
}

void SelectorPanel::reset() {
    currentIndex = 0;
    repaint();
}
