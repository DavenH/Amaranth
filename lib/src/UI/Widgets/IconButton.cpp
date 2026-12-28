#include <utility>

#include "IconButton.h"

#include <Definitions.h>
#include <UI/Presentation/IconButtonPresentation.h>

#include "../MiscGraphics.h"
#include "../IConsole.h"
#include "../../Util/Util.h"
#include "../../App/SingletonRepo.h"

namespace {

IconButtonPresentation::Input presentationInput(const IconButton& button, const Image& image, bool mouseOver, bool buttonDown) {
    return { button.getWidth(), button.getHeight(), image.getWidth(), image.getHeight(),
             button.isApplicable(), button.isHighlit(), button.getIsPowered(), mouseOver, buttonDown, button.getPendingItems() };
}

}

IconButton::IconButton(int x, int y,
                       Listener* listener,
                       SingletonRepo* repo,
                       String overMsg,
                       String cmdMsg,
                       String naMsg)
    :   Button(String())
    ,   SingletonAccessor(repo, String())
    ,   mouseScrollApplicable(false)
    ,   applicable      (true)
    ,   isPowered       (false)
    ,   highlit         (false)
    ,   pendingNumber   (0)
    ,   collapsedSize   (24)
    ,   expandedSize    (24)
    ,   message         (std::move(overMsg))
    ,   keys            (std::move(cmdMsg))
    ,   naMessage       (std::move(naMsg)) {
    neut = getObj(MiscGraphics).getIcon(x, y);

    addListener(listener);
    setMouseCursor(MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus(false);
}

IconButton::IconButton(Image image, SingletonRepo* repo)
    :   Button(String())
    ,   SingletonAccessor(repo, String())
    ,   applicable      (true)
    ,   highlit         (false)
    ,   isPowered       (false)
    ,   pendingNumber   (0)
    ,   collapsedSize   (24)
    ,   expandedSize    (24)
    ,   neut            (std::move(image)) {
    setMouseCursor(MouseCursor::PointingHandCursor);
}

IconButton::~IconButton() {
    neut = Image();
}

bool IconButton::setHighlit(bool highlit) {
    if (Util::assignAndWereDifferent(this->highlit, highlit)) {
        repaint();
        return true;
    }

    return false;
}

void IconButton::setMessages(String mouseOverMessage, String keys) {
    message = std::move(mouseOverMessage);
    this->keys = std::move(keys);
}

void IconButton::paintButton(Graphics& g, bool mouseOver, bool buttonDown) {
    const auto pass = IconButtonPresentation::calculate(presentationInput(*this, neut, mouseOver, buttonDown));
    if (pass.highlight.visible) {
        const auto& tint = pass.highlight;
        g.setGradientFill(ColourGradient(tint.inner, tint.centre.x, tint.centre.y,
                                         tint.outer, tint.edge.x, tint.edge.y, true));
        g.setOpacity(tint.opacity);
        g.fillRoundedRectangle(tint.bounds, tint.cornerRadius);
        g.setOpacity(1.f);
    }
    if (pass.effect.kind != IconButtonPresentation::EffectKind::None) {
        getObj(MiscGraphics).applyIconButtonEffect(g, neut, pass.effect);
    }
    g.setOpacity(pass.image.opacity);
    g.drawImage(neut, pass.image.bounds.getX(), pass.image.bounds.getY(),
                pass.image.bounds.getWidth(), pass.image.bounds.getHeight(), 0, 0, neut.getWidth(), neut.getHeight());
    if (pass.power.visible) {
        g.setColour(pass.power.ink);
        const auto bounds = pass.power.bounds;
        g.fillEllipse(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight());
    }
}

void IconButton::paintOutline(Graphics& g, bool mouseOver, bool buttonDown) {
    const auto pass = IconButtonPresentation::outline(getWidth(), getHeight());
    g.setColour(pass.ink);
    g.strokePath(pass.path, PathStrokeType(pass.thickness),
                 AffineTransform::translation(pass.translation.x, pass.translation.y));
}

void IconButton::mouseEnter(const MouseEvent& e) {
    repo->getConsole().updateAll(keys, applicable ? message : naMessage,
                                 MouseUsage(true, false, mouseScrollApplicable, false));

    Button::mouseEnter(e);
}

void IconButton::mouseDrag(const MouseEvent& e) {
    if (e.mods.isRightButtonDown())
        return;

    if (applicable) {
        Button::mouseDrag(e);
    } else {
        showConsoleMsg(naMessage);
    }
}

void IconButton::mouseDown(const MouseEvent& e) {
    if (!e.mods.isLeftButtonDown()) {
        return;
    }

    if (applicable) {
        Button::mouseDown(e);
    } else {
        showConsoleMsg(naMessage);
    }
}

void IconButton::setApplicable(bool applicable) {
    if (applicable == this->applicable)
        return;

    this->applicable = applicable;
//  setEnabled(applicable);

    repaint();
}
