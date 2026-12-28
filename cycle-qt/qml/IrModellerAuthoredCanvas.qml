import QtQuick
import Cycle.Native 1.0

FlatPointAuthoredCanvas {
    id: canvas
    required property var graphicSource
    namePrefix: "irModeller"

    graphicUnderlay: Component {
        IrModellerGraphicItem {
            objectName: "irModellerGraphic"
            anchors.fill: parent
            source: canvas.graphicSource
            viewport: canvas.viewportModel
        }
    }
    pointInput: Component {
        IrModellerPointInputItem {
            id: pointInput
            objectName: "irModellerPointInput"
            anchors.fill: parent
            viewport: canvas.viewportModel
            model: canvas.editor
            enabled: canvas.editor !== null

            PointHoverHandler {
                input: pointInput
                onEntered: canvas.reportViewportFeedback()
            }
        }
    }
}
