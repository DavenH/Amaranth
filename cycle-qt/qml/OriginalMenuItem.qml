import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

MenuItem {
    id: control
    property string description: ""
    property string shortcutText: ""
    signal feedback(string text, var hints)

    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight
    padding: 0
    hoverEnabled: true
    contentItem: Item {}
    indicator: Item {}
    arrow: Item {}
    background: PopupMenuRowItem {
        id: row
        text: control.text
        shortcutText: control.shortcutText
        enabled: control.enabled
        highlighted: control.highlighted
        ticked: control.checked
        hasSubMenu: control.subMenu !== null
    }

    function reportFeedback() {
        feedback(description.length ? description : text, {
            keys: shortcutText, left: enabled, right: false, scroll: false, middle: false
        });
    }
    onHighlightedChanged: {
        if (highlighted) {
            reportFeedback();
        }
    }
    onActiveFocusChanged: {
        if (activeFocus) {
            reportFeedback();
        }
    }
}
