import QtQuick

OriginalMenu {
    id: root
    objectName: "vertexPointSizeMenu"
    required property var model
    required property var openingModel
    signal feedback(string text, var hints)

    title: model ? model.pointSizeTitle : ""
    enabled: !!model && openingModel === model && model.openingValid

    onModelChanged: close()

    Component.onCompleted: {
        for (const descriptor of model ? model.pointSizeRows : []) {
            const item = commandFactory.createObject(root.contentItem, { descriptor: descriptor });
            if (item) {
                root.addItem(item);
            }
        }
    }

    Component {
        id: commandFactory
        OriginalMenuItem {
            required property var descriptor
            objectName: descriptor.objectName
            text: descriptor.text
            checked: !!root.model && root.model.pointSizeCheckedActions[String(descriptor.scale)] === true
            enabled: root.enabled
            onTriggered: {
                const owner = root.openingModel;
                if (owner && owner === root.model && enabled) {
                    owner.selectPointSize(descriptor.scale);
                }
            }
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
}
