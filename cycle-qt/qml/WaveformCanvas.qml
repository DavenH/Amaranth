import QtQuick
import QtQuick.Controls.Basic as Basic
import Cycle.Native 1.0

Item {
    id: root
    objectName: namePrefix + "waveformCanvas"

    property string namePrefix: ""
    property string title: viewport.title
    property real outlineWidth: 1
    property bool hoverNavigationFeedback: true
    property bool middleZoomAvailable: false
    property bool pointEditingAvailable: false
    property bool leftEditingAvailable: pointEditingAvailable
    property bool rightEditingAvailable: pointEditingAvailable
    property string authoringKeys: ""
    // All numeric sources share viewport navigation, layered geometry and scale presentation.
    property alias source: viewport.source
    property Component plotUnderlay: null
    property Component plotLines: null
    property Component plotOverlay: null
    property Component lateDecoration: null
    readonly property WaveformViewportModel viewportModel: viewport
    readonly property rect drawableRect: viewport.plotRect
    readonly property bool plotHovered: plotHover.hovered
        && plotHover.point.position.x >= drawableRect.x
        && plotHover.point.position.y >= drawableRect.y
        && plotHover.point.position.x < drawableRect.x + drawableRect.width
        && plotHover.point.position.y < drawableRect.y + drawableRect.height
    signal feedback(string text, var hints)

    function viewportHints() {
        return {
            keys: authoringKeys.length > 0 ? authoringKeys : "Shift (pan), Ctrl/Meta (vertical zoom)",
            left: leftEditingAvailable, right: rightEditingAvailable, scroll: true, middle: middleZoomAvailable
        };
    }
    function reportViewportFeedback() {
        const navigation = qsTr("Scroll to zoom, Shift+scroll to pan, Ctrl/Meta+scroll to zoom vertically");
        feedback(middleZoomAvailable ? navigation + qsTr(", Middle drag to zoom") : navigation, viewportHints());
    }
    function reportScrollFeedback(text) {
        feedback(text, {
            keys: "", left: true, right: false, scroll: false, middle: false
        });
    }

    clip: true

    onWidthChanged: viewport.setExtent(width, height)
    onHeightChanged: viewport.setExtent(width, height)
    Component.onCompleted: viewport.setExtent(width, height)

    HoverHandler {
        id: plotHover
        blocking: false
    }

    WaveformViewportModel {
        id: viewport
        objectName: root.namePrefix + "waveformViewport"
    }

    Item {
        id: plot
        objectName: root.namePrefix + "plotRegion"
        x: viewport.plotRect.x
        y: viewport.plotRect.y
        width: viewport.plotRect.width
        height: viewport.plotRect.height
        clip: true

        WaveformBackgroundItem {
            objectName: root.namePrefix + "waveformBackground"
            anchors.fill: parent
            viewport: root.viewportModel
        }
        Loader {
            anchors.fill: parent
            sourceComponent: root.plotUnderlay
        }
        WaveformItem {
            id: waveform
            objectName: root.namePrefix + "nativeWaveform"
            anchors.fill: parent
            viewport: root.viewportModel
            hovered: root.plotHovered
            outlineWidth: root.outlineWidth
            onHoveredChanged: {
                if (hovered && root.hoverNavigationFeedback) {
                    root.reportViewportFeedback();
                }
            }

            // Observe wheel help without consuming native viewport navigation.
            WheelHandler {
                target: null
                blocking: false
                onWheel: function(event) {
                    root.reportViewportFeedback();
                    event.accepted = false;
                }
            }
        }
        Loader {
            anchors.fill: parent
            sourceComponent: root.plotLines
        }
        WaveformBackgroundItem {
            objectName: root.namePrefix + "waveformForeground"
            anchors.fill: parent
            viewport: root.viewportModel
            foreground: true
            visible: viewport.hasForeground
        }
        Loader {
            anchors.fill: parent
            sourceComponent: root.plotOverlay
        }
    }

    Item {
        objectName: root.namePrefix + "waveformScales"
        x: viewport.plotRect.x
        y: viewport.plotRect.y
        width: viewport.plotRect.width
        height: viewport.plotRect.height
        z: 3
        visible: waveform.hovered && viewport.drawScales
        clip: true

        PlotScaleLabels {
            anchors.fill: parent
            ticks: viewport.axisTicks
            horizontalY: viewport.axisTextStyle.top ? 0 : height - labelHeight - 1
        }
        NativeText {
            objectName: root.namePrefix + "waveformTitle"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: viewport.titleOffset.y
            anchors.rightMargin: -viewport.titleOffset.x
            height: 16
            width: Math.min(implicitWidth, Math.max(0, parent.width + 2 * viewport.titleOffset.x))
            font.pixelSize: 16
            color: "#999999"
            text: root.title
        }
        Loader {
            anchors.fill: parent
            sourceComponent: root.lateDecoration
        }
    }

    Basic.ScrollBar {
        id: horizontal
        objectName: root.namePrefix + "waveformHorizontalScroll"
        x: viewport.horizontalRect.x
        y: viewport.horizontalRect.y
        width: viewport.horizontalRect.width
        height: viewport.horizontalRect.height
        visible: width > 0 && height > 0
        orientation: Qt.Horizontal
        property string helpText: qsTr("Drag to scroll the waveform horizontally")
        policy: Basic.ScrollBar.AlwaysOn
        padding: 0
        minimumSize: width > 0 ? Math.min(1, 2 * height / width) : 1
        size: viewport.horizontalSize
        position: viewport.horizontalPosition
        onPositionChanged: {
            if (pressed) {
                viewport.setHorizontalStart(position);
                root.reportScrollFeedback(helpText);
            }
        }
        onPressedChanged: {
            if (pressed) {
                root.reportScrollFeedback(helpText);
            }
        }
        onActiveFocusChanged: {
            if (activeFocus) {
                root.reportScrollFeedback(helpText);
            }
        }
        contentItem: Item {}
        background: ViewportScrollbarItem {
            objectName: root.namePrefix + "waveformHorizontalPaint"
            anchors.fill: parent
            position: horizontal.visualPosition
            size: horizontal.visualSize
        }
        HoverHandler {
            cursorShape: Qt.SizeHorCursor
            onHoveredChanged: {
                if (hovered) {
                    root.reportScrollFeedback(horizontal.helpText);
                }
            }
        }
    }

    Basic.ScrollBar {
        id: vertical
        objectName: root.namePrefix + "waveformVerticalScroll"
        x: viewport.verticalRect.x
        y: viewport.verticalRect.y
        width: viewport.verticalRect.width
        height: viewport.verticalRect.height
        visible: width > 0 && height > 0
        orientation: Qt.Vertical
        property string helpText: qsTr("Drag to scroll the waveform vertically")
        policy: Basic.ScrollBar.AlwaysOn
        padding: 0
        minimumSize: height > 0 ? Math.min(1, 2 * width / height) : 1
        size: viewport.verticalSize
        position: viewport.verticalPosition
        onPositionChanged: {
            if (pressed) {
                viewport.setVerticalStart(position);
                root.reportScrollFeedback(helpText);
            }
        }
        onPressedChanged: {
            if (pressed) {
                root.reportScrollFeedback(helpText);
            }
        }
        onActiveFocusChanged: {
            if (activeFocus) {
                root.reportScrollFeedback(helpText);
            }
        }
        contentItem: Item {}
        background: ViewportScrollbarItem {
            objectName: root.namePrefix + "waveformVerticalPaint"
            anchors.fill: parent
            vertical: true
            position: vertical.visualPosition
            size: vertical.visualSize
        }
        HoverHandler {
            cursorShape: Qt.SizeVerCursor
            onHoveredChanged: {
                if (hovered) {
                    root.reportScrollFeedback(vertical.helpText);
                }
            }
        }
    }
}
