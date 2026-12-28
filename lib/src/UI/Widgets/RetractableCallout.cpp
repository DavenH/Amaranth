#include "RetractableCallout.h"
#include "../MiscGraphics.h"
#include "../Presentation/CalloutPresentation.h"

RetractableCallout::RetractableCallout(
    const vector<Component*>& _icons,
    PulloutComponent* _pullout,
    bool _horz) {
    horz = _horz;
    icons = _icons;
    pullout = _pullout;

    alwaysCollapsed = false;
}

void RetractableCallout::paint(Graphics& g) {
}

void RetractableCallout::paintOverChildren(Graphics& g) {
}

void RetractableCallout::resized() {
    std::vector<Rectangle<int>> previous;
    for (const auto* icon : icons) {
        previous.push_back(icon->getBounds());
    }
    const auto frame = CalloutPresentation::frame(getWidth(), getHeight(), horz, alwaysCollapsed, previous);
    if (frame.retracted) {
        for (auto& icon : icons) {
            removeChildComponent(icon);
        }

        if (!isParentOf(pullout)) {
            addAndMakeVisible(pullout);
        }

        pullout->setBounds(frame.pullout);
    } else {
        if (isParentOf(pullout)) {
            removeChildComponent(pullout);
        }

        for (auto& icon : icons) {
            removeChildComponent(icon);
        }

        for (std::size_t index = 0; index < icons.size(); ++index) {
            auto* icon = icons[index];
            addAndMakeVisible(icon);
            icon->setBounds(frame.icons[index]);
        }
    }
}

void RetractableCallout::moved() {
    pullout->moved();
}

int RetractableCallout::getExpandedSize() const {
    return CalloutPresentation::expandedSize(int(icons.size()), isAlwaysCollapsed());
}

int RetractableCallout::getCollapsedSize() const {
    return CalloutPresentation::collapsedSize();
}

bool RetractableCallout::isCollapsed() {
    return CalloutPresentation::isCollapsed(getWidth(), getHeight(), int(icons.size()), horz, alwaysCollapsed);
}

void RetractableCallout::setAlwaysCollapsed(bool shouldBe) {
    alwaysCollapsed = shouldBe;
}

void RetractableCallout::setBoundsDelegate(int x, int y, int w, int h) {
    setBounds(x, y, w, h);
}

Rectangle<int> RetractableCallout::getBoundsInParentDelegate() const {
    return getBoundsInParent();
}

int RetractableCallout::getXDelegate() {
    return getX();
}

int RetractableCallout::getYDelegate() {
    return getY();
}
