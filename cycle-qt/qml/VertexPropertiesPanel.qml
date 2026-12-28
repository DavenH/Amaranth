import QtQuick
import Cycle.Native 1.0

Item {
    id: panel
    objectName: "originalVertexProperties"

    required property QtObject model
    required property QtObject guideModel
    signal feedback(string text, var hints)

    VertexPropertiesItem {
        id: frame
        objectName: "vertexPropertiesPresentation"
        anchors.fill: parent
        componentCaption: panel.guideModel.componentCaption
    }
    Repeater {
        model: frame.displayOrder
        delegate: ParameterSlider {
            required property int modelData
            readonly property var spec: panel.model.specs[modelData]
            readonly property rect bounds: frame.sliderRects[modelData]
            objectName: "vertexScalar" + modelData
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            model: panel.model
            parameterId: modelData
            label: spec.caption
            labelFontHeight: frame.compactTextHeight
            from: spec.minimum
            to: spec.maximum
            keyboardStep: spec.keyboardStep
            color: frame.sliderColor
            enabled: spec.applicable
            originalWheelInput: true
            resetAvailable: false
            middlePositioning: true
            captureEdit: function(owner, dimension) {
                const token = owner ? owner.beginEditToken(dimension) : 0;
                if (!token) {
                    return null;
                }
                return {
                    owner: owner,
                    valid: function() { return owner && owner.editing && owner.gestureToken === token; },
                    update: function(value) { return owner && owner.updateValue(token, value); },
                    commit: function() { return owner && owner.commitEdit(token); },
                    cancel: function() { return owner && owner.cancelEdit(token); }
                };
            }
            submitDiscreteEdit: function(dimension, value, wheel) {
                return panel.model && panel.model.setDiscreteValue(dimension, value, wheel);
            }
            onFeedback: function(text, hints) { panel.feedback(text, hints); }
        }
    }
    Repeater {
        model: 6
        delegate: VertexGuideSelector {
            required property int index
            readonly property rect bounds: frame.guideRects[index]
            objectName: "vertexGuide" + index
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            owner: panel.guideModel
            dimension: index
            spec: panel.guideModel.specs[index]
            onFeedback: function(text, hints) { panel.feedback(text, hints); }
        }
    }
    Repeater {
        model: 6
        delegate: CycleKnob {
            id: gain
            required property int index
            readonly property var spec: panel.guideModel.specs[index]
            readonly property rect bounds: frame.gainRects[index]
            objectName: "vertexGuideGain" + index
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            value: panel.guideModel.gains[index]
            color: spec.colour
            drawValueText: spec.drawValueText
            enabled: spec.applicable
            originalWheelInput: true
            helpText: panel.guideModel.describeGain(index, value)
            dragText: panel.guideModel.describeGain(index, value, false)
            editScope: ParameterEditScope {
                control: gain
                owner: panel.guideModel
                parameterId: gain.index
                cancelPointer: function() { if (gain) { gain.cancelPointerEdit(); } }
                captureEdit: function(owner, dimension) {
                    const token = owner ? owner.beginGainToken(dimension) : 0;
                    if (!token) {
                        return null;
                    }
                    return {
                        owner: owner,
                        valid: function() { return owner && owner.editing && owner.gestureToken === token; },
                        update: function(value) { return owner && owner.updateGain(token, value); },
                        commit: function() { return owner && owner.finishGain(token); },
                        cancel: function() { return owner && owner.cancelGain(token); }
                    };
                }
            }
            onDiscreteEdited: function(value, wheel) { panel.guideModel.setDiscreteGain(index, value, wheel); }
            onResetRequested: panel.guideModel.setDiscreteGain(index, spec.reset, false)
            onFeedback: function(text, hints) { panel.feedback(text, hints); }
        }
    }
}
