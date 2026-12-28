import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Flickable {
    id: pane
    objectName: "qualitySettingsViewport"
    required property var model
    required property real dialogHeight
    readonly property alias frame: content.frame
    readonly property bool choicePopupOpen: {
        for (let index = 0; index < choices.count; ++index) {
            const selector = choices.itemAt(index);
            if (selector && selector.popup.visible) {
                return true;
            }
        }
        return false;
    }

    function focusInitialControl() {
        choices.itemAt(0).forceActiveFocus(Qt.PopupFocusReason);
    }
    contentWidth: Math.max(width, model.preferredSize.width - 2)
    contentHeight: Math.max(height, 469)
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

    Item {
        id: content
        width: pane.contentWidth
        height: pane.contentHeight
        readonly property var frame: pane.model.layout(width, height)

        component Label: NativeText {
            required property rect bounds
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            color: "#c2c2c2"
            leftPadding: 5
            rightPadding: 5
            topPadding: 1
            bottomPadding: 1
            verticalAlignment: Text.AlignVCenter
        }
        Label {
            bounds: content.frame.audio
            text: pane.model.captions.audio
            color: "#e0e0e0"
            font.pixelSize: 18
        }
        Label {
            bounds: content.frame.modulation
            text: pane.model.captions.modulation
            color: "#e0e0e0"
            font.pixelSize: 18
        }
        Label {
            bounds: content.frame.realtime
            text: pane.model.captions.realtime
            color: "#adadad"
            font.pixelSize: 15
        }
        Label {
            bounds: content.frame.render
            text: pane.model.captions.render
            color: "#adadad"
            font.pixelSize: 15
        }
        Repeater {
            model: pane.model.captions.labels
            delegate: Label {
                required property int index
                required property string modelData
                bounds: content.frame.labels[index]
                text: modelData
                horizontalAlignment: Text.AlignRight
            }
        }

        Repeater {
            id: choices
            model: pane.model.controls
            delegate: SettingsChoice {
                required property var modelData
                readonly property rect bounds: content.frame.controls[modelData.control]
                objectName: modelData.name
                x: bounds.x
                y: bounds.y
                width: bounds.width
                height: bounds.height
                choiceOwner: pane.model
                choices: modelData.choices
                selectedItem: pane.model.selectedItems[String(modelData.control)]
                commit: function(token, item) { return pane.model.choose(token, item); }
                popupAvailableHeight: pane.dialogHeight
                popupBorder: content.frame.popupBorder
                Accessible.name: modelData.name.replace("quality", "").replace(/([A-Z])/g, " $1").trim()
            }
        }
        CheckBox {
            id: smoothing
            objectName: "qualitySmoothing"
            property string choiceToken: ""
            readonly property rect bounds: content.frame.smoothing
            x: bounds.x - 4
            y: bounds.y - 6
            width: bounds.width + 8
            height: bounds.height + 12
            checked: pane.model.smoothing
            Accessible.name: pane.model.captions.labels[3]
            focusPolicy: Qt.StrongFocus
            onPressed: choiceToken = pane.model.captureChoice()
            onCanceled: {
                pane.model.retireChoice(choiceToken);
                choiceToken = "";
            }
            onClicked: {
                const token = choiceToken;
                choiceToken = "";
                pane.model.toggleSmoothing(token);
                checked = Qt.binding(function() { return pane.model.smoothing; });
            }
            contentItem: Item {}
            indicator: TickBoxItem {
                objectName: "qualitySmoothingTick"
                x: 4
                y: 6
                width: 22
                height: 22
                tickBounds: content.frame.smoothingTick
                ticked: smoothing.checked
                Rectangle {
                    anchors.fill: parent
                    color: "transparent"
                    border.width: smoothing.visualFocus ? 1 : 0
                    border.color: "#c2c2c2"
                }
            }
        }
    }
}
