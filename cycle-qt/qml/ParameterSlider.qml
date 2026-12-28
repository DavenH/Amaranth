import QtQuick
import QtQuick.Window

CycleSlider {
    id: slider

    // Borrows the normalized parameter model protocol; CycleSlider owns input/paint.
    required property QtObject model
    required property int parameterId
    readonly property bool editing: parameterScope.editing
    editScope: parameterScope
    property bool resetAvailable: true
    property bool middlePositioning: false
    ordinaryButtons: Qt.LeftButton | (middlePositioning && !resetAvailable ? Qt.MiddleButton : Qt.NoButton)
    property alias captureEdit: parameterScope.captureEdit
    property var submitDiscreteEdit: function(index, value, wheel) {
        return slider.model ? slider.model.setValue(index, value) : false;
    }
    readonly property real modelValue: model && parameterId >= 0 && parameterId < model.values.length
        ? model.values[parameterId] : 0

    enabled: model !== null
    value: modelValue
    helpText: model ? model.describe(parameterId, value) : ""
    Accessible.description: helpText

    function cancelEdit() { parameterScope.cancel(); }
    function reportFeedback() {
        feedback(helpText, {
            keys: editing ? "Arrows, Home, End, Esc (cancel)" : "Arrows, Home, End",
            left: true, right: false, scroll: true,
            middle: (resetAvailable || middlePositioning) && slider.model !== null && !slider.model.editing
        });
    }

    onDiscreteEdited: function(value, wheel) {
        const control = slider;
        if (parameterScope.valid()) {
            parameterScope.update(value);
        } else if (!pressed && slider.model) {
            submitDiscreteEdit(parameterId, value, wheel);
        }
        if (control) {
            control.valueSyncRequested();
        }
    }
    onValueSyncRequested: value = Qt.binding(function() { return slider.modelValue; })
    ParameterEditScope {
        id: parameterScope
        control: slider
        owner: slider.model
        parameterId: slider.parameterId
        cancelPointer: function() { if (slider) { slider.cancelPointerEdit(); } }
    }
    Shortcut {
        sequence: "Esc"
        context: Qt.WindowShortcut
        enabled: slider.visible && slider.editing && slider.model !== null && slider.model.editing
        onActivated: slider.cancelEdit()
    }
    MouseArea {
        objectName: slider.objectName + "MiddleInput"
        anchors.fill: parent
        enabled: slider.resetAvailable
        acceptedButtons: Qt.MiddleButton
        preventStealing: true
        onPressed: function(mouse) {
            const control = slider;
            if (slider.resetAvailable && slider.model) {
                slider.model.resetParameter(slider.parameterId);
                if (control) {
                    control.valueSyncRequested();
                    control.reportFeedback();
                }
            }
        }
    }
}
