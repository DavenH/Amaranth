import QtQuick
import QtQuick.Templates as T
import Cycle.Native 1.0

Item {
    id: root
    objectName: spectral ? "originalSpectrumLayerControls" : "originalTimeLayerControls"
    required property var model
    required property var parameters
    required property var selectorModel
    required property var meshChooserModel
    property bool spectral: false
    property var domainModel: null
    readonly property alias enableRect: presentation.enableRect
    readonly property alias additiveRect: presentation.additiveRect
    readonly property alias filteringRect: presentation.filteringRect
    readonly property alias layerLabelRect: presentation.layerLabelRect
    readonly property alias scratchRect: presentation.scratchRect
    readonly property alias scratchLabelRect: presentation.scratchLabelRect
    readonly property alias sliderRects: presentation.sliderRects
    readonly property alias sliderColor: presentation.sliderColor
    readonly property alias sliderInterval: presentation.sliderInterval
    readonly property alias selectorRect: presentation.selectorRect
    readonly property alias addRemoveRect: presentation.addRemoveRect
    readonly property alias addLayerRect: presentation.addLayerRect
    readonly property alias removeLayerRect: presentation.removeLayerRect
    readonly property alias moverRect: presentation.moverRect
    readonly property alias moveUpRect: presentation.moveUpRect
    readonly property alias moveDownRect: presentation.moveDownRect
    readonly property alias meshSelectorRect: presentation.meshSelectorRect
    signal feedback(string text, var hints)

    implicitWidth: 64
    clip: true

    Loader {
        anchors.fill: parent
        active: root.spectral
        sourceComponent: Component {
            SpectrumDomainControls {
                model: root.domainModel
                onFeedback: function(text, hints) { root.feedback(text, hints); }
            }
        }
    }
    OscillatorLayerControlsItem {
        id: presentation
        objectName: root.spectral ? "spectrumLayerPresentation" : "timeLayerPresentation"
        anchors.fill: parent
        spectral: root.spectral
        legibleText: true
    }

    component SourceLayerButton: CapturedLayerButton {
        model: root.model
        applicable: root.model !== null && root.model.valid
        onFeedback: function(text, hints) {
            root.feedback(text, {
                keys: "Space, Enter", left: true, right: false, scroll: false, middle: false
            });
        }
    }

    component LayerButton: SourceLayerButton {
        // -1 denotes enablement; nonnegative values are original source modes.
        property int modeAction: -1
        property bool desiredActive: false
        property int desiredMode: 0
        applicable: root.model !== null && root.model.valid
            && (modeAction < 0 || root.model.modeApplicable)
        checked: root.model ? (modeAction < 0 ? root.model.active : root.model.mode === modeAction) : false
        onTargetCaptured: function(owner) {
            desiredActive = owner ? !owner.active : false;
            desiredMode = modeAction;
        }
        onTargetSubmitted: function(owner, target) {
            const active = desiredActive;
            const mode = desiredMode;
            if (mode < 0) {
                owner.setActive(target, active);
            } else {
                owner.setMode(target, mode);
            }
        }
    }

    component MembershipButton: SourceLayerButton {
        property bool adding: true
        applicable: root.model !== null && root.model.valid && root.model.canMutateLayers
        iconCell: Qt.point(adding ? 4 : 5, 7)
        helpText: !root.spectral
            ? (adding ? qsTr("Add Waveshape Layer") : qsTr("Remove Waveshape Layer"))
            : root.domainModel && root.domainModel.magnitude
                ? (adding ? qsTr("Add Magnitude Spectrum Layer") : qsTr("Remove Magnitude Spectrum Layer"))
                : (adding ? qsTr("Add Phase Spectrum Layer") : qsTr("Remove Phase Spectrum Layer"))
        onTargetSubmitted: function(owner, target) {
            if (adding) {
                owner.addLayer(target);
            } else {
                owner.removeLayer(target);
            }
        }
    }

    MembershipButton {
        objectName: root.spectral ? "spectrumLayerAdd" : "timeLayerAdd"
        bounds: root.addLayerRect
        adding: true
    }
    MembershipButton {
        objectName: root.spectral ? "spectrumLayerRemove" : "timeLayerRemove"
        bounds: root.removeLayerRect
        adding: false
    }

    component MoveButton: SourceLayerButton {
        property bool up: true
        applicable: root.spectral && root.model !== null && root.model.valid && root.model.canMutateLayers
        iconCell: Qt.point(up ? 3 : 4, 1)
        helpText: up ? qsTr("Move current layer up") : qsTr("Move current layer down")
        onTargetSubmitted: function(owner, target) { owner.moveLayer(target, up); }
    }

    MoveButton {
        objectName: root.spectral ? "spectrumLayerMoveUp" : ""
        visible: root.spectral
        bounds: root.moveUpRect
        up: true
    }
    MoveButton {
        objectName: root.spectral ? "spectrumLayerMoveDown" : ""
        visible: root.spectral
        bounds: root.moveDownRect
        up: false
    }

    LayerButton {
        objectName: root.spectral ? "spectrumLayerEnable" : "timeLayerEnable"
        bounds: root.enableRect
        iconCell: Qt.point(5, 5)
        helpText: !root.spectral ? qsTr("Enable Waveshape Layer")
            : root.domainModel && root.domainModel.magnitude
                ? qsTr("Enable Magnitude Spectrum Layer") : qsTr("Enable Phase Spectrum Layer")
        modeAction: -1
    }
    LayerButton {
        objectName: root.spectral ? "spectrumLayerAdditive" : ""
        visible: root.spectral
        bounds: root.additiveRect
        iconCell: Qt.point(4, 8)
        helpText: qsTr("Set Layer Mode to Spectral-Additive")
        modeAction: 0
    }
    LayerButton {
        objectName: root.spectral ? "spectrumLayerFiltering" : ""
        visible: root.spectral
        bounds: root.filteringRect
        iconCell: Qt.point(5, 8)
        helpText: qsTr("Set Layer Mode to Spectral-Filtering")
        modeAction: 1
    }

    ScratchChannelSelector {
        objectName: root.spectral ? "spectrumScratchChannel" : "timeScratchChannel"
        x: root.scratchRect.x
        y: root.scratchRect.y
        width: root.scratchRect.width
        height: root.scratchRect.height
        owner: root.model
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    LayerSelector {
        objectName: root.spectral ? "spectrumLayerSelector" : "timeLayerSelector"
        x: root.selectorRect.x
        y: root.selectorRect.y
        width: root.selectorRect.width
        height: root.selectorRect.height
        model: root.selectorModel
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    MeshSelector {
        objectName: root.spectral ? "spectrumMeshSelector" : "timeMeshSelector"
        x: root.meshSelectorRect.x
        y: root.meshSelectorRect.y
        width: root.meshSelectorRect.width
        height: root.meshSelectorRect.height
        model: root.meshChooserModel
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    Repeater {
        model: root.spectral ? 2 : 1
        delegate: ParameterSlider {
            sourceCaption: true
            required property int index
            readonly property rect bounds: root.sliderRects[index]
            objectName: root.spectral ? (index === 0 ? "spectrumLayerPan" : "spectrumLayerRange") : "timeLayerPan"
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            model: root.parameters
            parameterId: index
            enabled: root.parameters !== null && root.parameters.valid
            label: root.parameters ? root.parameters.captions[index] : ""
            color: root.sliderColor
            stepSize: root.sliderInterval
            snapMode: T.Slider.SnapAlways
            resetAvailable: false
            middlePositioning: true
            originalWheelInput: true
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
}
