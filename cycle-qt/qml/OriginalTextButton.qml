import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Button {
    id: control
    implicitWidth: 110
    implicitHeight: 26
    padding: 0
    horizontalPadding: 0
    hoverEnabled: true
    background: TextButtonItem {
        hovered: control.hovered
        focused: control.activeFocus
    }
    contentItem: NativeText {
        text: control.text
        leftPadding: 5
        rightPadding: 5
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: 14
        color: control.enabled ? "#d3d3d3" : "#808080"
    }
}
