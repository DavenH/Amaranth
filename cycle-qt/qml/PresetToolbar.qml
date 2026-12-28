import QtQuick
import Cycle.Native 1.0

PresetToolbarItem {
    id: toolbar
    objectName: "originalPresetToolbar"
    property bool saveEnabled: true
    property bool navigationEnabled: true
    signal saveRequested()
    signal browserRequested()
    signal previousRequested()
    signal nextRequested()
    signal feedback(string text, var hints)

    function activate(index) {
        if (index === 0) {
            saveRequested();
        } else if (index === 1) {
            browserRequested();
        } else if (index === 2) {
            previousRequested();
        } else {
            nextRequested();
        }
    }

    CalloutToolbar {
        anchors.fill: parent
        toolbar: parent
        caption: qsTr("Preset")
        namePrefix: "preset"
        accessibleName: qsTr("Preset controls")
        buttonNames: ["presetSave", "presetBrowser", "presetPrevious", "presetNext"]
        enabledButtons: [toolbar.saveEnabled, true, toolbar.navigationEnabled, toolbar.navigationEnabled]
        onActivated: function(index) { toolbar.activate(index); }
        onFeedback: function(text, hints) { toolbar.feedback(text, hints); }
    }
}
