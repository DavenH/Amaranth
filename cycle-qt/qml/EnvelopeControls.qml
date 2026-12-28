import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

EnvelopeControlsItem {
    id: root
    objectName: "originalEnvelopeControls"
    required property var model
    required property var selectorModel
    required property var viewport
    property var markerModel: null
    property var meshChooserModel: null
    readonly property alias configurationPopup: configurationMenu
    signal feedback(string text, var hints)

    visible: width > 0 && height > 0
    layerSelectorVisible: root.model !== null && root.model.groupIndex === 1
    readonly property int layerIndex: root.model ? root.model.layerIndex : 0
    readonly property int layerCount: root.model ? root.model.layerCount : 0
    readonly property int currentGroup: root.model ? root.model.group : -1

    function closeTransientUi() {
        if (meshSelector) {
            meshSelector.retireChooser();
            meshSelector.retireSave();
        }
        if (configurationMenu) {
            configurationMenu.close();
        }
        if (layerSelector) {
            layerSelector.retireContext();
        }
    }
    onCurrentGroupChanged: closeTransientUi()
    onLayerIndexChanged: closeTransientUi()
    onModelChanged: closeTransientUi()
    onVisibleChanged: {
        if (!visible) {
            closeTransientUi();
        }
    }

    component EnvelopeButton: CycleIconButton {
        id: button
        required property rect bounds
        property bool applicable: true
        property bool powered: false
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        enabled: root.model !== null && applicable
        contentItem: IconButtonItem {
            iconCell: button.iconCell
            applicable: button.applicable
            highlit: button.checked
            powered: button.powered
            hovered: button.hovered
            pressed: button.down
        }
        background: Rectangle {
            color: "transparent"
            radius: 2
            border.color: "#b3b3b3"
            visible: button.visualFocus
        }
        onFeedback: function(text, hints) {
            root.feedback(text, {
                keys: "Space", left: true, right: false, scroll: false, middle: false
            });
        }
    }

    EnvelopeButton {
        objectName: "envelopeEnable"
        bounds: root.enableRect
        iconCell: root.actionCells[0]
        helpText: root.actionHints[0]
        applicable: root.model ? root.model.enableAvailable : false
        checked: root.model ? root.model.envelopeActive : false
        onClicked: root.model.toggleEnabled()
    }

    MeshSelector {
        id: meshSelector
        objectName: "envelopeMeshChooser"
        model: root.meshChooserModel
        x: root.meshChooserRect.x
        y: root.meshChooserRect.y
        width: root.meshChooserRect.width
        height: root.meshChooserRect.height
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    Repeater {
        model: 2
        delegate: CapturedLayerButton {
            required property int index
            objectName: index === 0 ? "envelopeLoop" : "envelopeSustain"
            model: root.markerModel
            bounds: root.loopRects[index] || Qt.rect(0, 0, 0, 0)
            iconCell: root.actionCells[4 + index]
            helpText: root.actionHints[4 + index]
            applicable: root.markerModel !== null && root.markerModel.markersAvailable
                && (index === 0 ? root.markerModel.loopApplicable : root.markerModel.sustainApplicable)
            checked: root.markerModel !== null
                && (index === 0 ? root.markerModel.loopSelected : root.markerModel.sustainSelected)
            onTargetSubmitted: function(owner, target) { owner.toggleMarker(target, index === 0); }
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }

    // Expanded original arrangement only. Short heights clip it; no substitute pullout.
    Item {
        id: groupSelector
        objectName: "envelopeGroupSelector"
        x: root.groupSelectorRect.x
        y: root.groupSelectorRect.y
        width: root.groupSelectorRect.width
        height: root.groupSelectorRect.height
        clip: true

        Repeater {
            model: root.model ? root.model.groups.length : 0
            delegate: EnvelopeButton {
                required property int index
                readonly property var modelData: root.model.groups[index]
                objectName: "envelopeGroup" + index
                readonly property rect slot: root.groupRects[index]
                bounds: Qt.rect(slot.x - groupSelector.x, slot.y - groupSelector.y, slot.width, slot.height)
                iconCell: modelData.iconCell
                helpText: modelData.name
                applicable: modelData.available
                checked: modelData.id === root.currentGroup
                powered: modelData.active
                onClicked: root.model.selectGroup(modelData.id)
                Keys.onUpPressed: root.model.stepGroup(-1)
                Keys.onDownPressed: root.model.stepGroup(1)
                onFeedback: function(text, hints) {
                    root.feedback(text, {
                        keys: "Up/Down, Space", left: true, right: false, scroll: true, middle: false
                    });
                }
            }
        }
        WheelHandler {
            target: null
            onWheel: function(event) {
                const delta = event.angleDelta.y || event.pixelDelta.y;
                if (root.model && delta !== 0) {
                    root.model.stepGroup(delta > 0 ? -1 : 1);
                    event.accepted = true;
                }
            }
        }
    }

    EnvelopeButton {
        objectName: "envelopeLayerAdd"
        visible: root.layerSelectorVisible
        bounds: root.addLayerRect
        iconCell: root.actionCells[1]
        helpText: root.actionHints[1]
        applicable: root.model ? root.model.canMutateLayers : false
        onClicked: root.model.addLayer()
    }
    EnvelopeButton {
        objectName: "envelopeLayerRemove"
        visible: root.layerSelectorVisible
        bounds: root.removeLayerRect
        iconCell: root.actionCells[2]
        helpText: root.actionHints[2]
        applicable: root.model ? root.model.canMutateLayers : false
        onClicked: root.model.removeLayer()
    }

    LayerSelector {
        id: layerSelector
        objectName: "envelopeLayerSelector"
        x: root.layerSelectorRect.x
        y: root.layerSelectorRect.y
        width: root.layerSelectorRect.width
        height: root.layerSelectorRect.height
        visible: root.layerSelectorVisible
        model: root.selectorModel
        Accessible.name: qsTr("Scratch Channel")
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    EnvelopeButton {
        id: configurationButton
        objectName: "envelopeConfiguration"
        bounds: root.configurationRect
        iconCell: root.actionCells[3]
        helpText: root.actionHints[3]
        applicable: root.model ? root.model.configurable : false
        powered: root.model ? root.model.configurationActive : false
        onClicked: configurationMenu.open()
        onEnabledChanged: {
            if (!enabled) {
                root.closeTransientUi();
            }
        }
    }
    // Controls::paintOverChildren uses the unprocessed atlas cell, not an IconButton.
    Image {
        objectName: "envelopeConfigurationPullout"
        x: root.configurationPulloutRect.x
        y: root.configurationPulloutRect.y
        width: root.configurationPulloutRect.width
        height: root.configurationPulloutRect.height
        source: "qrc:/cycle-native/resources/cycle-v1/icons.png"
        sourceClipRect: root.configurationPulloutSource
        smooth: false
    }

    Menu {
        id: configurationMenu
        objectName: "envelopeConfigMenu"
        parent: configurationButton
        x: 0
        y: configurationButton.height
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        font.pixelSize: 14
        palette.window: "#1a1a1a"
        palette.text: "#b3b3b3"
        palette.windowText: "#b3b3b3"
        readonly property color rowHighlight: "#080808"
        palette.highlight: rowHighlight
        palette.highlightedText: "#cccccc"
        palette.light: rowHighlight
        palette.midlight: rowHighlight
        background: PopupMenuBackgroundItem {
            implicitWidth: 200
            implicitHeight: 40
        }
        onAboutToShow: {
            clearEntries(configurationMenu);
            appendEntries(configurationMenu, root.model ? root.model.configurationItems : []);
        }
        onClosed: {
            if (root.visible && configurationButton.enabled) {
                configurationButton.forceActiveFocus(Qt.PopupFocusReason);
            }
        }

        function clearEntries(menu) {
            while (menu.count > 0) {
                const submenu = menu.menuAt(0);
                if (submenu) {
                    clearEntries(submenu);
                    menu.takeMenu(0).destroy();
                } else {
                    menu.takeItem(0).destroy();
                }
            }
        }
        function appendEntries(menu, descriptors) {
            for (const entry of descriptors) {
                if (entry.children !== undefined) {
                    const submenu = submenuFactory.createObject(menu, {
                        title: entry.title, enabled: entry.enabled
                    });
                    menu.addMenu(submenu);
                    appendEntries(submenu, entry.children);
                } else {
                    menu.addItem(configItemFactory.createObject(menu.contentItem, { descriptor: entry }));
                }
            }
        }
    }
    Component {
        id: submenuFactory
        Menu {
            font: configurationMenu.font
            palette: configurationMenu.palette
            background: PopupMenuBackgroundItem {
                implicitWidth: 200
                implicitHeight: 40
            }
        }
    }
    Component {
        id: configItemFactory
        MenuItem {
            required property var descriptor
            objectName: "envelopeConfigurationChoice" + descriptor.id
            implicitHeight: 22
            text: descriptor.title
            checkable: true
            checked: descriptor.checked
            enabled: descriptor.enabled
            onTriggered: {
                if (root.model) {
                    root.model.chooseConfiguration(descriptor.id);
                }
            }
        }
    }
}
