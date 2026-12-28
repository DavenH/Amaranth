import QtQuick
import Cycle.Native 1.0

WaveformCanvas {
    id: canvas
    required property var editor
    property DepthLineSource depthSource: null
    property real playbackPosition: 0
    outlineWidth: editor ? editor.outlineWidth : 1
    hoverNavigationFeedback: false

    lateDecoration: Component {
        CurveGuideTagItem {
            objectName: "envelopeCurveGuideTags"
            anchors.fill: parent
            source: canvas.source
            viewport: canvas.viewportModel
        }
    }
    plotUnderlay: Component {
        PointOverlayItem {
            objectName: "envelopePointInterceptLine"
            anchors.fill: parent
            viewport: canvas.viewportModel
            source: canvas.editor ? canvas.editor.source : null
            interceptLine: true
        }
    }
    plotOverlay: Component {
        Item {
            EnvelopePlaybackItem {
                objectName: "envelopePlaybackCursor"
                anchors.fill: parent
                viewport: canvas.viewportModel
                position: canvas.playbackPosition
            }
            DepthLineItem {
                objectName: "envelopeDepthLinePresentation"
                anchors.fill: parent
                viewport: canvas.viewportModel
                source: canvas.depthSource
            }
            PointOverlayItem {
                objectName: "envelopePointOverlay"
                anchors.fill: parent
                viewport: canvas.viewportModel
                source: canvas.editor ? canvas.editor.source : null
            }
            EnvelopePointInputItem {
                objectName: "envelopePointInput"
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
    }
    SelectionOverlayItem {
        objectName: "envelopeSelectionOverlay"
        z: 4
        x: canvas.drawableRect.x
        y: canvas.drawableRect.y
        width: canvas.drawableRect.width
        height: canvas.drawableRect.height
        viewport: canvas.viewportModel
        source: canvas.editor ? canvas.editor.source : null
    }
}
