import QtQuick
import Cycle.Native 1.0

WaveformCanvas {
    id: root
    objectName: "guideCurveCanvas"
    required property var model
    property var editor: null
    namePrefix: "guide"
    source: model ? model.source : null
    outlineWidth: editor ? editor.outlineWidth : 1
    hoverNavigationFeedback: false
    plotUnderlay: Component {
        Item {
            GuideBackgroundItem {
                objectName: "guideCurveBackground"
                anchors.fill: parent
                viewport: root.viewportModel
                levels: root.model ? root.model.levels : [0, 0, 0]
            }
            PointOverlayItem {
                objectName: "guidePointInterceptLine"
                anchors.fill: parent
                viewport: root.viewportModel
                source: root.editor ? root.editor.source : null
                interceptLine: true
            }
        }
    }
    plotOverlay: Component {
        Item {
            PointOverlayItem {
                objectName: "guidePointOverlay"
                anchors.fill: parent
                viewport: root.viewportModel
                source: root.editor ? root.editor.source : null
            }
            GuidePointInputItem {
                id: pointInput
                objectName: "guidePointInput"
                anchors.fill: parent
                viewport: root.viewportModel
                model: root.editor
                enabled: root.editor !== null

                PointHoverHandler {
                    input: pointInput
                    onEntered: root.reportViewportFeedback()
                }
            }
        }
    }
    SelectionOverlayItem {
        objectName: "guideSelectionOverlay"
        z: 4
        x: root.drawableRect.x
        y: root.drawableRect.y
        width: root.drawableRect.width
        height: root.drawableRect.height
        viewport: root.viewportModel
        source: root.editor ? root.editor.source : null
    }
}
