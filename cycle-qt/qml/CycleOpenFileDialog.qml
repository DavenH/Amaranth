import QtQuick
import QtQuick.Dialogs

Item {
    id: root
    required property var model
    required property var ownerWindow
    property string title
    property string dialogObjectName
    property var nameFilters: []
    property url currentFolder
    property url selectedFile
    property var activeDialog: null
    readonly property bool opened: activeDialog !== null
    signal fileAccepted(url file)

    function open() {
        if (!enabled || activeDialog || !ownerWindow || !ownerWindow.visible) {
            return false;
        }
        const opening = {
            parentWindow: ownerWindow, objectName: dialogObjectName, title: title,
            nameFilters: nameFilters,
            options: model.useNativeChooser(false) ? 0 : FileDialog.DontUseNativeDialog
        };
        if (currentFolder.toString().length) {
            opening.currentFolder = currentFolder;
        }
        if (selectedFile.toString().length) {
            opening.selectedFile = selectedFile;
        }
        const dialog = chooser.createObject(root, opening);
        if (!dialog) {
            return false;
        }
        activeDialog = dialog;
        dialog.open();
        if (!dialog.visible) {
            finish(dialog, false);
            return false;
        }
        return true;
    }
    function finish(dialog, accepted) {
        if (activeDialog !== dialog) {
            return;
        }
        const file = dialog.selectedFile;
        currentFolder = dialog.currentFolder;
        selectedFile = file;
        activeDialog = null;
        dialog.close();
        dialog.destroy();
        if (accepted) {
            fileAccepted(file);
        }
    }
    function retire() {
        if (activeDialog) {
            finish(activeDialog, false);
        }
    }
    onOwnerWindowChanged: retire()
    Component.onDestruction: retire()
    Connections {
        target: root.ownerWindow
        function onVisibleChanged() {
            if (!root.ownerWindow.visible) {
                root.retire();
            }
        }
    }
    Component {
        id: chooser
        FileDialog {
            id: dialog
            fileMode: FileDialog.OpenFile
            onAccepted: root.finish(dialog, true)
            onRejected: root.finish(dialog, false)
            onVisibleChanged: {
                if (!visible) {
                    Qt.callLater(function() {
                        if (root && root.activeDialog === dialog && !dialog.visible) {
                            root.finish(dialog, false);
                        }
                    });
                }
            }
        }
    }
}
