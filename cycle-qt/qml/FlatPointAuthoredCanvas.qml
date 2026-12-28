import QtQuick
import Cycle.Native 1.0

WaveformCanvas {
    id: canvas
    required property var editor
    required property Component pointInput
    property Component graphicUnderlay: null
    outlineWidth: editor ? editor.outlineWidth : 1
    hoverNavigationFeedback: false
    leftEditingAvailable: editor ? editor.leftEditingAvailable : false
    rightEditingAvailable: editor ? editor.rightEditingAvailable : false

    plotUnderlay: Component {
        Item {
            Loader {
                anchors.fill: parent
                sourceComponent: canvas.graphicUnderlay
            }
            PointOverlayItem {
                objectName: canvas.namePrefix + "PointInterceptLine"
                anchors.fill: parent
                viewport: canvas.viewportModel
                source: canvas.editor ? canvas.editor.source : null
                interceptLine: true
            }
        }
    }
    plotOverlay: Component {
        Item {
            PointOverlayItem {
                objectName: canvas.namePrefix + "PointOverlay"
                anchors.fill: parent
                viewport: canvas.viewportModel
                source: canvas.editor ? canvas.editor.source : null
            }
            Loader {
                anchors.fill: parent
                sourceComponent: canvas.pointInput
            }
        }
    }
    SelectionOverlayItem {
        objectName: canvas.namePrefix + "SelectionOverlay"
        z: 4
        x: canvas.drawableRect.x
        y: canvas.drawableRect.y
        width: canvas.drawableRect.width
        height: canvas.drawableRect.height
        viewport: canvas.viewportModel
        source: canvas.editor ? canvas.editor.source : null
    }
}
