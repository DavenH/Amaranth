#include "TabbedSelector.h"
#include "../../App/SingletonRepo.h"

TabbedSelector::TabbedSelector(SingletonRepo* repo) :
        SingletonAccessor (repo, "TabbedSelector")
    ,   hoveredTab        (0)
    ,   selectedTab       (0)
    ,   tabHeight         (1) {
}

void TabbedSelector::paint(Graphics& graphics) {
    StringArray names;
    for (const auto& tab : tabs) {
        names.add(tab.name);
    }
    TabbedSelectorPresentation::paint(graphics,
            TabbedSelectorPresentation::frame(presentationGeometry(), names, selectedTab, hoveredTab));
}

TabbedSelectorPresentation::Geometry TabbedSelector::presentationGeometry() const {
    return { getWidth(), getHeight(), int(tabs.size()), tabHeight };
}

void TabbedSelector::mouseExit(const MouseEvent& e) {
    hoveredTab = -1;
    repaint();
}

void TabbedSelector::mouseMove(const MouseEvent& e) {
    const int lastHover = hoveredTab;
    updateTabUnderMouse(e);
    if (hoveredTab < 0) {
        return;
    }
    if (lastHover != hoveredTab) {
        repo->getConsole().updateAll(tabs[hoveredTab].shortcutKey, tabs[hoveredTab].name,
                                    MouseUsage(true, false, false, false));
        repaint();
    }
}

void TabbedSelector::updateTabUnderMouse(const MouseEvent& e) {
    hoveredTab = TabbedSelectorPresentation::hitTest(presentationGeometry(), e.getPosition());
}

void TabbedSelector::mouseDown(const MouseEvent& e) {
    if (!e.mods.isLeftButtonDown()) {
        return;
    }
    updateTabUnderMouse(e);
    selectedTab = hoveredTab;
    if (!isPositiveAndBelow(selectedTab, int(tabs.size()))) {
        return;
    }
    callListeners(tabs[selectedTab].callbackComponent);
    repaint();
}

void TabbedSelector::selectTab(int tab) {
    if (!isPositiveAndBelow(tab, int(tabs.size()))) {
        return;
    }
    selectedTab = tab;
    callListeners(tabs[selectedTab].callbackComponent);
    repaint();
}

void TabbedSelector::callListeners(Bounded* selected) {
    for (auto* listener : listeners) {
        listener->tabSelected(this, selected);
    }
}

void TabbedSelector::addTab(const String& name, Bounded* callbackComponent, const String& keys) {
    tabs.push_back({ name.toUpperCase(), keys, callbackComponent });
}

void TabbedSelector::resized() {
    tabHeight = TabbedSelectorPresentation::geometry(getWidth(), getHeight(), int(tabs.size())).tabHeight;
}

void TabbedSelector::addListener(Listener* listener) {
    listeners.add(listener);
}

void TabbedSelector::setSelectedTab(int tab) {
    jassert(isPositiveAndBelow(tab, int(tabs.size())));
    selectedTab = tab;
    repaint();
}

String TabbedSelector::getTabName(int index) const {
    return isPositiveAndBelow(index, int(tabs.size())) ? tabs[index].name : String();
}

Rectangle<int> TabbedSelector::getTabBounds(int index) const {
    return TabbedSelectorPresentation::tabBounds(presentationGeometry(), index);
}
