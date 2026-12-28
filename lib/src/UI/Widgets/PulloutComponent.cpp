#include <iostream>
#include "PulloutComponent.h"

#include <Definitions.h>
#include <App/SingletonRepo.h>

#include "../MiscGraphics.h"
#include "../../Util/Util.h"

using std::cout;
using std::endl;

BoxComp::BoxComp() :
        delegator(this, this), horz(true), backgroundOpacity(0.5f) {
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void BoxComp::setPulloutComponent(PulloutComponent* pullout) {
    this->pullout = pullout;
}

void BoxComp::paint(Graphics& g) {
    CalloutPresentation::paintPopup(g, CalloutPresentation::popupStyle(getWidth(), getHeight(), horz, backgroundOpacity));
}

void BoxComp::setHorizontal(bool isHorizontal) {
    horz = isHorizontal;
}

void BoxComp::mouseEnter(const MouseEvent& e) {
#ifndef JUCE_MAC
//  if(e.originalComponent == this)
    enterDlg();
#endif
}

void BoxComp::mouseExit(const MouseEvent& e) {
#ifndef JUCE_MAC
//  if(e.originalComponent == this)
    exitDlg();
#endif
}

void BoxComp::enterDlg() {
    setMouseCursor(MouseCursor::PointingHandCursor);
    pullout->applyInteraction(CalloutPresentation::Event::PopupEntered);
}

void BoxComp::exitDlg() {
    pullout->applyInteraction(CalloutPresentation::Event::PopupExited);
}

void BoxComp::addAll(vector<Component*>& _buttons) {
    this->buttons = _buttons;
    for (auto & button : buttons) {
        addAndMakeVisible(button);
        button->addMouseListener(this, true);
    }
    layoutButtons();
}

void BoxComp::visibilityChanged() {
    if (isVisible()) {
        for (auto& button : buttons) {
            if (!isParentOf(button)) {
                addAndMakeVisible(button);
            }
        }
        layoutButtons();
    } else {
        for (auto& button : buttons) {
            if (isParentOf(button))
                removeChildComponent(button);
        }
    }
}

void BoxComp::layoutButtons() {
    const auto frame = CalloutPresentation::popup(int(buttons.size()), horz);
    for (std::size_t index = 0; index < buttons.size(); ++index) {
        buttons[index]->setBounds(frame.icons[index]);
    }
}

void BoxComp::timerCallback() {
    pullout->applyInteraction(CalloutPresentation::Event::HideTimeout);
}

PulloutComponent::PulloutComponent(
        Image image,
        vector<Component*>& buttons,
        SingletonRepo* repo,
        bool horz) :
        SingletonAccessor(repo, "PulloutComponent")
    ,   img(image)
    ,   horz(horz) {
    popup.setPulloutComponent(this);
    miscGraphics = &getObj(MiscGraphics);
    miscGraphics->addPulloutIcon(img, horz);

    popup.setHorizontal(horz);
    popup.addAll(buttons);
    popup.setAlwaysOnTop(true);

    const auto bounds = CalloutPresentation::popup(int(buttons.size()), horz);
    popup.setSize(bounds.size.x, bounds.size.y);
}

void PulloutComponent::paint(Graphics& g) {
    g.setOpacity(1.f);
    g.drawImageAt(img, 0, 0);

    const auto cell = CalloutPresentation::pulloutCell(horz);
    Image pullout = miscGraphics->getIcon(cell.x, cell.y);

    g.drawImageAt(pullout, 0, 0);
}

void PulloutComponent::mouseEnter(const MouseEvent& e) {
    applyInteraction(CalloutPresentation::Event::TriggerEntered);
}

void PulloutComponent::mouseExit(const MouseEvent& e) {
    applyInteraction(CalloutPresentation::Event::TriggerExited);
}

Image& PulloutComponent::getImage() {
    return img;
}

void PulloutComponent::removedFromDesktop() {
}

void PulloutComponent::resized() {
    const auto frame = CalloutPresentation::popup(int(popup.buttons.size()), horz);
    popup.setTopLeftPosition(getScreenPosition() + frame.offset);
}

void PulloutComponent::moved() {
}

void PulloutComponent::removeBoxFromDesktop() {
    applyInteraction(CalloutPresentation::Event::Closed);
}

void PulloutComponent::applyInteraction(CalloutPresentation::Event event) {
    interaction = CalloutPresentation::update(interaction, event);
    if (event == CalloutPresentation::Event::TriggerEntered) {
        const auto frame = CalloutPresentation::popup(int(popup.buttons.size()), horz);
        popup.setTopLeftPosition(getScreenPosition() + frame.offset);
        popup.addToDesktop(ComponentPeer::windowIsTemporary);
        popup.setVisible(true);
    } else if (!interaction.visible) {
        popup.setVisible(false);
        popup.removeFromDesktop();
    }
    if (interaction.hidePending) {
        popup.startTimer(CalloutPresentation::hideDelayMs);
    } else {
        popup.stopTimer();
    }
    if (event == CalloutPresentation::Event::HideTimeout) {
        removedFromDesktop();
    }
}
