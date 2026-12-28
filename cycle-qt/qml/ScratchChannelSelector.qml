import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

ComboBox {
    id: selector
    required property var owner
    property var capturedMenu: null
    property var choices: []
    signal feedback(string text, var hints)

    enabled: owner !== null && owner.valid
    model: choices
    textRole: "text"
    displayText: selector.owner && selector.owner.scratchChannel >= 0
        ? String(selector.owner.scratchChannel + 1) : "\u2013"
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    wheelEnabled: false
    padding: 0
    implicitWidth: 26
    implicitHeight: 26
    font.pixelSize: 11
    palette.window: "#212121"
    palette.text: "#b3b3b3"
    palette.buttonText: "#b3b3b3"
    palette.highlight: "#171717"
    palette.highlightedText: "#dedbd4"
    Accessible.name: qsTr("Scratch channel")
    Accessible.description: qsTr("Set scratch channel")

    function captureMenu() {
        const menu = selector.owner ? selector.owner.captureScratchMenu() : null;
        capturedMenu = menu && menu.choices ? menu : null;
        choices = capturedMenu ? capturedMenu.choices : [];
        currentIndex = selector.owner ? selector.owner.scratchChannel + 1 : -1;
    }

    function retireMenu() {
        capturedMenu = null;
        popup.close();
    }

    function reportFeedback() {
        feedback(qsTr("Set scratch channel"), {
            keys: popup.visible ? "Up/Down, Enter, Esc" : "Up/Down, Space (open)",
            left: true, right: false, scroll: false, middle: false
        });
    }

    onActivated: function(index) {
        const menu = capturedMenu;
        capturedMenu = null;
        if (menu && index >= 0 && index < menu.choices.length) {
            selector.owner.setScratch(menu.source, menu.choices[index].target);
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
    Keys.onPressed: function(event) {
        if (!popup.visible && [Qt.Key_Up, Qt.Key_Down, Qt.Key_Space,
                              Qt.Key_Return, Qt.Key_Enter].indexOf(event.key) >= 0) {
            captureMenu();
        }
        event.accepted = false;
    }

    Connections {
        target: selector.owner
        function onChanged() { selector.retireMenu(); }
        function onScratchChoicesInvalidated() { selector.retireMenu(); }
    }
    Connections {
        target: selector.popup
        function onAboutToShow() {
            if (selector.capturedMenu === null) {
                selector.captureMenu();
            }
        }
        function onClosed() {
            const closingMenu = selector.capturedMenu;
            Qt.callLater(function() {
                if (selector.capturedMenu === closingMenu) {
                    selector.capturedMenu = null;
                }
            });
        }
    }

    contentItem: Item {}
    indicator: Item {}
    background: IndexedComboItem {
        text: selector.displayText
        pressed: selector.down
        enabled: selector.enabled
        backgroundColour: "#212121"
        outlineColour: "#000000"
        textColour: "#b3b3b3"
    }

    delegate: ItemDelegate {
        required property var modelData
        required property int index
        objectName: "scratchChoice" + modelData.target.channel
        width: selector.popup.width
        height: 24
        text: modelData.text
        font: selector.font
        highlighted: selector.highlightedIndex === index
        contentItem: NativeText {
            text: parent.text
            font: parent.font
            color: parent.highlighted ? "#dedbd4" : "#b3b3b3"
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle { color: parent.highlighted ? "#171717" : "#212121" }
    }

    popup.width: Math.max(54, selector.width)
}
