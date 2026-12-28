#include "TwoStateButton.h"
#include "../Presentation/TwoStateButtonPresentation.h"
#include "../MiscGraphics.h"
#include "../../Definitions.h"
#include "../../App/SingletonRepo.h"

TwoStateButton::TwoStateButton(int x1, int y1, int x2, int y2,
                               Listener* listener,
                               SingletonRepo* repo,
                               const String& msgA, const String& keyA,
                               const String& msgB, const String& keyB) : IconButton(x1, y1, listener, repo, msgA, keyA),
                                                                         state(First),
                                                                         secondMessage(msgB),
                                                                         secondKey(keyB) {
    second = getObj(MiscGraphics).getIcon(x2, y2);
}

TwoStateButton::~TwoStateButton() {
    second = Image();
}

void TwoStateButton::paintButton(Graphics& g, bool mouseOver, bool buttonDown) {
    const auto pass = TwoStateButtonPresentation::calculate({ getWidth(), getHeight(),
            { neut.getWidth(), neut.getHeight() }, { second.getWidth(), second.getHeight() }, state });
    const auto& image = pass.image == TwoStateButtonPresentation::ImageRole::First ? neut : second;
    const auto& destination = pass.destination;
    const auto& source = pass.source;
    g.drawImage(image, destination.getX(), destination.getY(), destination.getWidth(), destination.getHeight(),
                source.getX(), source.getY(), source.getWidth(), source.getHeight());
}

void TwoStateButton::setState(int state) {
    this->state = state;
    message = state == First ? message : secondMessage;
    keys = state == First ? keys : secondKey;
    repaint();
}

void TwoStateButton::mouseDown(const MouseEvent& e) {
    if(! e.mods.isLeftButtonDown()) {
        return;
    }

    toggle();

    IconButton::mouseDown(e);
}

void TwoStateButton::toggle() {
    state = (state == First) ? Second : First;
    message = state == First ? message : secondMessage;
    keys = state == First ? keys : secondKey;

    repaint();
}

void TwoStateButton::setMessages(String one, String key1, String two, String key2) {
    message = one;
    secondMessage = two;
    keys = key1;
    secondKey = key2;
}

bool TwoStateButton::isFirstState() const {
    return state == First;
}
