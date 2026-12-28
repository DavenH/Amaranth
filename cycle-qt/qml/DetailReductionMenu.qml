import QtQuick

OriginalMenu {
    id: root
    objectName: "detailReductionMenu"
    required property var model
    required property var openingModel
    signal feedback(string text, var hints)

    title: model ? model.reductionTitle : ""
    enabled: !!model && openingModel === model && model.openingValid

    onModelChanged: close()

    Component.onCompleted: {
        for (const descriptor of model ? model.reductionRows : []) {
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
            checked: !!root.model && root.model.reductionCheckedActions[String(descriptor.factor)] === true
            enabled: root.enabled
            onTriggered: {
                const owner = root.openingModel;
                if (owner && owner === root.model && enabled) {
                    owner.selectReductionFactor(descriptor.factor);
                }
            }
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
}
