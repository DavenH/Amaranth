import QtQuick
import QtQuick.Templates as T
import Cycle.Native 1.0

Item {
    id: root
    objectName: "originalGuideControls"
    required property var model
    required property var selectorModel
    required property var meshChooserModel
    readonly property alias selectorRect: presentation.selectorRect
    readonly property alias sliderRects: presentation.sliderRects
    readonly property alias membershipRect: presentation.membershipRect
    readonly property alias addLayerRect: presentation.addLayerRect
    readonly property alias removeLayerRect: presentation.removeLayerRect
    readonly property alias meshSelectorRect: presentation.meshSelectorRect
    signal feedback(string text, var hints)

    implicitWidth: 64
    visible: width > 0 && height > 0
    clip: true

    GuideControlsItem {
        id: presentation
        objectName: "guideControlsPresentation"
        anchors.fill: parent
    }
    LayerSelector {
        objectName: "guideLayerSelector"
        x: root.selectorRect.x
        y: root.selectorRect.y
        width: root.selectorRect.width
        height: root.selectorRect.height
        model: root.selectorModel
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    component MembershipButton: CapturedLayerButton {
        property bool adding: true
        readonly property var style: presentation.membershipStyles[adding ? 0 : 1]
        model: root.model
        applicable: root.model !== null && (adding ? root.model.canAdd : root.model.canRemove)
        iconCell: style.iconCell
        helpText: style.hint
        onTargetSubmitted: function(owner, target) {
            if (adding) {
                owner.addLayer(target);
            } else {
                owner.removeLayer(target);
            }
        }
        onFeedback: function(text, hints) {
            root.feedback(text, { keys: "Space, Enter", left: true, right: false, scroll: false, middle: false });
        }
    }
    MembershipButton {
        objectName: "guideLayerAdd"
        bounds: root.addLayerRect
        adding: true
    }
    MembershipButton {
        objectName: "guideLayerRemove"
        bounds: root.removeLayerRect
        adding: false
    }
    MeshSelector {
        objectName: "guideMeshSelector"
        x: root.meshSelectorRect.x
        y: root.meshSelectorRect.y
        width: root.meshSelectorRect.width
        height: root.meshSelectorRect.height
        model: root.meshChooserModel
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    Repeater {
        model: presentation.sliderStyles
        delegate: ParameterSlider {
            sourceCaption: true
            required property int index
            required property var modelData
            readonly property rect bounds: index < root.sliderRects.length ? root.sliderRects[index] : Qt.rect(0, 0, 0, 0)
            objectName: ["guideNoise", "guideOffset", "guidePhase"][index]
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            model: root.model
            parameterId: index
            enabled: root.model !== null && root.model.valid
            label: modelData.name
            color: modelData.colour
            from: modelData.minimum
            to: modelData.maximum
            stepSize: modelData.interval
            snapMode: T.Slider.SnapAlways
            resetAvailable: false
            middlePositioning: true
            originalWheelInput: true
            submitDiscreteEdit: function(index, value, wheel) {
                return root.model ? root.model.setDiscreteValue(index, value, wheel) : false;
            }
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
}
