import QtQuick
import QtQuick.Templates as T
import Cycle.Native 1.0

T.Slider {
    id: control

    property string label
    property bool sourceCaption: false
    property real labelFontHeight: sourceCaption ? 9.5 : 0
    property color color: Qt.rgba(1, 0.8, 0.27, 1)
    property bool depthVisible: false
    property real viewDepth: 1
    property string helpText
    property bool feedbackVisible: false
    property real feedbackValue: 0
    property bool originalWheelInput: false
    property real keyboardStep: 0
    property QtObject editScope: null
    property int ordinaryButtons: Qt.LeftButton | Qt.MiddleButton
    readonly property bool nativeCaption: labelFontHeight > 0 && orientation === Qt.Horizontal
    readonly property real inputInset: paintLoader.item ? paintLoader.item.inputInset : 0
    signal discreteEdited(real value, bool wheel)
    signal valueSyncRequested()
    signal depthEdited(real depth)
    signal feedback(string text, var hints)

    function cancelPointerEdit() { pointerBinding.cancel(); }

    function reportFeedback() {
        feedback(helpText, {
            keys: "Arrows, Home, End", left: true, right: depthVisible, scroll: true, middle: false
        });
    }

    implicitWidth: 200
    implicitHeight: 25
    padding: 0
    leftPadding: orientation === Qt.Horizontal ? inputInset : 0
    rightPadding: leftPadding
    topPadding: orientation === Qt.Vertical ? inputInset : 0
    bottomPadding: topPadding
    from: 0
    to: 1
    stepSize: 0
    live: true
    hoverEnabled: true
    wheelEnabled: true
    focusPolicy: Qt.StrongFocus
    pressed: pointerInput.pressed
    Accessible.name: label
    onMoved: {
        if (wheelIntent.dispatching) {
            discreteEdited(value, true);
        } else {
            valueSyncRequested();
        }
        if (!pressed) {
            Qt.callLater(control.valueSyncRequested);
        }
        reportFeedback();
    }
    onHoveredChanged: {
        if (hovered) {
            reportFeedback();
        }
    }
    onActiveFocusChanged: {
        if (activeFocus) {
            reportFeedback();
        }
    }
    onValueChanged: {
        if (!pointerInput.pressed && (hovered || activeFocus)) {
            reportFeedback();
        }
    }
    Keys.onPressed: function(event) {
        let next = value;
        if (event.key === Qt.Key_Home || event.key === Qt.Key_End) {
            next = event.key === Qt.Key_Home ? from : to;
        } else if (event.key === Qt.Key_Right || event.key === Qt.Key_Up) {
            next += keyboardStep > 0 ? keyboardStep : (stepSize > 0 ? stepSize : 0.001);
        } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Down) {
            next -= keyboardStep > 0 ? keyboardStep : (stepSize > 0 ? stepSize : 0.001);
        } else {
            return;
        }
        if (stepSize > 0) {
            next = from + Math.round((next - from) / stepSize) * stepSize;
        }
        const requested = Math.max(from, Math.min(to, next));
        if (requested !== value) {
            discreteEdited(requested, false);
        }
        reportFeedback();
        event.accepted = true;
    }
    Keys.onReleased: function(event) {
        // Modifier restoration already ran in the window filter; native input owns the held press.
        event.accepted = pointerInput.pressed;
    }

    Connections {
        target: control
        function onPressedChanged() {
            if (control.pressed) {
                wheelIntent.dispatching = false;
            }
        }
        function onVisibleChanged() {
            Qt.callLater(control.valueSyncRequested);
        }
    }
    WheelHandler {
        id: wheelIntent
        target: null
        enabled: control.wheelEnabled
        blocking: control.originalWheelInput
        property bool dispatching: false

        function finishEvent() { dispatching = false; }
        onWheel: function(event) {
            if (control.originalWheelInput) {
                event.accepted = true;
                if (event.buttons === Qt.NoButton && paintLoader.item) {
                    const next = paintLoader.item.wheelValue(control.value, control.from, control.to,
                        control.stepSize, event.angleDelta.x, event.angleDelta.y, event.inverted);
                    if (next !== control.value) {
                        control.discreteEdited(next, true);
                    }
                    control.valueSyncRequested();
                    control.reportFeedback();
                }
                return;
            }
            // Observe intent only; T.Slider still owns wheel direction, gain and clamping.
            dispatching = true;
            Qt.callLater(wheelIntent.finishEvent);
            event.accepted = false;
        }
    }

    handle: Item {
        implicitWidth: 0
        implicitHeight: 0
    }
    background: Loader {
        id: paintLoader
        anchors.fill: parent
        sourceComponent: control.depthVisible ? morphPaint : plainPaint
    }
    Component {
        id: plainPaint
        HSliderItem {
            feedbackVisible: control.feedbackVisible
            feedbackValue: control.feedbackValue
            value: control.value
            orientation: control.orientation
            label: control.nativeCaption ? "" : control.label
            labelFontHeight: control.labelFontHeight
            color: control.color
        }
    }
    Component {
        id: morphPaint
        MorphSliderItem {
            id: depthPaint
            feedbackVisible: control.feedbackVisible
            feedbackValue: control.feedbackValue
            value: control.value
            orientation: control.orientation
            label: control.nativeCaption ? "" : control.label
            labelFontHeight: control.labelFontHeight
            color: control.color
            depth: control.viewDepth

        }
    }
    NativeText {
        anchors.fill: parent
        leftPadding: 4
        rightPadding: 4
        text: control.nativeCaption ? control.label : ""
        visible: control.nativeCaption
        font.pixelSize: 10
        font.hintingPreference: Font.PreferFullHinting
        color: control.enabled ? "#b8b8b8" : "#888888"
        horizontalAlignment: Text.AlignRight
        verticalAlignment: Text.AlignVCenter
    }
    QtControlPointerItem {
        id: pointerInput
        objectName: control.objectName + "PointerInput"
        anchors.fill: parent
        z: 1
        focusTarget: control
        value: control.value
        minimum: control.from
        maximum: control.to
        interval: control.stepSize
        style: control.orientation === Qt.Horizontal
            ? QtControlPointerItem.LinearHorizontal : QtControlPointerItem.LinearVertical
        mirrored: control.mirrored
        ordinaryButtons: control.ordinaryButtons
        blockedMovementButtons: Qt.RightButton
    }
    ControlPointerBinding {
        id: pointerBinding
        pointer: pointerInput
        editScope: control.editScope
        onStarted: control.reportFeedback()
        onUpdated: control.reportFeedback()
        onSettled: {
            const item = control;
            item.valueSyncRequested();
            if (item) {
                item.reportFeedback();
            }
        }
    }
    // Right-drag depth uses the full paint width, not the inset position track.
    // Keep this above the control: a background item loses right clicks to T.Slider.
    MouseArea {
        anchors.fill: parent
        z: 2
        enabled: control.depthVisible
        acceptedButtons: Qt.RightButton
        preventStealing: true
        cursorShape: Qt.SizeHorCursor
        onPressed: function(mouse) {
            control.depthEdited(paintLoader.item.depthFromPointer(mouse.x));
            control.reportFeedback();
        }
        onPositionChanged: function(mouse) {
            if (pressed) {
                control.depthEdited(paintLoader.item.depthFromPointer(mouse.x));
                control.reportFeedback();
            }
        }
    }
    HoverHandler {
        cursorShape: control.orientation === Qt.Horizontal ? Qt.SizeHorCursor : Qt.SizeVerCursor
    }
}
