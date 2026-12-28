import QtQuick
import Cycle.Native 1.0

MorphPanelItem {
    id: panel
    objectName: "originalMorphPanel"
    required property var model
    property var modulation: null
    signal feedback(string text, var hints)

    Repeater {
        model: ["TIME", panel.modulation ? panel.modulation.redLabel : panel.model.redLabel,
                panel.modulation ? panel.modulation.blueLabel : panel.model.blueLabel, "PAN"]
        delegate: CycleSlider {
            id: slider
            required property int index
            required property string modelData
            readonly property rect bounds: panel.sliderRects[index]
            readonly property real modelValue: [panel.model.time, panel.model.red, panel.model.blue, panel.model.pan][index]

            objectName: ["timeSlider", "redSlider", "blueSlider", "panSlider"][index]
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            label: modelData
            labelFontHeight: panel.compactTextHeight
            helpText: panel.model.describe(index, value)
            onFeedback: function(text, hints) { panel.feedback(text, hints); }
            color: index === 3 ? "#cccccc" : Qt.rgba(1, 0.8, 0.27, 1)
            depthVisible: index < 3
            viewDepth: index < 3 ? panel.model.depths[index] : 0
            value: modelValue
            editScope: dragScope
            feedbackVisible: panel.modulation !== null
                    && (index === 1 ? panel.modulation.redFeedbackVisible
                        : index === 2 && panel.modulation.blueFeedbackVisible)
            feedbackValue: panel.modulation === null ? 0
                    : index === 1 ? panel.modulation.redFeedback : panel.modulation.blueFeedback
            onDiscreteEdited: function(value, wheel) {
                const control = slider;
                if (dragScope.valid()) {
                    dragScope.update(value);
                } else if (!pressed) {
                    submitValue(value);
                }
                if (control) {
                    control.valueSyncRequested();
                }
            }
            onValueSyncRequested: value = Qt.binding(function() { return slider.modelValue; })
            function submitValue(value) {
                if (index === 3) {
                    panel.model.pan = value;
                } else {
                    panel.model.setPosition(index, value);
                }
            }
            onDepthEdited: function(depth) { panel.model.setDepth(index, depth); }
            ParameterEditScope {
                id: dragScope
                control: slider
                owner: panel.model
                parameterId: slider.index
                cancelPointer: function() { if (slider) { slider.cancelPointerEdit(); } }
                captureEdit: function(owner, index) {
                    const token = owner ? owner.beginDragToken(index) : 0;
                    if (!token) {
                        return null;
                    }
                    return {
                        owner: owner,
                        valid: function() { return owner && owner.ownsDragToken(token); },
                        update: function(value) { return owner && owner.updateDrag(token, value); },
                        commit: function() { return owner && owner.finishDragToken(token); },
                        cancel: function() { return owner && owner.finishDragToken(token); }
                    };
                }
            }
        }
    }

    CubeDisplayItem {
        objectName: "morphCube"
        x: panel.cubeRect.x
        y: panel.cubeRect.y
        width: panel.cubeRect.width
        height: panel.cubeRect.height
        time: panel.model.time
        red: panel.model.red
        blue: panel.model.blue
        corners: panel.model.cubeCorners.map(function(corner) {
            return Qt.vector3d(corner[0], corner[1], corner[2]);
        })
        selectedCorner: panel.model.selectedCorner
        linkTime: panel.model.links[0]
        linkRed: panel.model.links[1]
        linkBlue: panel.model.links[2]
        envelope: panel.model.isEnvelope
    }

    Repeater {
        model: ["axis", "range", "link"]
        delegate: Item {
            id: group
            required property int index
            required property string modelData
            readonly property rect bounds: panel.calloutRects[index]
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height

            Repeater {
                model: ["Time", "Red", "Blue"]
                delegate: CycleIconButton {
                    required property int index
                    required property string modelData
                    objectName: group.modelData + index
                    x: index * 24
                    width: 24
                    height: 24
                    iconCell: Qt.point([1, 0, 2][index], 1)
                    helpText: [qsTr("Primary axis"), qsTr("Insertion range"), qsTr("Link corners")][group.index]
                              + ": " + modelData
                    onFeedback: function(text, hints) { panel.feedback(text, hints); }
                    checked: group.index === 0 ? panel.model.primaryAxis === index
                             : group.index === 1 ? panel.model.ranges[index] : panel.model.links[index]
                    onClicked: {
                        if (group.index === 0) {
                            panel.model.setPrimaryAxis(index);
                        } else if (group.index === 1) {
                            panel.model.toggleRange(index);
                        } else {
                            panel.model.toggleLinked(index);
                        }
                    }
                }
            }
        }
    }
}
