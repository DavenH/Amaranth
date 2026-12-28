import QtQuick
import Cycle.Native 1.0

Item {
    id: rail
    objectName: "collapsedBottomRail"
    required property CycleLayoutItem model
    readonly property rect bounds: model ? model.bottomTabBounds : Qt.rect(0, 0, 0, 0)
    signal presetsRequested()
    signal feedback(string text, var hints)

    x: bounds.x
    y: bounds.y
    width: Math.max(0, bounds.width)
    height: Math.max(0, bounds.height)
    visible: bounds.width > 0 && bounds.height > 0

    TabbedSelectorItem {
        id: selector
        objectName: "bottomTabbedSelector"
        anchors.fill: parent
        tabs: ["WAVEFORM", "EFFECTS", "PRESETS"]
        legibleText: true
        selectedTab: rail.model ? rail.model.bottomSelection : 0

        onTabActivated: function(index) {
            if (index === 2) {
                rail.presetsRequested();
            } else if (rail.model) {
                rail.model.selectBottom(index);
            }
        }
        onHoveredTabChanged: {
            if (hoveredTab >= 0) {
                rail.feedback(tabs[hoveredTab], {
                    keys: "", left: true, right: false, scroll: false, middle: false
                });
            }
        }
    }
}
