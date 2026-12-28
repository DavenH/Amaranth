import QtQuick

OriginalMenu {
    id: root
    objectName: "timeSurfaceColourMenu"
    required property var model
    property var openingModel: null
    signal feedback(string text, var hints)

    title: model ? model.title : ""
    enabled: !!model && openingModel === model && model.openingValid

    // Main calls this from the root View popup, never from a nested group.
    function captureOpening() {
        openingModel = model;
        if (openingModel) {
            openingModel.captureOpening();
        }
    }
    onModelChanged: {
        openingModel = null;
        close();
    }

    function appendRows(menu, rows) {
        for (const descriptor of rows) {
            if (descriptor.submenu) {
                const submenu = submenuFactory.createObject(menu, { descriptor: descriptor });
                if (submenu) {
                    menu.addMenu(submenu);
                    appendRows(submenu, descriptor.rows);
                }
            } else {
                const factory = descriptor.separator ? separatorFactory : commandFactory;
                const values = descriptor.separator ? {} : { descriptor: descriptor };
                const item = factory.createObject(menu.contentItem, values);
                if (item) {
                    menu.addItem(item);
                }
            }
        }
    }
    Component.onCompleted: appendRows(root, model ? model.rows : [])

    Component {
        id: commandFactory
        OriginalMenuItem {
            required property var descriptor
            objectName: descriptor.objectName
            text: descriptor.text
            checked: !!root.model && root.model.checkedActions[String(descriptor.style)] === true
            enabled: root.enabled
            onTriggered: {
                const owner = root.openingModel;
                if (owner && owner === root.model && enabled) {
                    owner.trigger(descriptor.style);
                }
            }
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
    Component {
        id: submenuFactory
        OriginalMenu {
            required property var descriptor
            objectName: descriptor.objectName
            title: descriptor.text
            palette: root.palette
            enabled: root.enabled
        }
    }
    Component {
        id: separatorFactory
        OriginalMenuSeparator {}
    }
}
