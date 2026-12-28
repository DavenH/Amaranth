#include <utility>

#include "Dragger.h"

#include "PanelPair.h"
#include "../IConsole.h"
#include "../../App/SingletonRepo.h"

Dragger::Dragger(SingletonRepo* repo) : SingletonAccessor(repo, "Dragger") {
}

void Dragger::mouseDown(const MouseEvent& e) {
    listeners.call(&Listener::dragStarted);

    const bool sideBySide = orientation == DraggerPresentation::Orientation::SideBySide;
    const int firstExtent = sideBySide ? pair->one->getWidth() : pair->one->getHeight();
    const int secondExtent = sideBySide ? pair->two->getWidth() : pair->two->getHeight();
    gesture.begin(firstExtent, secondExtent);
}

void Dragger::mouseEnter(const MouseEvent& e) {
    repo->getConsole().updateAll(String(), String(), MouseUsage(true));
}

void Dragger::mouseDrag(const MouseEvent& e) {
    update(orientation == DraggerPresentation::Orientation::SideBySide
                   ? e.getDistanceFromDragStartX() : e.getDistanceFromDragStartY());
}

void Dragger::mouseUp(const MouseEvent& e) {
    listeners.call(&Listener::dragEnded);
}

void Dragger::paint(Graphics& g) {
    DraggerPresentation::paint(g, presentation);
}

void Dragger::update(int diff) {
    const auto input = portionInput;
    const float portion = gesture.portion(diff);
    if (input) {
        input(portion);
    } else {
        pair->setPortion(portion);
        pair->resized();
    }
}

void Dragger::setPortionInput(std::function<void(float)> input) {
    portionInput = std::move(input);
}

void Dragger::resized() {
    presentation = DraggerPresentation::frame(getWidth(), getHeight(), orientation);
}

void Dragger::setPanelPair(PanelPair* pair) {
    this->pair = pair;
    orientation = pair->sideBySide ? DraggerPresentation::Orientation::SideBySide
                                  : DraggerPresentation::Orientation::Stacked;

    setMouseCursor(pair->sideBySide ? MouseCursor::LeftRightResizeCursor : MouseCursor::UpDownResizeCursor);
}
