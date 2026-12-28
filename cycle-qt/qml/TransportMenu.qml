import QtQuick

OriginalMenu {
    id: root
    objectName: "transportMenu"
    required property var model
    property var openingModel: null
    signal feedback(string text, var hints)

    title: model ? model.title : ""
    onAboutToShow: openingModel = model
    onModelChanged: {
        openingModel = null;
        close();
    }

    Component.onCompleted: {
        const rows = model ? model.rows : [];
        for (const descriptor of rows) {
            const factory = descriptor.action < 0 ? separatorFactory : commandFactory;
            const values = descriptor.action < 0 ? {} : { descriptor: descriptor };
            const item = factory.createObject(root.contentItem, values);
            if (item) {
                root.addItem(item);
            }
        }
    }

    Component {
        id: commandFactory
        OriginalMenuItem {
            required property var descriptor
            objectName: "transportMenuCommand" + descriptor.action
            text: descriptor.text
            description: descriptor.description
            shortcutText: descriptor.shortcutText
            enabled: !!root.model && root.model.enabledActions[String(descriptor.action)] === true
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
        id: separatorFactory
        OriginalMenuSeparator {}
    }
}
