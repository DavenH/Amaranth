import QtQuick
import Cycle.Native 1.0

FocusScope {
    id: control

    property real value: 0.5
    property alias color: paint.color
    property bool drawValueText: true
    property bool originalWheelInput: false
    property QtObject editScope: null
    property string displayText
    property string helpText
    property string dragText
    readonly property bool editing: editScope !== null && editScope.editing
    readonly property real dragSensitivity: paint.dragSensitivity
    signal discreteEdited(real value, bool wheel)
    signal resetRequested()
    signal feedback(string text, var hints)

    activeFocusOnTab: true
    Accessible.role: Accessible.Dial
    Accessible.name: helpText

    function reportFeedback(text) {
        feedback(text, {
            keys: editing ? "Esc (cancel edit)" : "Arrows (+Shift fine)",
            left: true, right: true, scroll: true, middle: true
        });
    }
    onActiveFocusChanged: {
        if (activeFocus) {
            reportFeedback(helpText);
        }
    }

    function finish(cancel) {
        if (editScope) {
            if (cancel) {
                editScope.cancel();
            } else {
                editScope.commit();
            }
        }
    }
    function cancelPointerEdit() {
        if (knobPointer) {
            knobPointer.cancelInput(knobPointer.captureSerial);
        }
    }
    Component.onDestruction: dragBinding.cancel()

    KnobItem {
        id: paint
        anchors.fill: parent
        value: control.value
    }
    NativeText {
        anchors.fill: parent
        visible: control.drawValueText && width >= 12 && height >= 11
        text: control.displayText
        font.pixelSize: width < 26 ? 9 : 10
        font.hintingPreference: Font.PreferFullHinting
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: "#c4c4c4"
    }
    QtControlPointerItem {
        id: knobPointer
        anchors.fill: parent
        focusTarget: control
        value: control.value
        minimum: 0
        maximum: 1
        interval: 0
        style: QtControlPointerItem.RotaryVertical
        ordinaryButtons: Qt.LeftButton | Qt.RightButton
        onHoverEntered: control.reportFeedback(control.helpText)
    }
    ControlPointerBinding {
        id: dragBinding
        pointer: knobPointer
        editScope: control.editScope
        onStarted: control.reportFeedback(control.helpText)
        // Original feedback reports the previous accepted value before movement.
        onAboutToUpdate: control.reportFeedback(control.dragText)
        onSettled: control.reportFeedback(control.helpText)
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.MiddleButton
        preventStealing: true
        cursorShape: Qt.SizeVerCursor
        onPressed: {
            const item = control;
            item.forceActiveFocus();
            if (item) {
                item.resetRequested();
            }
            if (item) {
                item.reportFeedback(item.helpText);
            }
        }
        onReleased: control.reportFeedback(control.helpText)
        onCanceled: control.reportFeedback(control.helpText)
        onWheel: function(wheel) {
            if (!control.editing && (!control.originalWheelInput || wheel.buttons === Qt.NoButton)) {
                const delta = Math.abs(wheel.angleDelta.y) > Math.abs(wheel.angleDelta.x)
                        ? wheel.angleDelta.y : wheel.angleDelta.x;
                const value = control.originalWheelInput
                    ? paint.wheelValue(control.value, wheel.angleDelta.x, wheel.angleDelta.y, wheel.inverted)
                    : Math.max(0, Math.min(1, control.value + delta / 120 * 0.15));
                if (!control.originalWheelInput || value !== control.value) {
                    control.discreteEdited(value, true);
                }
                control.reportFeedback(control.helpText);
            }
            wheel.accepted = true;
        }
    }
    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Escape && editing) {
            finish(true);
            reportFeedback(helpText);
        } else if (!editing && (event.key === Qt.Key_Up || event.key === Qt.Key_Right
                || event.key === Qt.Key_Down || event.key === Qt.Key_Left)) {
            const step = event.modifiers & Qt.ShiftModifier ? 0.001 : 0.01;
            const sign = event.key === Qt.Key_Up || event.key === Qt.Key_Right ? 1 : -1;
            const requested = Math.max(0, Math.min(1, value + sign * step));
            if (requested !== value) {
                discreteEdited(requested, false);
            }
            reportFeedback(helpText);
        } else {
            event.accepted = false;
            return;
        }
        event.accepted = true;
    }
}
