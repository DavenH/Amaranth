import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import Cycle.Native 1.0

T.Button {
    id: control

    property point iconCell
    property string helpText
    signal feedback(string text, var hints)

    function reportFeedback() {
        feedback(helpText, {
            keys: "", left: true, right: false, scroll: false, middle: false
        });
    }
    onHoveredChanged: {
        if (hovered) {
            reportFeedback();
        }
    }
    onActiveFocusChanged: {
        if (activeFocus) {
            reportFeedback();
        }
    }

    implicitWidth: 24
    implicitHeight: 24
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: helpText
    background: null
    contentItem: IconButtonItem {
        iconCell: control.iconCell
        highlit: control.checked
        hovered: control.hovered
        pressed: control.down
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    ToolTip.visible: hovered
    ToolTip.delay: 800
    ToolTip.text: helpText
}
