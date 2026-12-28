import QtQuick
import Cycle.Native 1.0

// Literal press-target transport shared by source and Guide command buttons.
CycleIconButton {
    id: button
    required property var model
    required property rect bounds
    property var capturedModel: null
    property var capturedTarget: null
    property bool applicable: model !== null && model.valid
    signal targetCaptured(var owner)
    signal targetSubmitted(var owner, var target)

    x: bounds.x
    y: bounds.y
    width: bounds.width
    height: bounds.height
    enabled: applicable

    function captureEdit() {
        capturedModel = model;
        targetCaptured(capturedModel);
        capturedTarget = capturedModel ? capturedModel.captureTarget() : null;
    }
    function discardEdit() {
        capturedTarget = null;
        capturedModel = null;
    }
    function submitEdit() {
        const owner = capturedModel;
        const target = capturedTarget;
        discardEdit();
        if (owner && target) {
            targetSubmitted(owner, target);
        }
    }
    function activateFromKey() {
        captureEdit();
        submitEdit();
    }
    onPressedChanged: {
        if (pressed && capturedTarget === null) {
            captureEdit();
        }
    }
    onCanceled: discardEdit()
    onClicked: submitEdit()
    Keys.onReturnPressed: activateFromKey()
    Keys.onEnterPressed: activateFromKey()

    contentItem: IconButtonItem {
        iconCell: button.iconCell
        applicable: button.applicable
        highlit: button.checked
        hovered: button.hovered
        pressed: button.down
    }
    background: Rectangle {
        color: "transparent"
        radius: 2
        border.color: "#b3b3b3"
        visible: button.visualFocus
    }
}
