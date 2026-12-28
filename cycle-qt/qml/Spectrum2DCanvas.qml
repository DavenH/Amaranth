import QtQuick
import Cycle.Native 1.0

WaveformCanvas {
    id: canvas
    objectName: "originalSpectrum2DCanvas"
    required property var model
    property var overlayModel: null
    namePrefix: "spectrum"
    source: canvas.model ? canvas.model.source : null
    title: canvas.model ? canvas.model.title : ""
    outlineWidth: canvas.overlayModel ? canvas.overlayModel.outlineWidth : 1
    leftEditingAvailable: canvas.overlayModel ? canvas.overlayModel.leftEditingAvailable : false
    rightEditingAvailable: canvas.overlayModel ? canvas.overlayModel.rightEditingAvailable : false
    hoverNavigationFeedback: false
    readonly property bool plotHovered: plotHover.hovered
        && plotHover.point.position.x >= canvas.drawableRect.x
        && plotHover.point.position.y >= canvas.drawableRect.y
        && plotHover.point.position.x < canvas.drawableRect.x + canvas.drawableRect.width
        && plotHover.point.position.y < canvas.drawableRect.y + canvas.drawableRect.height

    property point reportedPosition: Qt.point(0, 0)
    property bool reportedInside: false
    property bool haveReportedPointer: false
    property int pointerSerial: 0

    // Only toolkit position/entry facts cross this boundary. The model owns
    // viewport inversion and the original processed-harmonic query.
    signal pointerPositionChanged(real x, real y, bool inside)
    signal pointerHintsChanged(var hints)
    signal pointerEntered(var hints)
    function reportPointerHints() {
        if (plotHovered) {
            pointerHintsChanged(viewportHints());
        }
    }
    onLeftEditingAvailableChanged: reportPointerHints()
    onRightEditingAvailableChanged: reportPointerHints()
    function reportPointer() {
        const point = Qt.point(plotHover.point.position.x - drawableRect.x,
            plotHover.point.position.y - drawableRect.y);
        const inside = plotHovered;
        if (haveReportedPointer && inside === reportedInside
                && (!inside || (point.x === reportedPosition.x && point.y === reportedPosition.y))) {
            return;
        }
        const entered = inside && !reportedInside;
        const serial = ++pointerSerial;
        reportedPosition = point;
        reportedInside = inside;
        haveReportedPointer = true;
        if (entered && !canvas.overlayModel) {
            reportViewportFeedback();
        }
        if (canvas && serial === canvas.pointerSerial) {
            pointerPositionChanged(point.x, point.y, inside);
        }
    }
    onPlotHoveredChanged: {
        reportPointer();
        reportPointerHints();
    }

    lateDecoration: Component {
        CurveGuideTagItem {
            objectName: "spectrumCurveGuideTags"
            anchors.fill: parent
            source: canvas.source
            viewport: canvas.viewportModel
        }
    }
    plotUnderlay: Component {
        Item {
            Spectrum2DItem {
                id: spectrum
                objectName: "spectrumPresentation"
                anchors.fill: parent

                source: canvas.model
                viewport: canvas.viewportModel
            }
            PlotScaleLabels {
                objectName: "spectrumScales"
                parent: canvas
                x: canvas.drawableRect.x
                y: canvas.drawableRect.y
                width: spectrum.width
                height: spectrum.height
                z: 1
                visible: canvas.plotHovered && canvas.viewportModel.drawScales
                ticks: spectrum.scaleTicks
            }
            PointOverlayItem {
                objectName: "spectrumPointInterceptLine"
                anchors.fill: parent
                source: canvas.overlayModel
                viewport: canvas.viewportModel
                interceptLine: true
            }
        }
    }
    plotOverlay: Component {
        Item {
            DepthLineItem {
                objectName: "spectrumDepthLinePresentation"
                anchors.fill: parent
                source: canvas.overlayModel ? canvas.overlayModel.depthSource : null
                viewport: canvas.viewportModel
            }
            PointOverlayItem {
                objectName: "spectrumPointOverlay"
                anchors.fill: parent
                source: canvas.overlayModel
                viewport: canvas.viewportModel
            }
            SelectionOverlayItem {
                objectName: "spectrumSelectionOverlay"
                anchors.fill: parent
                source: canvas.overlayModel
                viewport: canvas.viewportModel
            }
            SpectrumPointInputItem {
                objectName: "spectrumPointInput"
                anchors.fill: parent
                viewport: canvas.viewportModel
                model: canvas.overlayModel
                enabled: canvas.overlayModel !== null

                PointHoverHandler {
                    input: parent
                    onEntered: canvas.pointerEntered(canvas.viewportHints())
                }
            }
        }
    }

    HoverHandler {
        id: plotHover
        blocking: false
        onPointChanged: canvas.reportPointer()
    }
}
