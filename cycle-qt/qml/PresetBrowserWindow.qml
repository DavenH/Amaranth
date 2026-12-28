import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Window {
    id: window
    objectName: "presetBrowserWindow"
    required property var model
    property Window ownerWindow: null
    property int projectionEpoch: 0
    readonly property alias frame: backdrop
    signal feedback(string text, var hints)

    transientParent: ownerWindow
    modality: Qt.WindowModal
    width: 800
    height: 600
    minimumWidth: 640
    minimumHeight: 300
    title: qsTr("Preset Browser")
    color: "#242424"
    visible: false

    function openBrowser() {
        model.open();
        show();
        requestActivate();
        search.forceActiveFocus();
    }
    function selectedColumn(x) {
        for (let i = 0; i < backdrop.columns.length; ++i) {
            const column = backdrop.columns[i];
            if (x >= column.x && x < column.x + column.width) {
                return column.id;
            }
        }
        return 0;
    }
    function activateCurrent() {
        model.activateSelected();
    }
    onClosing: model.close()
    onVisibleChanged: {
        if (!visible) {
            model.close();
        }
    }

    Connections {
        target: window.model
        function onStateChanged() {
            if (!window.model.opened && window.visible) {
                window.close();
            }
            if (window.model.error.length) {
                window.feedback(window.model.error, null);
            }
        }
        function onRowsChanged() { ++window.projectionEpoch; }
        function onSelectionChanged() {
            if (window.model.selectedRow >= 0) {
                rows.positionViewAtIndex(window.model.selectedRow, ListView.Contain);
            }
        }
    }

    PresetBrowserFrameItem {
        id: backdrop
        objectName: "presetBrowserFrame"
        anchors.fill: parent
        scrollbarWidth: rows.contentHeight > rows.height ? 16 : 0
    }
    Item {
        x: backdrop.navigationBounds.x
        y: backdrop.navigationBounds.y
        width: backdrop.navigationBounds.width
        height: backdrop.navigationBounds.height

        CycleIconButton {
            objectName: "presetPrevious"
            width: 24
            height: 24
            iconCell: Qt.point(2, 8)
            helpText: qsTr("Previous preset")
            enabled: window.model.count > 0
            onClicked: window.model.previous()
            onFeedback: function(text, hints) { window.feedback(text, hints); }
        }
        CycleIconButton {
            objectName: "presetNext"
            x: 27
            width: 24
            height: 24
            iconCell: Qt.point(3, 8)
            helpText: qsTr("Next preset")
            enabled: window.model.count > 0
            onClicked: window.model.next()
            onFeedback: function(text, hints) { window.feedback(text, hints); }
        }
    }
    TextField {
        id: search
        objectName: "presetSearch"
        x: backdrop.searchBounds.x
        y: backdrop.searchBounds.y
        width: backdrop.searchBounds.width
        height: backdrop.searchBounds.height
        font.pixelSize: 14
        renderType: Text.NativeRendering
        color: "#a3a3a3"
        selectionColor: "#444444"
        selectedTextColor: "white"
        leftPadding: 7
        rightPadding: 28
        text: window.model.searchText
        onTextEdited: window.model.searchText = text
        onAccepted: window.activateCurrent()
        Keys.onDownPressed: window.model.moveSelection(1)
        Keys.onUpPressed: window.model.moveSelection(-1)
        background: Rectangle {
            color: "#141414"
            border.color: search.activeFocus ? "#ffcc66" : "#454545"
            border.width: 1
        }
        Image {
            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            source: "../resources/cycle-v1/mag.png"
            fillMode: Image.PreserveAspectFit
        }
    }
    Rectangle {
        x: backdrop.tagsBounds.x
        y: backdrop.tagsBounds.y
        width: backdrop.tagsBounds.width
        height: backdrop.tagsBounds.height
        color: "#1c1c1c"
        NativeText {
            objectName: "presetTags"
            anchors.fill: parent
            anchors.rightMargin: 5
            text: window.model.selectedTags.join(", ")
            font.pixelSize: 14
            color: "#a3a3a3"
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
    Item {
        id: table
        objectName: "presetBrowserTable"
        x: backdrop.tableBounds.x
        y: backdrop.tableBounds.y
        width: backdrop.tableBounds.width
        height: backdrop.tableBounds.height
        clip: true

        PresetBrowserHeaderItem {
            id: header
            objectName: "presetBrowserHeader"
            width: table.width - backdrop.scrollbarWidth
            height: backdrop.headerHeight
            columns: backdrop.columns
            sortColumn: window.model.sortColumnId
            ascending: !window.model.sortForwards
            hoveredColumn: headerPointer.containsMouse ? window.selectedColumn(headerPointer.mouseX) : 0
            pressedColumn: headerPointer.pressed ? window.selectedColumn(headerPointer.mouseX) : 0
            MouseArea {
                id: headerPointer
                anchors.fill: parent
                hoverEnabled: true
                onClicked: function(mouse) {
                    const id = window.selectedColumn(mouse.x);
                    if (id > 0) {
                        window.model.sortByColumn(id, id === window.model.sortColumnId
                                ? !window.model.sortForwards : false);
                    }
                }
            }
        }
        ListView {
            id: rows
            objectName: "presetBrowserRows"
            y: backdrop.headerHeight
            width: table.width
            height: Math.max(0, table.height - y)
            model: window.model
            clip: true
            // Qt 6.5.3 can cancel offscreen incubations against a newer, shorter model after reset.
            cacheBuffer: 0
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            currentIndex: window.model.selectedRow
            keyNavigationEnabled: false
            focus: true
            Keys.onDownPressed: window.model.moveSelection(1)
            Keys.onUpPressed: window.model.moveSelection(-1)
            Keys.onReturnPressed: window.activateCurrent()
            Keys.onEnterPressed: window.activateCurrent()

            delegate: PresetBrowserRowItem {
                id: row
                required property int index
                objectName: "presetBrowserRow_" + index
                width: rows.width - backdrop.scrollbarWidth
                height: backdrop.rowHeight
                columns: backdrop.columns
                rowIndex: index
                selected: window.model.selectedRow === index
                metadata: {
                    window.projectionEpoch;
                    return window.model.metadataAt(index);
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        window.model.selectRow(row.index);
                        rows.forceActiveFocus();
                    }
                    onDoubleClicked: function(mouse) {
                        window.model.activateCell(row.index, window.selectedColumn(mouse.x));
                    }
                }
            }
            ScrollBar.vertical: ScrollBar {
                width: 16
                policy: backdrop.scrollbarWidth > 0 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                minimumSize: 0.04
                contentItem: Rectangle {
                    implicitWidth: 16
                    color: parent.pressed ? "#626262" : parent.hovered ? "#525252" : "#424242"
                    border.color: "#090909"
                }
                background: Rectangle { color: "#141414" }
            }
        }
    }
    Shortcut {
        sequence: "Esc"
        context: Qt.WindowShortcut
        enabled: window.visible
        onActivated: window.close()
    }
}
