import QtQuick
import Cycle.Native 1.0

AuthoredSurfaceCanvas {
    id: canvas
    objectName: "originalWaveformSurfaceCanvas"
    required property var model
    property Component fallback: null
    namePrefix: "waveformSurface"
    source: canvas.model ? canvas.model.source : null
    title: canvas.model ? canvas.model.title : ""

    // A parent may supply the original ragged-column renderer. Layout eligibility
    // belongs to that model, not to this composition or the scalar render item.
    plotUnderlay: fallback ? fallback : scalarUnderlay

    Component {
        id: scalarUnderlay
        ScalarSurfaceItem {
            objectName: "waveformScalarSurface"
            anchors.fill: parent
            source: canvas.model
            viewport: canvas.viewportModel
        }
    }
}
