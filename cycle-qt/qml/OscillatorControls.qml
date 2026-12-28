import QtQuick
import Cycle.Native 1.0

Item {
    id: root
    objectName: "oscillatorControls"

    required property var model
    signal feedback(string text, var hints)
    readonly property var sliderBounds: root.model.layout(width, height)

    Image {
        anchors.fill: parent
        source: "qrc:/cycle-native/resources/cycle-v1/blackground.png"
        fillMode: Image.Stretch
        smooth: false
    }

    Repeater {
        model: ["VOLUME", "OCTAVE", "DURATION"]

        delegate: CycleSlider {
            id: slider
            required property int index
            required property string modelData
            readonly property rect sliderRect: root.sliderBounds[index]
            readonly property bool editing: oscillatorScope.editing
            editScope: oscillatorScope

            objectName: "oscillatorSlider" + index
            x: sliderRect.x
            y: sliderRect.y
            width: sliderRect.width
            height: sliderRect.height
            orientation: Qt.Vertical
            label: modelData
            labelFontHeight: 9.5
            helpText: root.model.describe(index, value)
            onFeedback: function(text, hints) { root.feedback(text, hints); }
            color: Qt.rgba(1, 0.75, 0.26, 1)
            depthVisible: false
            from: 0
            to: 1
            value: root.model.values[index]
            onDiscreteEdited: function(value) {
                const control = slider;
                if (oscillatorScope.valid()) {
                    oscillatorScope.update(value);
                } else if (!pressed && (activeFocus || hovered)) {
                    root.model.setValue(index, value);
                }
                if (control) {
                    control.valueSyncRequested();
                }
            }
            onValueSyncRequested: value = Qt.binding(function() { return root.model.values[index]; })
            ParameterEditScope {
                id: oscillatorScope
                control: slider
                owner: root.model
                parameterId: slider.index
                cancelPointer: function() { if (slider) { slider.cancelPointerEdit(); } }
            }
        }
    }
}
