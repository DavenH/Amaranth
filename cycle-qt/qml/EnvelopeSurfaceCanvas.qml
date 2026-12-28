import QtQuick
import Cycle.Native 1.0

AuthoredSurfaceCanvas {
    id: canvas
    objectName: "originalEnvelopeSurfaceCanvas"
    required property var model

    function publishHover() {
        if (overlayModel) {
            overlayModel.setMouseOver(plotHovered);
        }
    }
    Connections {
        target: canvas
        function onOverlayModelChanged() { canvas.publishHover(); }
    }
    onPlotHoveredChanged: publishHover()
    Component.onCompleted: publishHover()
    namePrefix: "envelopeSurface"
    source: canvas.model ? canvas.model.source : null
    title: canvas.model ? canvas.model.title : ""

    pointInputComponent: Component {
        EnvelopeSurfacePointInputItem {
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

    plotUnderlay: Component {
        ColumnSurfaceItem {
            objectName: "envelopeColumnSurface"
            anchors.fill: parent
            source: canvas.model
            viewport: canvas.viewportModel
        }
    }
}
