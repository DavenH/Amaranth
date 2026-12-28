import QtQuick
import Cycle.Native 1.0

AuthoredSurfaceCanvas {
    id: canvas
    objectName: "originalSpectrogramCanvas"
    required property var model
    namePrefix: "spectrogram"
    source: canvas.model ? canvas.model.source : null
    title: canvas.model ? canvas.model.title : ""

    plotUnderlay: Component {
        ColumnSurfaceItem {
            objectName: "spectrogramSurface"
            anchors.fill: parent
            source: canvas.model
            viewport: canvas.viewportModel
        }
    }
}
