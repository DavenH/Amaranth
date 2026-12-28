import QtQuick
import QtQuick.Controls.Basic

CycleOpenFileDialog {
    id: root
    objectName: "presetFileChooser"
    required property var controller
    required property var files
    required property var fileMenuModel
    title: qsTr("Open Cycle preset")
    dialogObjectName: "presetFileDialog"
    nameFilters: [qsTr("Cycle presets (*.cyc)")]
    enabled: controller.acceptingRequests && !files.saving && !files.formToken.length

    Connections {
        target: root.fileMenuModel
        function onOpenRequested() { root.open(); }
    }
    Shortcut {
        sequence: StandardKey.Open
        enabled: root.enabled && !root.opened && root.ownerWindow && root.ownerWindow.visible
        onActivated: root.open()
    }
}
