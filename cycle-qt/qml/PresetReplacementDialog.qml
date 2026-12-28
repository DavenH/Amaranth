import QtQuick
import QtQuick.Controls.Basic

Dialog {
    id: root
    required property var controller
    property bool reverting: false
    property var scope: null

    function openRequest(token) {
        scope = { owner: controller, token: token, title: controller.confirmationTitle,
                  message: controller.confirmationMessage, saveText: controller.saveActionText,
                  dontSaveText: controller.dontSaveActionText, cancelText: controller.cancelActionText,
                  revertText: controller.revertActionText };
        open();
    }
    function accepts(context) {
        return !!context && !!controller && context.owner === controller && controller.confirmationPending
                && context.token === controller.requestToken && !controller.waitingForSave;
    }

    anchors.centerIn: parent
    width: 380
    padding: 12
    modal: true
    title: scope ? scope.title : ""
    closePolicy: Popup.CloseOnEscape
    background: Rectangle {
        color: "#242424"
        border.color: "#555555"
    }
    header: NativeText {
        text: root.title
        padding: 12
        color: "#d3d3d3"
        font.pixelSize: 14
        font.bold: true
    }
    contentItem: NativeText {
        text: root.scope ? root.scope.message : ""
        wrapMode: Text.WordWrap
        color: "#d3d3d3"
    }
    footer: Item {
        implicitHeight: 50
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            ScopedTextButton {
                objectName: "discardSaveButton"
                visible: !root.reverting
                implicitWidth: 100
                text: root.scope ? root.scope.saveText : ""
                scope: root.scope
                accepts: root.accepts
                onSubmitted: function(context) { context.owner.requestSave(context.token); }
            }
            ScopedTextButton {
                objectName: "discardDontSaveButton"
                visible: !root.reverting
                implicitWidth: 100
                text: root.scope ? root.scope.dontSaveText : ""
                scope: root.scope
                accepts: root.accepts
                onSubmitted: function(context) { context.owner.confirmDiscard(context.token); }
            }
            ScopedTextButton {
                objectName: root.reverting ? "revertCancelButton" : "discardCancelButton"
                implicitWidth: 100
                text: root.scope ? root.scope.cancelText : ""
                scope: root.scope
                accepts: root.accepts
                onSubmitted: function(context) { context.owner.cancel(context.token); }
            }
            ScopedTextButton {
                objectName: "revertAcceptButton"
                visible: root.reverting
                implicitWidth: 100
                text: root.scope ? root.scope.revertText : ""
                scope: root.scope
                accepts: root.accepts
                onSubmitted: function(context) { context.owner.confirmRevert(context.token); }
            }
        }
    }
    onRejected: {
        const context = scope;
        if (context && context.owner) {
            context.owner.cancel(context.token);
        }
    }
}
