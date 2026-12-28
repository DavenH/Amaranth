import QtQuick
import Cycle.Native 1.0

ToolToolbarItem {
    id: toolbar
    objectName: "originalToolToolbar"
    required property var model
    signal feedback(string text, var hints)

    CalloutToolbar {
        anchors.fill: parent
        toolbar: parent
        caption: qsTr("Tool")
        namePrefix: "tool"
        accessibleName: qsTr("Tool controls")
        buttonNames: ["toolSelector", "toolPencil", "toolAxe"]
        enabledButtons: [!!toolbar.model, !!toolbar.model, !!toolbar.model]
        checkedButtons: [toolbar.model && toolbar.model.tool === toolbar.toolForButton(0),
                         toolbar.model && toolbar.model.tool === toolbar.toolForButton(1),
                         toolbar.model && toolbar.model.tool === toolbar.toolForButton(2)]
        onActivated: function(index) {
            const owner = toolbar.model;
            if (owner) {
                owner.selectTool(toolbar.toolForButton(index));
            }
        }
        onFeedback: function(text, hints) { toolbar.feedback(text, hints); }
    }
}
