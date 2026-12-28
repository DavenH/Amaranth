import QtQuick
import Cycle.Native 1.0

IrModellerControlsItem {
    id: root
    objectName: "originalIrModellerControls"
    required property var model
    required property var viewport
    required property var visualSettingsModel
    required property var ownerWindow
    property var meshChooserModel: null
    signal feedback(string text, var hints)

    visible: width > 0 && height > 0

    function cancelEdits() {
        if (sliders) {
            for (let index = 0; index < sliders.count; ++index) {
                const slider = sliders.itemAt(index);
                if (slider) {
                    slider.cancelEdit();
                }
            }
        }
    }
    function closeTransientUi() {
        cancelEdits();
        meshSelector.retireChooser();
        meshSelector.retireSave();
        audioDialog.retire();
    }

    component ActionButton: CycleIconButton {
        required property int role
        required property rect bounds
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        iconCell: root.actionCells[role]
        helpText: root.actionHints[role]
        onFeedback: function(text, hints) {
            root.feedback(text, {
                keys: "Space", left: true, right: false, scroll: false, middle: false
            });
        }
    }

    Repeater {
        id: sliders
        model: 3
        delegate: ParameterSlider {
            sourceCaption: true
            required property int index
            readonly property rect bounds: root.sliderRects[index]
            objectName: "irModellerSlider" + index
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            label: root.captions[index]
            color: root.sliderColor
            model: root.model
            parameterId: index
            Accessible.name: root.parameterLabels[index]
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }

    ActionButton {
        objectName: "irModellerEnable"
        role: 0
        bounds: root.enableRect
        enabled: root.model !== null
        checked: root.model ? root.model.effectEnabled : false
        onClicked: root.model.toggleEnabled()
    }
    ActionButton {
        objectName: "irModellerZoomAttack"
        role: 1
        bounds: root.zoomRects[0]
        enabled: root.viewport !== null
        onClicked: root.viewport.zoomToAttack()
    }
    ActionButton {
        objectName: "irModellerZoomFull"
        role: 2
        bounds: root.zoomRects[1]
        enabled: root.viewport !== null
        onClicked: root.viewport.zoomToFull()
    }
    ActionButton {
        objectName: "irModellerLoadWave"
        role: 3
        bounds: root.waveRects[0]
        enabled: root.model !== null && !root.model.editing
        onClicked: audioDialog.open()
    }
    ActionButton {
        objectName: "irModellerUnloadWave"
        role: 4
        bounds: root.waveRects[1]
        enabled: root.model !== null && !root.model.editing && (root.model.waveLoaded || root.model.usingWave)
        onClicked: root.model.unloadWave()
    }
    MeshSelector {
        id: meshSelector
        objectName: "irModellerMeshSelector"
        model: root.meshChooserModel
        x: root.meshChooserRect.x
        y: root.meshChooserRect.y
        width: root.meshChooserRect.width
        height: root.meshChooserRect.height
        horizontal: true
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    CycleOpenFileDialog {
        id: audioDialog
        objectName: "irModellerFileChooser"
        model: root.visualSettingsModel
        ownerWindow: root.ownerWindow
        enabled: root.model !== null && !root.model.editing
        dialogObjectName: "irModellerAudioDialog"
        title: qsTr("Load Audio Impulse")
        nameFilters: [qsTr("Wave audio (*.wav)")]
        onFileAccepted: function(file) {
            if (root.model) {
                root.model.loadWaveFile(file);
            }
        }
    }
    Connections {
        target: root.model
        function onErrorOccurred(message) { root.feedback(message, undefined); }
    }
}
