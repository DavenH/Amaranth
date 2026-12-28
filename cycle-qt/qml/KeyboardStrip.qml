import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

KeyboardItem {
    id: keyboard
    objectName: "originalKeyboard"
    signal feedback(string text, var hints)

    function reportKeyboardFeedback(text) {
        feedback(text, {
            keys: "", left: true, right: true, scroll: true, middle: false
        });
    }
    function reportScrollFeedback(text) {
        feedback(text, {
            keys: "", left: true, right: false, scroll: false, middle: false
        });
    }

    HoverHandler {
        onHoveredChanged: {
            if (hovered && !scrollDown.hovered && !scrollUp.hovered) {
                keyboard.reportKeyboardFeedback(qsTr("Play notes, select the audition key with right-click, or scroll the keyboard"));
            }
        }
    }
    Connections {
        target: keyboard.model
        function onFeedback(text) { keyboard.reportKeyboardFeedback(text); }
    }

    Button {
        id: scrollDown
        objectName: "keyboardScrollDown"
        readonly property rect bounds: keyboard.model ? keyboard.model.scrollDownRect : Qt.rect(0, 0, 0, 0)
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        visible: keyboard.model !== null && keyboard.model.canScrollDown
        padding: 0
        horizontalPadding: 0
        verticalPadding: 0
        hoverEnabled: true
        Accessible.name: qsTr("Scroll keyboard down an octave")
        background: null
        contentItem: KeyboardScrollItem {
            up: false
            pressed: scrollDown.down
            hovered: scrollDown.hovered
        }
        onHoveredChanged: {
            if (hovered) {
                keyboard.reportScrollFeedback(Accessible.name);
            }
        }
        onActiveFocusChanged: {
            if (activeFocus) {
                keyboard.reportScrollFeedback(Accessible.name);
            }
        }
        onClicked: {
            keyboard.model.scrollOctave(-1);
            keyboard.reportScrollFeedback(Accessible.name);
        }
    }

    Button {
        id: scrollUp
        objectName: "keyboardScrollUp"
        readonly property rect bounds: keyboard.model ? keyboard.model.scrollUpRect : Qt.rect(0, 0, 0, 0)
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        visible: keyboard.model !== null && keyboard.model.canScrollUp
        padding: 0
        horizontalPadding: 0
        verticalPadding: 0
        hoverEnabled: true
        Accessible.name: qsTr("Scroll keyboard up an octave")
        background: null
        contentItem: KeyboardScrollItem {
            up: true
            pressed: scrollUp.down
            hovered: scrollUp.hovered
        }
        onHoveredChanged: {
            if (hovered) {
                keyboard.reportScrollFeedback(Accessible.name);
            }
        }
        onActiveFocusChanged: {
            if (activeFocus) {
                keyboard.reportScrollFeedback(Accessible.name);
            }
        }
        onClicked: {
            keyboard.model.scrollOctave(1);
            keyboard.reportScrollFeedback(Accessible.name);
        }
    }
}
