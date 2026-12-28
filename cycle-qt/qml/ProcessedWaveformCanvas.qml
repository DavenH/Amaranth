import QtQuick
import Cycle.Native 1.0

WaveformCanvas {
    id: canvas
    required property WaveformProcessedSource processedSource
    property Component preCurveOverlay: null

    plotUnderlay: Component {
        Item {
            id: layers
            Loader {
                anchors.fill: parent
                sourceComponent: canvas.preCurveOverlay
                z: -0.5
            }
            WaveformProcessedItem {
                objectName: "processedWaveformPresentation"
                anchors.fill: parent
                source: canvas.processedSource
                viewport: canvas.viewportModel
                hovered: canvas.plotHovered
                historyLayer.parent: layers
                historyLayer.z: -1

                // Keep original history, intercept line, fill/authored curve,
                // final IFFT outline, then point overlay submission order.
                outlineLayer.parent: canvas
                outlineLayer.x: canvas.drawableRect.x
                outlineLayer.y: canvas.drawableRect.y
                outlineLayer.z: 1
            }
        }
    }

}
