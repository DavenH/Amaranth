import QtQuick
import Cycle.Native 1.0

Item {
    id: root
    required property var paintRow
    required property var model
    required property string controlPrefix
    // Optional lists are in visual-slot order; IDs remain literal owner parameter IDs.
    property var parameterIds: []
    property var knobColors: []
    property bool captionsVisible: true
    signal feedback(string text, var hints)

    Loader {
        active: root.captionsVisible
        anchors.fill: parent
        sourceComponent: Item {
            NativeText {
                readonly property rect bounds: root.paintRow.titleRect
                x: bounds.x
                y: bounds.y
                width: bounds.width
                height: bounds.height
                text: root.paintRow.title
                font: root.paintRow.titleFont
                color: "#090909"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            Repeater {
                model: root.paintRow.captionRects
                delegate: NativeText {
                    required property int index
                    required property rect modelData
                    x: modelData.x
                    y: modelData.y
                    width: modelData.width
                    height: modelData.height
                    text: root.paintRow.captions[index] || ""
                    font.pixelSize: 10
                    font.hintingPreference: Font.PreferFullHinting
                    color: "#b8b8b8"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
    Repeater {
        model: root.parameterIds.length ? root.parameterIds : root.model.values.length
        delegate: CycleKnob {
            id: knob
            required property int index
            readonly property int parameterId: root.parameterIds.length ? root.parameterIds[index] : index
            readonly property rect knobRect: index < root.paintRow.knobRects.length
                    ? root.paintRow.knobRects[index] : Qt.rect(0, 0, 0, 0)

            objectName: root.controlPrefix + "Knob" + parameterId
            x: knobRect.x
            y: knobRect.y
            width: knobRect.width
            height: knobRect.height
            value: root.model.values[parameterId]
            displayText: root.model.displayText(parameterId, value)
            helpText: root.model.describe(parameterId, value)
            dragText: root.model.consoleText(parameterId, value)
            editScope: ParameterEditScope {
                control: knob
                owner: root.model
                parameterId: knob.parameterId
                cancelPointer: function() { if (knob) { knob.cancelPointerEdit(); } }
            }
            onDiscreteEdited: function(value) { root.model.setValue(parameterId, value); }
            onResetRequested: root.model.resetParameter(parameterId)
            onFeedback: function(text, hints) { root.feedback(text, hints); }

            Binding {
                target: knob
                property: "color"
                when: knob.index < root.knobColors.length
                value: knob.index < root.knobColors.length ? root.knobColors[knob.index] : "transparent"
            }
        }
    }
    CycleIconButton {
        objectName: root.controlPrefix + "Enable"
        x: root.paintRow.enableRect.x
        y: root.paintRow.enableRect.y
        width: root.paintRow.enableRect.width
        height: root.paintRow.enableRect.height
        iconCell: Qt.point(5, 5)
        helpText: "Enable effect"
        checked: root.model.effectEnabled
        onClicked: root.model.toggleEnabled()
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
}
