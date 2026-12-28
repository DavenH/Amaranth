import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Window {
    id: window
    objectName: "settingsWindow"
    required property var model
    property Window ownerWindow: null
    property bool ownerClosing: false
    required property var audioModel
    required property var visualModel
    readonly property alias frame: qualityPane.frame
    readonly property alias visualFrame: visualPane.frame
    readonly property bool choicePopupOpen: audioPane.choicePopupOpen || qualityPane.choicePopupOpen

    transientParent: ownerWindow
    modality: Qt.ApplicationModal
    flags: Qt.Dialog
    title: model.captions.title
    width: model.preferredSize.width
    height: model.preferredSize.height
    minimumWidth: visualModel.windowFacts.minimumWidth
    minimumHeight: visualModel.windowFacts.minimumHeight
    color: "#141414"
    visible: false

    function focusActivePane() {
        if (tabs.currentIndex === 0) {
            audioPane.focusInitialControl();
        } else if (tabs.currentIndex === 1) {
            visualPane.focusInitialControl();
        } else {
            qualityPane.focusInitialControl();
        }
    }
    function updateAudioAdmission() {
        if (audioModel) {
            audioModel.setActive(visible && tabs.currentIndex === 0 && !ownerClosing);
        }
    }
    function openSettings() {
        if (!ownerClosing && ownerWindow && ownerWindow.visible) {
            model.refresh();
            visualModel.refresh();
            tabs.setCurrentIndex(0);
            x = ownerWindow.x + (ownerWindow.width - width) / 2;
            y = ownerWindow.y + (ownerWindow.height - height) / 2;
            show();
            raise();
            requestActivate();
            updateAudioAdmission();
            focusActivePane();
        }
    }
    function retire() {
        ownerClosing = true;
        updateAudioAdmission();
        if (model) {
            model.retireChoices();
        }
        close();
    }
    onVisibleChanged: {
        updateAudioAdmission();
        if (!visible && model) {
            model.retireChoices();
            if (!ownerClosing && ownerWindow && ownerWindow.visible) {
                ownerWindow.requestActivate();
            }
        }
    }
    Shortcut {
        sequence: "Esc"
        context: Qt.WindowShortcut
        enabled: window.visible && !window.choicePopupOpen
        onActivated: window.close()
    }

    TabBar {
        id: tabs
        objectName: "settingsTabs"
        width: parent.width
        height: window.visualModel.windowFacts.tabDepth
        currentIndex: 0
        background: Rectangle { color: "#141414" }
        component SettingsTab: TabButton {
            width: 100
            height: tabs.height
            contentItem: NativeText {
                text: parent.text
                color: "#e0e0e0"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                color: parent.checked ? "#202020" : "#141414"
                border.color: parent.visualFocus ? "#c2c2c2" : "#505050"
            }
        }
        SettingsTab {
            objectName: "audioSettingsTab"
            text: window.audioModel.captions.tab
        }
        SettingsTab {
            objectName: "visualSettingsTab"
            text: window.visualModel.captions.tab
        }
        SettingsTab {
            objectName: "qualitySettingsTab"
            text: window.model.captions.tab
        }
        onCurrentIndexChanged: {
            window.updateAudioAdmission();
            if (window.model) {
                window.model.retireChoices();
            }
        }
    }

    Rectangle {
        x: 0
        y: tabs.height
        width: parent.width
        height: parent.height - y
        color: "#131313"
        Rectangle {
            width: 1
            height: parent.height
            color: "#66000000"
        }
        Rectangle {
            x: parent.width - 1
            width: 1
            height: parent.height
            color: "#66000000"
        }
        Rectangle {
            y: parent.height - 1
            width: parent.width
            height: 1
            color: "#66000000"
        }
    }
    AudioSettingsPane {
        id: audioPane
        x: 1
        y: tabs.height
        width: parent.width - 2
        height: parent.height - y - 1
        model: window.audioModel
        dialogHeight: window.height
        visible: tabs.currentIndex === 0
    }
    VisualSettingsPane {
        id: visualPane
        x: 1
        y: tabs.height
        width: parent.width - 2
        height: parent.height - y - 1
        model: window.visualModel
        visible: tabs.currentIndex === 1
    }
    QualitySettingsPane {
        id: qualityPane
        x: 1
        y: tabs.height
        width: parent.width - 2
        height: parent.height - y - 1
        model: window.model
        dialogHeight: window.height
        visible: tabs.currentIndex === 2
    }
}
