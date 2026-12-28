import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Window {
    id: window
    objectName: "modulationWindow"
    required property var model
    property Window ownerWindow: null
    property var history: null
    readonly property var frame: model.layout(width, height)
    signal feedback(string text, var hints)

    transientParent: ownerWindow
    visible: false
    width: model.preferredWidth
    height: model.preferredHeight
    minimumHeight: 390
    title: qsTr("Modulation Matrix")
    color: "#141414"

    function fitToStructure() {
        width = model.preferredWidth;
        height = model.preferredHeight;
    }
    function openMatrix() {
        model.refresh();
        fitToStructure();
        show();
        requestActivate();
    }
    onClosing: model.cancelUtilityEdit()
    onVisibleChanged: {
        if (!visible && model) {
            model.cancelUtilityEdit();
            sourceMenu.dismiss();
            destinationMenu.dismiss();
            cellMenu.dismiss();
        }
    }

    component MatrixButton: Button {
        id: button
        required property rect bounds
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        padding: 0
        hoverEnabled: true
        contentItem: NativeText {
            text: button.text
            color: "#d3d3d3"
            font.pixelSize: 14
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: button.down ? "#303030" : button.hovered ? "#2b2b2b" : "#212121"
            border.color: button.visualFocus ? "#cccccc" : "#666666"
            border.width: 1
        }
    }

    Item {
        id: content
        anchors.fill: parent

        ModulationBackdropItem {
            id: backdrop
            objectName: "modulationBackdrop"
            anchors.fill: parent
            inputNames: window.model.inputs.map(function(header) { return header.name; })
            outputNames: window.model.outputs.map(function(header) { return header.name; })
            scrollOffset: Qt.point(matrix.contentX, matrix.contentY)
        }
        TableView {
            id: matrix
            objectName: "modulationTable"
            readonly property rect bounds: window.frame.matrixBounds
            x: bounds.x
            y: bounds.y
            width: Math.max(0, bounds.width)
            height: Math.max(0, bounds.height)
            model: window.model
            clip: true
            reuseItems: true
            rowSpacing: 0
            columnSpacing: 0
            rowHeightProvider: function(row) { return backdrop.cellSize; }
            columnWidthProvider: function(column) { return backdrop.cellSize; }
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Item {
                id: cell
                required property int row
                required property int column
                required property int dimension
                required property bool cellEditable
                required property int inputId
                required property int outputId
                implicitWidth: backdrop.cellSize
                implicitHeight: backdrop.cellSize
                objectName: "modulationCell_" + inputId + "_" + outputId

                ModulationCellItem {
                    anchors.fill: parent
                    dimension: cell.dimension
                    row: cell.row
                    column: cell.column
                    rowCount: window.model.inputCount
                    columnCount: window.model.outputCount
                    editable: cell.cellEditable
                    pressed: pointer.pressed
                }
                MouseArea {
                    id: pointer
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    preventStealing: true
                    cursorShape: cell.cellEditable ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onPressed: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            const point = mapToItem(content, mouse.x, mouse.y);
                            cellMenu.openFor(cell.inputId, cell.outputId, cell.dimension, cell.cellEditable, point);
                        } else if (cell.cellEditable) {
                            window.model.cycleCell(cell.inputId, cell.outputId);
                        }
                    }
                }
            }
        }

        Repeater {
            model: backdrop.utilityCount
            delegate: CycleSlider {
                id: slider
                required property int index
                readonly property bool editing: utilityScope.editing
                editScope: utilityScope
                readonly property rect bounds: window.frame.utilityRects[index]
                objectName: "modulationUtility" + index
                x: bounds.x
                y: bounds.y
                width: bounds.width
                height: bounds.height
                label: "#" + (index + 1)
                color: backdrop.utilityColor
                value: window.model.values[index]
                helpText: backdrop.utilityDescription(index, value)
                onFeedback: function(text, hints) { window.feedback(text, hints); }
                onDiscreteEdited: function(value) {
                    const control = slider;
                    if (utilityScope.valid()) {
                        utilityScope.update(value);
                    } else if (!pressed) {
                        window.model.setUtilityValue(index, value);
                    }
                    if (control) {
                        control.valueSyncRequested();
                    }
                }
                onValueSyncRequested: value = Qt.binding(function() { return window.model.values[index]; })
                ParameterEditScope {
                    id: utilityScope
                    control: slider
                    owner: window.model
                    parameterId: slider.index
                    cancelPointer: function() { if (slider) { slider.cancelPointerEdit(); } }
                    captureEdit: function(owner, index) {
                        if (!owner || !owner.beginUtilityEdit(index)) {
                            return null;
                        }
                        return {
                            owner: owner,
                            valid: function() { return owner && owner.utilityEditing; },
                            update: function(value) { return owner && owner.updateUtility(value); },
                            commit: function() { return owner && owner.commitUtilityEdit(); },
                            cancel: function() { return owner && owner.cancelUtilityEdit(); }
                        };
                    }
                }
            }
        }
        Shortcut {
            sequences: [StandardKey.Undo]
            enabled: window.visible && window.history !== null && window.history.canUndo
            onActivated: window.history.undo()
        }
        Shortcut {
            sequences: [StandardKey.Redo]
            enabled: window.visible && window.history !== null && window.history.canRedo
            onActivated: window.history.redo()
        }
        Shortcut {
            sequence: "Esc"
            context: Qt.WindowShortcut
            enabled: window.visible && window.model.utilityEditing
            onActivated: window.model.cancelUtilityEdit()
        }

        MatrixButton {
            id: addSource
            objectName: "modulationAddSource"
            bounds: window.frame.addInputBounds
            text: qsTr("Add Source")
            onClicked: sourceMenu.popup(x, y + height)
        }
        MatrixButton {
            objectName: "modulationAddDestination"
            bounds: window.frame.addDestinationBounds
            text: qsTr("Add Dest")
            onClicked: destinationMenu.popup(x, y + height)
        }
        MatrixButton {
            objectName: "modulationClose"
            bounds: window.frame.closeBounds
            text: qsTr("Close")
            onClicked: window.close()
        }

        ModulationMenu {
            id: sourceMenu
            objectName: "modulationSourceMenu"
            parent: content
            entries: window.model.sourceMenu
            onChosen: function(id) {
                if (window.model.addSource(id)) {
                    window.fitToStructure();
                }
            }
        }
        ModulationMenu {
            id: destinationMenu
            objectName: "modulationDestinationMenu"
            parent: content
            entries: window.model.destinationMenu
            onChosen: function(id) {
                if (window.model.addDestination(id)) {
                    window.fitToStructure();
                }
            }
        }
        Menu {
            id: cellMenu
            objectName: "modulationCellMenu"
            palette: sourceMenu.palette
            background: PopupMenuBackgroundItem {
                implicitWidth: 200
                implicitHeight: 40
            }
            parent: content
            property int inputId: -1
            property int outputId: -1
            property bool cellEditable: false
            font.pixelSize: 14

            function openFor(input, output, currentDimension, editable, point) {
                inputId = input;
                outputId = output;
                cellEditable = editable;
                noneChoice.checked = currentDimension === ModulationCellItem.None;
                redChoice.checked = currentDimension === ModulationCellItem.Red;
                blueChoice.checked = currentDimension === ModulationCellItem.Blue;
                popup(point.x, point.y);
            }
            MenuItem {
                id: noneChoice
                text: qsTr("None")
                implicitHeight: 24
                enabled: cellMenu.cellEditable
                checkable: true
                autoExclusive: true

                onTriggered: window.model.setCell(cellMenu.inputId, cellMenu.outputId, ModulationCellItem.None)
            }
            MenuItem {
                id: redChoice
                text: qsTr("Red")
                implicitHeight: 24
                enabled: cellMenu.cellEditable
                checkable: true
                autoExclusive: true

                onTriggered: window.model.setCell(cellMenu.inputId, cellMenu.outputId, ModulationCellItem.Red)
            }
            MenuItem {
                id: blueChoice
                text: qsTr("Blue")
                implicitHeight: 24
                enabled: cellMenu.cellEditable
                checkable: true
                autoExclusive: true

                onTriggered: window.model.setCell(cellMenu.inputId, cellMenu.outputId, ModulationCellItem.Blue)
            }
        }
    }
}
