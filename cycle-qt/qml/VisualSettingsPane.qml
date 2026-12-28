import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Flickable {
    id: pane
    objectName: "visualSettingsViewport"
    required property var model
    readonly property alias frame: content.frame
    contentWidth: Math.max(width, model.windowFacts.minimumWidth - 2)
    contentHeight: Math.max(height, model.minimumContentHeight)
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

    function focusInitialControl() {
        snap.forceActiveFocus(Qt.PopupFocusReason);
    }

    Item {
        id: content
        width: pane.contentWidth
        height: pane.contentHeight
        readonly property var frame: pane.model.layout(width, height)

        component Heading: NativeText {
            required property rect bounds
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            leftPadding: 5
            rightPadding: 5
            topPadding: 1
            bottomPadding: 1
            font.pixelSize: 15
            font.bold: true
            color: "#e0e0e0"
            verticalAlignment: Text.AlignVCenter
        }
        Heading {
            bounds: content.frame.editing
            text: pane.model.captions.editing
        }
        Heading {
            bounds: content.frame.input
            text: pane.model.captions.input
        }

        component Preference: CheckBox {
            id: check
            required property int row
            readonly property rect bounds: content.frame.controls[row]
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            text: pane.model.captions.labels[row]
            focusPolicy: Qt.StrongFocus
            padding: 0
            leftPadding: content.frame.textInset
            spacing: 0
            Accessible.name: text
            contentItem: NativeText {
                text: check.text
                color: "#c2c2c2"
                verticalAlignment: Text.AlignVCenter
            }
            indicator: TickBoxItem {
                width: 22
                height: check.height
                tickBounds: content.frame.tick
                ticked: check.checked
            }
            background: Rectangle {
                color: "transparent"
                border.width: check.visualFocus ? 1 : 0
                border.color: "#c2c2c2"
            }
        }
        Preference {
            id: snap
            objectName: "visualSnapToGrid"
            row: 0
            checked: pane.model.snapToGrid
            onClicked: {
                pane.model.setSnapToGrid(checked);
                checked = Qt.binding(function() { return pane.model.snapToGrid; });
            }
        }
        Preference {
            objectName: "visualPreventLineCollisions"
            row: 1
            checked: pane.model.preventLineCollisions
            onClicked: {
                pane.model.setPreventLineCollisions(checked);
                checked = Qt.binding(function() { return pane.model.preventLineCollisions; });
            }
        }
        Preference {
            objectName: "visualUpdateGraphicsDuringDrags"
            row: 2
            checked: pane.model.updateGraphicsDuringDrags
            onClicked: {
                pane.model.setUpdateGraphicsDuringDrags(checked);
                checked = Qt.binding(function() { return pane.model.updateGraphicsDuringDrags; });
            }
        }
        Preference {
            objectName: "visualSelectWithRightClick"
            row: 3
            checked: pane.model.selectWithRightClick
            onClicked: {
                pane.model.setSelectWithRightClick(checked);
                checked = Qt.binding(function() { return pane.model.selectWithRightClick; });
            }
        }
        Preference {
            objectName: "visualNativeFileDialogs"
            row: 4
            checked: pane.model.nativeFileDialogs
            onClicked: {
                pane.model.setNativeFileDialogs(checked);
                checked = Qt.binding(function() { return pane.model.nativeFileDialogs; });
            }
        }
    }
}
