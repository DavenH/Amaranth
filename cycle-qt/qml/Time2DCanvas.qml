import QtQuick
import Cycle.Native 1.0

ProcessedWaveformCanvas {
    id: canvas
    required property var editor
    required property DepthLineSource depthSource
    outlineWidth: editor ? editor.outlineWidth : 1
    hoverNavigationFeedback: false

    lateDecoration: Component {
        CurveGuideTagItem {
            objectName: "timeCurveGuideTags"
            anchors.fill: parent
            source: canvas.source
            viewport: canvas.viewportModel
        }
    }
    preCurveOverlay: Component {
        PointOverlayItem {
            objectName: "timePointInterceptLine"
            anchors.fill: parent
            viewport: canvas.viewportModel
            source: canvas.editor ? canvas.editor.source : null
            interceptLine: true
        }
    }
    Item {
        x: canvas.drawableRect.x
        y: canvas.drawableRect.y
        width: canvas.drawableRect.width
        height: canvas.drawableRect.height
        clip: true
        z: 2

        DepthLineItem {
            objectName: "timeDepthLinePresentation"
            anchors.fill: parent
            viewport: canvas.viewportModel
            source: canvas.depthSource
        }
        PointOverlayItem {
            objectName: "timePointOverlay"
            anchors.fill: parent
            viewport: canvas.viewportModel
            source: canvas.editor ? canvas.editor.source : null
        }
        TimePointInputItem {
            id: input
            objectName: "timePointInput"
            anchors.fill: parent
            viewport: canvas.viewportModel
            model: canvas.editor
            enabled: canvas.editor !== null

            PointHoverHandler {
                input: parent
                onEntered: canvas.reportViewportFeedback()
            }
        }
    }
    SelectionOverlayItem {
        objectName: "timeSelectionOverlay"
        z: 4
        x: canvas.drawableRect.x
        y: canvas.drawableRect.y
        width: canvas.drawableRect.width
        height: canvas.drawableRect.height
        viewport: canvas.viewportModel
        source: canvas.editor ? canvas.editor.source : null
    }
}
