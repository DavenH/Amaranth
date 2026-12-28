import QtQuick

OriginalMenu {
    id: root
    objectName: "audioMenu"
    required property var model
    property var openingModel: null
    signal feedback(string text, var hints)
    signal modulationRequested()

    title: model ? model.title : ""
    onAboutToShow: {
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
                    appendRows(submenu, root.model.rangeRows);
                }
            } else {
                const factory = descriptor.action < 0 ? separatorFactory : commandFactory;
                const values = descriptor.action < 0 ? {} : { descriptor: descriptor };
                const item = factory.createObject(menu.contentItem, values);
                if (item) {
                    menu.addItem(item);
                }
            }
        }
    }
    Component.onCompleted: appendRows(root, model ? model.rows : [])

    Connections {
        target: root.model
        function onModulationRequested() { root.modulationRequested(); }
    }

    Component {
        id: commandFactory
        OriginalMenuItem {
            required property var descriptor
            objectName: descriptor.objectName
            text: descriptor.text
            checked: !!root.model && root.model.checkedActions[String(descriptor.action)] === true
            enabled: !!root.model && root.openingModel === root.model && root.model.openingValid
            onTriggered: {
                const owner = root.openingModel;
                if (owner && owner === root.model && enabled) {
                    owner.trigger(descriptor.action);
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
            enabled: !!root.model && root.openingModel === root.model && root.model.openingValid
        }
    }
    Component {
        id: separatorFactory
        OriginalMenuSeparator {}
    }
}
