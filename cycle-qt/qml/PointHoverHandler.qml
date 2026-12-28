import QtQuick

HoverHandler {
    id: handler
    required property var input
    blocking: false
    property point previousPosition: Qt.point(0, 0)
    property bool havePosition: false
    property int entrySerial: 0
    readonly property bool inputPressed: input ? input.pressed : false
    signal entered()
    onInputChanged: ++entrySerial
    Component.onDestruction: {
        if (hovered && input) {
            input.leave();
        }
    }
    onInputPressedChanged: {
        if (input) {
            // A passive handler may miss captured moves and catch up on release.
            previousPosition = input.pointerPosition;
            havePosition = true;
        }
    }
    onHoveredChanged: {
        const serial = ++entrySerial;
        const target = input;
        if (hovered) {
            previousPosition = point.position;
            havePosition = true;
            entered();
            if (handler && target && handler.input === target && serial === handler.entrySerial
                    && handler.hovered && target.enabled && target.visible) {
                target.hoverAt(point.position.x, point.position.y, point.modifiers);
            }
        } else {
            havePosition = false;
            if (target) {
                target.leave();
            }
        }
    }
    onPointChanged: {
        const moved = !havePosition || previousPosition.x !== point.position.x
            || previousPosition.y !== point.position.y;
        previousPosition = point.position;
        havePosition = true;
        // HandlerPoint also changes for button/modifier updates.
        // Only pointer movement may locate a new hovered point.
        if (hovered && moved && point.pressedButtons === Qt.NoButton && !handler.input.pressed) {
            handler.input.hoverAt(point.position.x, point.position.y, point.modifiers);
        }
    }
}
