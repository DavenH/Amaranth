import QtQuick
import QtQuick.Controls.Basic
import Qt.labs.folderlistmodel
import Cycle.Native 1.0

// Toolkit directory view over generic URL services and original numeric paint facts.
// The caller owns document admission; this pane never submits a preset command.
Item {
    id: pane
    required property var service
    required property var presentation
    required property var scope
    required property var accepts
    property var nameFilters: ["*"]
    property string namePrefix: "fileBrowser"
    property var locations: []
    property bool activationEnabled: true
    readonly property alias folderModel: files
    property alias filename: filenameEditor.text
    readonly property url selectedFile: isCurrent(scope)
        ? service.fileInFolder(files.folder, filenameEditor.text) : ""
    signal fileActivated(var context, url file)
    signal errorOccurred(var context, string message)

    function isCurrent(context) {
        return context === scope && !!service && typeof accepts === "function" && !!accepts(context);
    }
    function initialize(file) {
        if (!isCurrent(scope)) {
            return;
        }
        const choices = [];
        for (const choice of service.defaultLocations()) {
            choices.push(choice);
        }
        locations = choices;
        const initial = service.location(file);
        filenameEditor.text = initial.name;
        navigate(initial.folder);
    }
    function focusFilename() { filenameEditor.forceActiveFocus(Qt.PopupFocusReason); }
    function navigate(folder) {
        if (!isCurrent(scope) || !service.isDirectory(folder)) {
            return false;
        }
        files.folder = folder;
        rows.currentIndex = -1;
        const path = service.location(folder).path;
        if (!locations.some(function(choice) {
            return choice.file.toString().toLowerCase() === folder.toString().toLowerCase();
        })) {
            locations = locations.concat([{ label: path, file: folder }]);
        }
        pathCombo.currentIndex = -1;
        pathCombo.editText = path;
        return true;
    }
    function navigateTypedPath() {
        if (isCurrent(scope) && !navigate(service.fileInFolder(files.folder, pathCombo.editText))) {
            pathCombo.editText = service.location(files.folder).path;
            errorOccurred(scope, qsTr("The directory is not available."));
        }
    }
    function acceptFilename() {
        if (!isCurrent(scope)) {
            return;
        }
        const file = selectedFile;
        if (service.isDirectory(file)) {
            if (navigate(file)) {
                filenameEditor.text = "";
            }
        } else {
            const destination = service.location(file);
            if (destination.name !== filenameEditor.text) {
                if (navigate(destination.folder)) {
                    filenameEditor.text = destination.name;
                } else {
                    errorOccurred(scope, qsTr("The directory is not available."));
                }
            } else if (activationEnabled) {
                fileActivated(scope, file);
            }
        }
    }
    function selectEntry(context, activate) {
        if (!context || context.service !== service || !isCurrent(context.scope)
                || context.folder.toString() !== files.folder.toString()) {
            return;
        }
        rows.currentIndex = files.indexOf(context.file);
        if (context.directory) {
            if (activate) {
                navigate(context.file);
            }
        } else {
            filenameEditor.text = context.name;
            if (activate) {
                fileActivated(context.scope, selectedFile);
            }
        }
    }
    function entryContext(index) {
        return isCurrent(scope) && index >= 0 && index < files.count
            ? { scope: scope, service: service, folder: files.folder,
                file: files.get(index, "fileUrl"), name: files.get(index, "fileName"),
                directory: files.isFolder(index) } : null;
    }

    component Editor: OriginalTextEditor {
        required property rect bounds
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        font: pane.presentation.editorFont
        backgroundColour: pane.presentation.editorColour
        textColour: pane.presentation.textColour
        outlineColour: pane.presentation.outlineColour
        focusedOutlineColour: pane.presentation.focusOutlineColour
        placeholderTextColor: pane.presentation.placeholderColour
    }

    FolderListModel {
        id: files
        nameFilters: pane.nameFilters
        caseSensitive: false
        sortCaseSensitive: false
        sortField: FolderListModel.Name
        showDirsFirst: true
        showDotAndDotDot: false
        showHidden: false
        onStatusChanged: {
            if (status === FolderListModel.Ready && pane.isCurrent(pane.scope)) {
                rows.currentIndex = indexOf(pane.selectedFile);
            }
        }
    }

    ComboBox {
        id: pathCombo
        objectName: pane.namePrefix + "Path"
        implicitWidth: 0
        implicitHeight: 0
        x: pane.presentation.pathRect.x
        y: pane.presentation.pathRect.y
        width: pane.presentation.pathRect.width
        height: pane.presentation.pathRect.height
        padding: 0
        leftPadding: pathPaint.textRect.x
        rightPadding: width - pathPaint.textRect.x - pathPaint.textRect.width
        topPadding: pathPaint.textRect.y
        bottomPadding: height - pathPaint.textRect.y - pathPaint.textRect.height
        editable: true
        selectTextByMouse: true
        model: pane.locations
        textRole: "label"
        font: pane.presentation.pathFont
        indicator: Item {
            width: 0
            height: 0
            visible: false
        }
        onModelChanged: {
            currentIndex = -1;
            if (pane.scope && pane.isCurrent(pane.scope)) {
                editText = pane.service.location(files.folder).path;
            }
        }
        onAccepted: pane.navigateTypedPath()
        onActivated: function(index) {
            if (index >= 0 && index < pane.locations.length) {
                pane.navigate(pane.locations[index].file);
            }
        }
        background: IndexedComboItem {
            id: pathPaint
            indexed: false
            text: pathInput.activeFocus ? "" : pathCombo.editText
            backgroundColour: pane.presentation.editorColour
            textColour: pane.presentation.textColour
        }
        contentItem: TextInput {
            id: pathInput
            leftPadding: 5
            rightPadding: 5
            text: pathCombo.editText
            font: pane.presentation.pathFont
            color: pane.presentation.textColour
            selectionColor: filenameEditor.background.selectionColour
            selectedTextColor: filenameEditor.background.selectedTextColour
            renderType: Text.NativeRendering
            selectByMouse: true
            clip: true
            verticalAlignment: Text.AlignVCenter
            readOnly: pathCombo.down
            opacity: activeFocus ? 1 : 0
        }
        delegate: ItemDelegate {
            required property var modelData
            required property int index
            width: pathCombo.popup.width
            height: modelData.label ? pathPaint.textRect.height : pathPaint.textRect.height / 2
            text: modelData.label
            enabled: modelData.file.toString().length > 0
            highlighted: pathCombo.highlightedIndex === index
            contentItem: Item {}
            background: PopupMenuRowItem {
                text: parent.text
                separator: !parent.text
                highlighted: parent.highlighted
                enabled: parent.enabled
            }
        }
        popup.background: PopupMenuBackgroundItem {}
    }

    ScopedTextButton {
        objectName: pane.namePrefix + "Up"
        scope: pane.scope
        accepts: pane.isCurrent
        x: pane.presentation.upRect.x
        y: pane.presentation.upRect.y
        width: pane.presentation.upRect.width
        height: pane.presentation.upRect.height
        enabled: pane.isCurrent(pane.scope)
            && files.parentFolder.toString() !== files.folder.toString()
            && pane.service.isDirectory(files.parentFolder)
        Accessible.name: qsTr("Go up to parent directory")
        horizontalPadding: 0
        contentItem: FileBrowserUpItem {
            hovered: parent.hovered
            focused: parent.activeFocus
            enabled: parent.enabled
        }
        prepare: function(context) {
            return { scope: context, service: pane.service, folder: files.parentFolder };
        }
        onSubmitted: function(values) {
            if (values.service === pane.service) {
                pane.navigate(values.folder);
            }
        }
    }

    Rectangle {
        x: pane.presentation.listRect.x
        y: pane.presentation.listRect.y
        width: pane.presentation.listRect.width
        height: pane.presentation.listRect.height
        color: "transparent"
        border.color: pane.presentation.listOutlineColour
        border.width: 1
        ListView {
            id: rows
            objectName: pane.namePrefix + "Rows"
            anchors.fill: parent
            anchors.margins: 1
            clip: true
            model: files
            currentIndex: -1
            boundsBehavior: Flickable.StopAtBounds
            onCurrentIndexChanged: {
                const context = pane.entryContext(currentIndex);
                if (context && !context.directory) {
                    filenameEditor.text = context.name;
                }
            }
            Keys.onReturnPressed: pane.selectEntry(pane.entryContext(currentIndex), true)
            Keys.onEnterPressed: pane.selectEntry(pane.entryContext(currentIndex), true)
            delegate: Item {
                id: row
                required property int index
                required property string fileName
                required property url fileUrl
                required property bool fileIsDir
                required property real fileSize
                required property date fileModified
                objectName: pane.namePrefix + "Row" + index
                width: rows.width - (scrollbar.visible ? scrollbar.width : 0)
                height: 22
                FileBrowserRowItem {
                    anchors.fill: parent
                    text: row.fileName
                    isDirectory: row.fileIsDir
                    selected: rows.currentIndex === row.index
                    index: row.index
                    fileSize: row.fileSize
                    modified: row.fileModified
                }
                MouseArea {
                    property var pressedContext: null
                    anchors.fill: parent
                    onPressed: pressedContext = pane.entryContext(row.index)
                    onCanceled: pressedContext = null
                    onClicked: {
                        pane.selectEntry(pressedContext, false);
                        rows.forceActiveFocus(Qt.MouseFocusReason);
                    }
                    onDoubleClicked: {
                        const context = pressedContext;
                        pressedContext = null;
                        pane.selectEntry(context, true);
                    }
                }
            }
            ScrollBar.vertical: ScrollBar {
                id: scrollbar
                width: pane.presentation.scrollbarWidth
                visible: rows.contentHeight > rows.height
                policy: ScrollBar.AlwaysOn
                padding: 0
                minimumSize: height > 0 ? Math.min(1, 2 * width / height) : 1
                contentItem: Item {}
                background: ViewportScrollbarItem {
                    vertical: true
                    position: scrollbar.visualPosition
                    size: scrollbar.visualSize
                }
            }
        }
    }

    Editor {
        id: filenameEditor
        objectName: pane.namePrefix + "Filename"
        bounds: pane.presentation.filenameRect
        onAccepted: pane.acceptFilename()
    }
    Shortcut {
        sequence: "Ctrl+H"
        enabled: Qt.platform.os !== "osx" && rows.activeFocus
        onActivated: files.showHidden = !files.showHidden
    }
}
