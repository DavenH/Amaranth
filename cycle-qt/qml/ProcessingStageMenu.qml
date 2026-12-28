import QtQuick

OriginalMenu {
    id: root
    objectName: "displayedProcessingStageMenu"
    required property var model
    required property var openingModel
    signal feedback(string text, var hints)

    title: model ? model.processingStageTitle : ""
    enabled: !!model && openingModel === model && model.openingValid

    onModelChanged: close()

    Component.onCompleted: {
        for (const descriptor of model ? model.processingStageRows : []) {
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
            checked: !!root.model && root.model.processingStageCheckedActions[String(descriptor.stage)] === true
            enabled: root.enabled && root.model.processingStageEnabledActions[String(descriptor.stage)] === true
            onTriggered: {
                const owner = root.openingModel;
                if (owner && owner === root.model && enabled) {
                    owner.selectProcessingStage(descriptor.stage);
                }
            }
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
}
