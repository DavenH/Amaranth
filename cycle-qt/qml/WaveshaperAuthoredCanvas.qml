import QtQuick
import Cycle.Native 1.0

FlatPointAuthoredCanvas {
    id: canvas
    namePrefix: "waveshaper"

    pointInput: Component {
        WaveshaperPointInputItem {
            id: pointInput
            objectName: "waveshaperPointInput"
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
