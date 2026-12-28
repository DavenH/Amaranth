import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Popup {
    id: popup
    required property var owner
    required property string token
    property string initialFolder: ""
    property point anchorPoint: Qt.point(width / 2, 0)
    property string editedField: ""
    signal feedback(string text, var hints)

    width: 220
    height: 90
    parent: Overlay.overlay
    x: Math.max(0, Math.min(anchorPoint.x - width / 2, parent ? parent.width - width : 0))
    y: Math.max(0, Math.min(anchorPoint.y - presentation.placementInset, parent ? parent.height - height : 0))
    padding: 0
    modal: true
    dim: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function fieldEdited(field) {
        editedField = field;
        feedback("", { keys: "", left: false, right: false, scroll: false, middle: false });
        warningTimer.restart();
    }

    onAboutToShow: {
        folderEditor.text = initialFolder;
        nameEditor.text = "";
        editedField = "";
    }
    onOpened: saveButton.forceActiveFocus(Qt.PopupFocusReason)
    onClosed: warningTimer.stop()

    Timer {
        id: warningTimer
        interval: 300
        onTriggered: {
            if (!popup.owner) {
                return;
            }
            const facts = popup.owner.saveFacts(popup.token, folderEditor.text, nameEditor.text);
            if (!facts.valid) {
                return;
            }
            if (popup.editedField === "folder" && facts.createsDirectory) {
                popup.feedback(qsTr("Will create directory %1").arg(facts.folder), {});
            } else if (popup.editedField === "name" && facts.overwritesFile) {
                popup.feedback(qsTr("Will overwrite %1%2").arg(facts.folder).arg(facts.filename), {});
            }
        }
    }

    background: MeshSaveItem {
        id: presentation
        targetPoint: Qt.point(popup.anchorPoint.x - popup.x, popup.anchorPoint.y - popup.y)
        folder: folderEditor.text
        name: nameEditor.text
        folderEditing: folderEditor.activeFocus
        nameEditing: nameEditor.activeFocus
        saveHovered: saveButton.hovered
        saveFocused: saveButton.activeFocus
    }

    contentItem: Item {
        component Editor: FocusScope {
            id: editor
            required property rect bounds
            property alias text: input.text
            signal textEdited()
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            activeFocusOnTab: true
            TapHandler { onTapped: editor.forceActiveFocus(Qt.MouseFocusReason) }
            TextInput {
                id: input
                x: 7
                y: 5
                width: parent.width - 8
                height: parent.height - 6
                font: presentation.editorFont
                color: "#a3a3a3"
                selectionColor: "#808080"
                selectedTextColor: "#000000"
                renderType: Text.NativeRendering
                focus: true
                selectByMouse: true
                clip: true
                opacity: activeFocus ? 1 : 0
                onTextEdited: editor.textEdited()
                onAccepted: editor.focus = false
            }
        }

        Editor {
            id: folderEditor
            objectName: "meshSaveFolder"
            bounds: presentation.folderRect
            onTextEdited: popup.fieldEdited("folder")
            KeyNavigation.tab: nameEditor
            KeyNavigation.backtab: saveButton
        }
        Editor {
            id: nameEditor
            objectName: "meshSaveName"
            bounds: presentation.nameRect
            onTextEdited: popup.fieldEdited("name")
            KeyNavigation.tab: saveButton
            KeyNavigation.backtab: folderEditor
        }
        Button {
            id: saveButton
            property var pressedOwner: null
            property string pressedToken: ""
            property string pressedFolder: ""
            property string pressedName: ""
            objectName: "meshSaveButton"
            x: presentation.saveRect.x
            y: presentation.saveRect.y
            width: presentation.saveRect.width
            height: presentation.saveRect.height
            padding: 0
            hoverEnabled: true
            background: null
            contentItem: Item {}
            Accessible.name: qsTr("Save")
            KeyNavigation.tab: folderEditor
            KeyNavigation.backtab: nameEditor
            function captureEdit() {
                pressedOwner = popup.owner;
                pressedToken = popup.token;
                pressedFolder = folderEditor.text;
                pressedName = nameEditor.text;
            }
            function discardEdit() {
                pressedOwner = null;
                pressedToken = "";
            }
            function submitEdit() {
                const owner = pressedOwner;
                const token = pressedToken;
                const folder = pressedFolder;
                const name = pressedName;
                discardEdit();
                if (owner && popup.owner === owner && popup.token === token && owner.save(token, folder, name)) {
                    popup.close();
                }
            }
            function activateFromKey() {
                captureEdit();
                submitEdit();
            }
            onPressedChanged: {
                if (pressed && pressedOwner === null) {
                    captureEdit();
                }
            }
            onCanceled: discardEdit()
            onClicked: submitEdit()
            Keys.onReturnPressed: activateFromKey()
            Keys.onEnterPressed: activateFromKey()
        }
    }
}
