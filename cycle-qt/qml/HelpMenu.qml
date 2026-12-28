import QtQuick

OriginalMenu {
    id: root
    objectName: "helpMenu"
    required property var model
    signal aboutRequested()
    signal feedback(string text, var hints)

    title: model.menuTitle
    Connections {
        target: root.model
        function onOpenRequested() { root.aboutRequested(); }
    }
    OriginalMenuItem {
        objectName: "aboutHelpAction"
        readonly property int menuId: root.model.menuId
        text: root.model.menuLabel
        onTriggered: root.model.trigger(menuId)
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
}
