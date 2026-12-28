import QtQuick
import QtQuick.Window
import Cycle.Native 1.0

CycleIconButton {
    id: selector
    required property var model
    property bool horizontal: true
    property string capturedToken: ""
    property var capturedModel: null
    property var saveModel: null
    property string saveToken: ""
    property var menuRows: []
    property int menuBorder: 2
    property string defaultSaveFolder: ""
    readonly property alias popup: menu
    readonly property alias savePopup: saveForm

    iconCell: Qt.point(4, 0)
    helpText: qsTr("Select mesh preset")
    enabled: model !== null && model.valid

    function openChooser() {
        if (!model || menu.visible) {
            return;
        }
        const owner = model;
        const opened = owner.open();
        if (!opened || !opened.token) {
            return;
        }
        if (model !== owner) {
            owner.cancel(opened.token);
            return;
        }
        capturedModel = owner;
        capturedToken = opened.token;
        menuRows = opened.items;
        menuBorder = opened.border;
        defaultSaveFolder = opened.defaultSaveFolder || "";
        menu.popupAtTarget(selector);
    }
    function retireChooser() {
        const token = capturedToken;
        const owner = capturedModel;
        capturedToken = "";
        capturedModel = null;
        if (menu) {
            menu.close();
        }
        menuRows = [];
        if (owner && token) {
            owner.cancel(token);
        }
    }
    function retireSave() {
        const owner = saveModel;
        const token = saveToken;
        saveModel = null;
        saveToken = "";
        if (saveForm) {
            saveForm.close();
        }
        if (owner && token) {
            owner.cancel(token);
        }
    }

    onPressed: openChooser()
    Keys.onReturnPressed: openChooser()
    Keys.onEnterPressed: openChooser()
    onModelChanged: {
        retireChooser();
        retireSave();
    }
    onVisibleChanged: {
        if (!visible) {
            retireChooser();
            retireSave();
        }
    }
    onEnabledChanged: {
        if (!enabled) {
            retireChooser();
            retireSave();
        }
    }
    Component.onDestruction: {
        retireChooser();
        retireSave();
    }

    contentItem: MeshSelectorItem {
        horizontal: selector.horizontal
        hovered: selector.hovered
        pressed: selector.down
    }

    Connections {
        target: selector.model
        function onContextInvalidated() {
            selector.retireChooser();
            selector.retireSave();
        }
        function onErrorOccurred(message) {
            selector.feedback(message, { keys: "", left: false, right: false, scroll: false, middle: false });
        }
    }
    MeshPresetMenu {
        id: menu
        objectName: selector.objectName + "Menu"
        owner: selector.capturedModel
        token: selector.capturedToken
        rows: selector.menuRows
        border: selector.menuBorder
        onSelectionRequested: function(owner, token, id) {
            if (selector.capturedModel !== owner || selector.capturedToken !== token) {
                return;
            }
            selector.capturedToken = "";
            selector.capturedModel = null;
            menu.close();
            if (owner) {
                owner.accept(token, id);
            }
        }
        onActionRequested: function(owner, token, command) {
            if (selector.capturedModel !== owner || selector.capturedToken !== token) {
                return;
            }
            selector.capturedToken = "";
            selector.capturedModel = null;
            menu.close();
            if (command === "save") {
                selector.saveModel = owner;
                selector.saveToken = token;
                saveForm.anchorPoint = selector.mapToItem(saveForm.parent, selector.width / 2, selector.height);
                saveForm.open();
            } else if (command === "copy") {
                owner.copy(token);
            } else if (command === "paste") {
                owner.paste(token);
            } else if (command === "double") {
                owner.doubleMesh(token);
            }
        }
        onClosed: {
            const closing = selector.capturedToken;
            const owner = selector.capturedModel;
            Qt.callLater(function() {
                if (selector && selector.capturedToken === closing && selector.capturedModel === owner && closing) {
                    selector.retireChooser();
                }
            });
        }
    }

    MeshSavePopup {
        id: saveForm
        objectName: selector.objectName + "SavePopup"
        owner: selector.saveModel
        token: selector.saveToken
        initialFolder: selector.defaultSaveFolder
        onFeedback: function(text, hints) { selector.feedback(text, hints); }
        onClosed: {
            const owner = selector.saveModel;
            const token = selector.saveToken;
            Qt.callLater(function() {
                if (selector && selector.saveModel === owner && selector.saveToken === token) {
                    selector.retireSave();
                }
            });
        }
    }
}
