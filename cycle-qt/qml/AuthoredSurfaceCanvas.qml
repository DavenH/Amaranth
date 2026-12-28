import QtQuick
import Cycle.Native 1.0

WaveformCanvas {
    id: canvas
    property var overlayModel: null
    property Component pointInputComponent: Component {
        SurfacePointInputItem {
            id: surfaceInput
            objectName: canvas.namePrefix + "surfaceInput"
            anchors.fill: parent
            model: canvas.overlayModel
            viewport: canvas.viewportModel
            enabled: canvas.overlayModel !== null

            PointHoverHandler {
                input: surfaceInput
            }
        }
    }

    function publishView() {
        if (overlayModel) {
            overlayModel.viewChanged(viewportModel);
        }
    }
    onOverlayModelChanged: publishView()
    Component.onCompleted: publishView()
    Connections {
        target: canvas.viewportModel
        function onPresentationChanged() { canvas.publishView(); }
        function onSourceChanged() { canvas.publishView(); }
    }

    plotLines: Component {
        SurfaceOverlayItem {
            objectName: canvas.namePrefix + "authoredLines"
            anchors.fill: parent
            source: canvas.overlayModel
            viewport: canvas.viewportModel
        }
    }

    plotOverlay: Component {
        Item {
            PointOverlayItem {
                objectName: canvas.namePrefix + "authoredPoints"
                anchors.fill: parent
                source: canvas.overlayModel ? canvas.overlayModel.source : null
                viewport: canvas.viewportModel
            }
            SurfaceOverlayItem {
                objectName: canvas.namePrefix + "guideTags"
                anchors.fill: parent
                source: canvas.overlayModel
                viewport: canvas.viewportModel
                tagsOnly: true
            }
            SelectionOverlayItem {
                objectName: canvas.namePrefix + "selectionOverlay"
                anchors.fill: parent
                source: canvas.overlayModel ? canvas.overlayModel.source : null
                viewport: canvas.viewportModel
            }
            Loader {
                objectName: canvas.namePrefix + "pointInputLoader"
                anchors.fill: parent
                sourceComponent: canvas.pointInputComponent
            }
        }
    }
}
