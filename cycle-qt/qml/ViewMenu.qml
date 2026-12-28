import QtQuick

OriginalMenu {
    id: root
    objectName: "viewMenu"
    required property var model
    required property var colourModel
    required property var processedModel
    property var openingModel: null
    readonly property bool optionsAvailable: !!model && openingModel === model && model.openingValid
    signal feedback(string text, var hints)

    title: qsTr("View")
    onAboutToShow: {
        timeSurfaceColourMenu.captureOpening();
        openingModel = model;
        if (openingModel) {
            openingModel.captureOpening();
        }
    }
    onModelChanged: {
        openingModel = null;
        close();
    }

    OriginalMenuItem {
        objectName: "waveformWaterfallAction"
        text: qsTr("Waveform waterfall")
        checkable: true
        enabled: root.processedModel !== null
        checked: root.processedModel ? root.processedModel.waterfall : false
        onTriggered: {
            if (root.processedModel) {
                root.processedModel.setWaterfall(checked);
            }
        }
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    OriginalMenuItem {
        objectName: "drawScalesAction"
        text: root.model ? root.model.scalesText : ""
        checked: !!root.model && root.model.scalesChecked
        enabled: root.optionsAvailable
        onTriggered: {
            const owner = root.openingModel;
            if (owner && owner === root.model && enabled) {
                owner.toggleScales();
            }
        }
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    OriginalMenuItem {
        objectName: "vertexHoverAction"
        text: root.model ? root.model.hoverOnlyText : ""
        checked: !!root.model && root.model.hoverOnlyChecked
        enabled: root.optionsAvailable
        onTriggered: {
            const owner = root.openingModel;
            if (owner && owner === root.model && enabled) {
                owner.toggleHoverOnly();
            }
        }
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    OriginalMenuSeparator {}
    TimeSurfaceColourMenu {
        id: timeSurfaceColourMenu
        model: root.colourModel
        palette: root.palette
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    ProcessingStageMenu {
        model: root.model
        openingModel: root.openingModel
        palette: root.palette
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    VertexPointSizeMenu {
        model: root.model
        openingModel: root.openingModel
        palette: root.palette
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
    DetailReductionMenu {
        model: root.model
        openingModel: root.openingModel
        palette: root.palette
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
}
