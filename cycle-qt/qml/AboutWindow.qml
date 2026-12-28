import QtQuick
import QtQuick.Window
import Cycle.Native 1.0

Window {
    id: window
    objectName: "aboutWindow"
    required property var model
    property Window ownerWindow: null
    property bool ownerClosing: false

    transientParent: ownerWindow
    modality: Qt.NonModal
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    title: model.menuLabel
    width: model.windowSize.width
    height: model.windowSize.height
    minimumWidth: width
    maximumWidth: width
    minimumHeight: height
    maximumHeight: height
    visible: false
    color: "black"

    function openAbout() {
        if (!ownerClosing && ownerWindow && ownerWindow.visible) {
            x = ownerWindow.x + (ownerWindow.width - width) / 2;
            y = ownerWindow.y + (ownerWindow.height - height) / 2;
            show();
            raise();
            requestActivate();
            closeButton.forceActiveFocus(Qt.PopupFocusReason);
        }
    }
    function retire() {
        ownerClosing = true;
        close();
    }
    onClosing: {
        if (!ownerClosing && ownerWindow && ownerWindow.visible) {
            ownerWindow.requestActivate();
        }
    }

    Image {
        objectName: "aboutBackground"
        anchors.fill: parent
        source: "qrc:/cycle-native/resources/cycle-v1/blackground.png"
        fillMode: Image.Stretch
        smooth: false
    }
    Image {
        objectName: "aboutLogo"
        readonly property rect bounds: window.model.frame.logo
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        source: "qrc:/cycle-native/resources/cycle-v1/cyclelogo.png"
        fillMode: Image.Pad
        smooth: false
    }
    NativeText {
        objectName: "aboutVersion"
        readonly property rect bounds: window.model.frame.version
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        text: window.model.version
        color: window.model.textColour
        font.pixelSize: window.model.textHeight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    NativeText {
        objectName: "aboutAttribution"
        readonly property rect bounds: window.model.frame.attribution
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        text: window.model.attribution
        color: window.model.textColour
        font.pixelSize: window.model.textHeight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    OriginalTextButton {
        id: closeButton
        objectName: "aboutClose"
        readonly property rect bounds: window.model.frame.close
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        text: window.model.closeText
        onClicked: window.close()
    }
    Shortcut {
        sequence: "Esc"
        context: Qt.WindowShortcut
        enabled: window.visible
        onActivated: window.close()
    }
}
