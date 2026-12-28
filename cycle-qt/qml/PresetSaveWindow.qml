import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Window {
    id: window
    objectName: "presetSaveWindow"
    required property var owner
    required property var form
    property Window ownerWindow: null
    property var openingContext: null
    property bool retired: false
    readonly property alias frame: backdrop
    readonly property alias folderModel: browser.folderModel
    readonly property alias overwriteDialog: overwrite
    readonly property alias newFolderDialog: folderPrompt
    signal feedback(string text, var hints)

    transientParent: ownerWindow
    modality: Qt.ApplicationModal
    flags: Qt.Dialog | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    title: qsTr("Save Preset")
    width: 600
    height: 500
    minimumWidth: 300
    minimumHeight: 300
    maximumWidth: 700
    maximumHeight: 700
    color: backdrop.windowColour
    visible: false

    function isCurrent(context) {
        return !retired && !!context && !!context.owner && owner === context.owner
            && !!openingContext && context.token === openingContext.token
            && owner.formToken === context.token;
    }
    function formValues(context) {
        return { owner: context.owner, token: context.token, folder: browser.folderModel.folder,
                 file: browser.selectedFile, author: author.text, pack: pack.text, tags: tags.text };
    }
    function retire() {
        if (retired) {
            return;
        }
        retired = true;
        overwrite.close();
        folderPrompt.close();
        errorDialog.close();
        const context = openingContext;
        if (context && context.owner) {
            context.owner.cancel(context.token);
        }
    }
    function showError(message, title) {
        if (isCurrent(openingContext) && message) {
            errorDialog.title = title || qsTr("Save Preset");
            errorDialog.scope = { owner: openingContext.owner, token: openingContext.token };
            errorText.text = message;
            errorDialog.open();
        }
    }
    function submit(values) {
        if (isCurrent(values)) {
            values.owner.submitSaveAs(values.token, values.file, values.author, values.pack, values.tags);
        }
    }
    function openSave() {
        if (isCurrent(openingContext)) {
            if (ownerWindow) {
                const display = ownerWindow.screen;
                x = display.virtualX + (display.width - width) / 2;
                y = display.virtualY + (display.height - height) / 2;
            }
            show();
            requestActivate();
            browser.focusFilename();
        }
    }

    Component.onCompleted: {
        openingContext = { owner: owner, token: String(form.token) };
        author.text = form.author;
        pack.text = form.pack;
        tags.text = form.tags;
        browser.initialize(form.file);
    }
    onClosing: retire()
    Component.onDestruction: retire()
    onOwnerChanged: {
        if (openingContext && owner !== openingContext.owner) {
            retire();
            close();
        }
    }
    onFormChanged: {
        if (openingContext && String(form.token) !== openingContext.token) {
            retire();
            close();
        }
    }

    Connections {
        target: window.openingContext ? window.openingContext.owner : null
        function onStateChanged() {
            if (!window.retired && !window.isCurrent(window.openingContext)) {
                window.retire();
                window.close();
            }
        }
        function onOverwriteRequested(token, file) {
            if (window.isCurrent(window.openingContext) && token === window.openingContext.token) {
                overwrite.scope = { owner: window.openingContext.owner, token: token, file: file };
                overwrite.open();
            }
        }
        function onErrorOccurred(message) { window.showError(message); }
    }

    component ScopedButton: ScopedTextButton {
        scope: window.openingContext
        accepts: window.isCurrent
    }

    component FormField: OriginalTextEditor {
        font: backdrop.editorFont
        backgroundColour: backdrop.editorColour
        textColour: backdrop.textColour
        outlineColour: backdrop.outlineColour
        focusedOutlineColour: backdrop.focusOutlineColour
        placeholderTextColor: backdrop.placeholderColour
    }

    component Editor: FormField {
        required property rect bounds
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
    }

    component Prompt: Dialog {
        property var scope: null
        parent: window.contentItem
        anchors.centerIn: parent
        width: Math.min(440, window.width - 24)
        modal: true
        dim: false
        font: backdrop.pathFont
        palette.window: backdrop.editorColour
        palette.windowText: backdrop.textColour
        palette.text: backdrop.textColour
        palette.dark: backdrop.outlineColour
        standardButtons: Dialog.NoButton
        onClosed: scope = null
    }

    PresetFileChooserItem {
        id: backdrop
        x: 1
        y: 1
        width: Math.max(0, window.width - 2)
        height: Math.max(0, window.height - 2)

        FileBrowserPane {
            id: browser
            anchors.fill: parent
            service: window.owner
            presentation: backdrop
            scope: window.openingContext
            accepts: window.isCurrent
            nameFilters: ["*.cyc"]
            namePrefix: "presetSave"
            activationEnabled: window.isCurrent(window.openingContext) && !window.owner.saving
            onFileActivated: function(context, file) {
                const values = window.formValues(context);
                values.file = file;
                window.submit(values);
            }
            onErrorOccurred: function(context, message) {
                if (window.isCurrent(context)) {
                    window.showError(message);
                }
            }
        }

        Editor {
            id: tags
            objectName: "presetSaveTags"
            bounds: backdrop.tagsRect
            placeholderText: qsTr("(comma separated)")
        }
        Editor {
            id: author
            objectName: "presetSaveAuthor"
            bounds: backdrop.authorRect
        }
        Editor {
            id: pack
            objectName: "presetSavePack"
            bounds: backdrop.packRect
        }

        ScopedButton {
            id: save
            objectName: "presetSaveAccept"
            x: backdrop.saveRect.x
            y: backdrop.saveRect.y
            width: backdrop.saveRect.width
            height: backdrop.saveRect.height
            text: qsTr("Save")
            enabled: window.isCurrent(window.openingContext) && !window.owner.saving
                && !window.owner.isDirectory(browser.selectedFile)
            prepare: window.formValues
            onSubmitted: function(values) { window.submit(values); }
        }
        ScopedButton {
            objectName: "presetSaveCancel"
            x: backdrop.cancelRect.x
            y: backdrop.cancelRect.y
            width: backdrop.cancelRect.width
            height: backdrop.cancelRect.height
            text: qsTr("Cancel")
            onSubmitted: window.close()
        }
        ScopedButton {
            objectName: "presetSaveNewFolder"
            x: backdrop.newFolderRect.x
            y: backdrop.newFolderRect.y
            width: backdrop.newFolderRect.width
            height: backdrop.newFolderRect.height
            text: qsTr("New Folder")
            visible: window.isCurrent(window.openingContext) && window.owner.isDirectory(browser.folderModel.folder)
            prepare: window.formValues
            onSubmitted: function(values) {
                folderPrompt.scope = values;
                folderName.text = "";
                folderPrompt.open();
                folderName.forceActiveFocus(Qt.PopupFocusReason);
            }
        }
    }

    Prompt {
        id: overwrite
        objectName: "presetOverwriteDialog"
        title: qsTr("File already exists")
        contentItem: Column {
            spacing: 16
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                text: overwrite.scope && overwrite.scope.owner
                    ? qsTr("There's already a file called:\n\n%1\n\nAre you sure you want to overwrite it?")
                    .arg(overwrite.scope.owner.location(overwrite.scope.file).path) : ""
            }
            Row {
                spacing: 8
                ScopedButton {
                    objectName: "presetOverwriteAccept"
                    scope: overwrite.scope
                    text: qsTr("Overwrite")
                    onSubmitted: function(values) {
                        overwrite.scope = null;
                        overwrite.close();
                        if (window.isCurrent(values)) {
                            values.owner.confirmOverwrite(values.token);
                        }
                    }
                }
                ScopedButton {
                    objectName: "presetOverwriteCancel"
                    scope: overwrite.scope
                    text: qsTr("Cancel")
                    onSubmitted: overwrite.close()
                }
            }
        }
    }

    Prompt {
        id: folderPrompt
        objectName: "presetNewFolderDialog"
        width: Math.min(400, window.width - 24)
        title: qsTr("New Folder")
        function acceptName(context, name) {
            if (scope !== context) {
                return;
            }
            scope = null;
            close();
            if (context && window.isCurrent(context)) {
                const result = context.owner.createFolder(context.token, context.folder, name);
                if (result.error) {
                    window.showError(result.error, qsTr("New Folder"));
                }
            }
        }
        contentItem: Column {
            spacing: 16
            Label {
                text: qsTr("Please enter the name for the folder")
                width: parent.width
                wrapMode: Text.Wrap
            }
            FormField {
                id: folderName
                objectName: "presetNewFolderName"
                width: parent.width
                onAccepted: folderPrompt.acceptName(folderPrompt.scope, text)
            }
            Row {
                spacing: 8
                ScopedButton {
                    objectName: "presetNewFolderAccept"
                    scope: folderPrompt.scope
                    text: qsTr("Ok")
                    prepare: function(context) { return { context: context, name: folderName.text }; }
                    onSubmitted: function(values) { folderPrompt.acceptName(values.context, values.name); }
                }
                ScopedButton {
                    objectName: "presetNewFolderCancel"
                    scope: folderPrompt.scope
                    text: qsTr("Cancel")
                    onSubmitted: folderPrompt.close()
                }
            }
        }
    }

    Prompt {
        id: errorDialog
        objectName: "presetSaveErrorDialog"
        contentItem: Column {
            spacing: 16
            Label {
                id: errorText
                width: parent.width
                wrapMode: Text.Wrap
            }
            ScopedButton {
                objectName: "presetSaveErrorAccept"
                scope: errorDialog.scope
                text: qsTr("Ok")
                onSubmitted: errorDialog.close()
            }
        }
    }
    CornerResizeItem {
        x: window.width - width
        y: window.height - height
        width: 18
        height: 18
    }
    MouseArea {
        objectName: "presetSaveResize"
        x: window.width - width
        y: window.height - height
        width: 18
        height: 18
        cursorShape: Qt.SizeFDiagCursor
        onPressed: window.startSystemResize(Qt.RightEdge | Qt.BottomEdge)
    }
    Shortcut {
        sequence: "Escape"
        enabled: !overwrite.visible && !folderPrompt.visible && !errorDialog.visible
        onActivated: window.close()
    }
}
