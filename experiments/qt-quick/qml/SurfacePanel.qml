import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Amaranth.Experiments 1.0

Rectangle {
    id: panel

    required property int textRendering
    property string annotationText: "Surface study"
    property alias surface: surfaceViewport

    color: "#191e24"
    border.color: "#323c47"
    radius: 8

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true

            DemoLabel {
                text: "Surface viewport"
                font.pixelSize: 18
                textRendering: panel.textRendering
            }

            Item {
                Layout.fillWidth: true
            }

            Button {
                objectName: "resetView"
                text: "Reset view"
                Accessible.name: text
                onClicked: {
                    surfaceViewport.yaw = -25;
                    surfaceViewport.pitch = 35;
                    surfaceViewport.distance = 5.2;
                }
                contentItem: DemoLabel {
                    text: parent.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    textRendering: panel.textRendering
                }
            }
        }

        Rectangle {
            id: canvas

            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#10151b"
            border.color: "#2a343f"
            clip: true

            SurfaceViewport {
                id: surfaceViewport

                objectName: "surfaceViewport"
                anchors.fill: parent
                anchors.margins: 1
                Accessible.name: "Procedural GPU surface"
            }

            MouseArea {
                id: orbitArea

                objectName: "orbitArea"
                anchors.fill: surfaceViewport
                acceptedButtons: Qt.LeftButton
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property real previousX: 0
                property real previousY: 0

                onPressed: function(mouse) {
                    previousX = mouse.x;
                    previousY = mouse.y;
                }
                onPositionChanged: function(mouse) {
                    if (pressed) {
                        surfaceViewport.yaw += (mouse.x - previousX) * 0.45;
                        surfaceViewport.pitch = Math.max(-80, Math.min(80,
                            surfaceViewport.pitch + (mouse.y - previousY) * 0.45));
                        previousX = mouse.x;
                        previousY = mouse.y;
                    }
                }
                onWheel: function(wheel) {
                    const delta = wheel.angleDelta.y !== 0
                                ? wheel.angleDelta.y : wheel.pixelDelta.y;
                    surfaceViewport.distance = Math.max(2, Math.min(8,
                        surfaceViewport.distance - delta * 0.005));
                    wheel.accepted = true;
                }
            }

            Row {
                x: 16
                y: 16
                spacing: 8

                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    anchors.verticalCenter: parent.verticalCenter
                    color: "#7ac5ba"
                }

                DemoLabel {
                    text: "GPU SURFACE / 2D OVERLAY"
                    font.pixelSize: 11
                    font.letterSpacing: 0.8
                    color: "#b5c3cf"
                    textRendering: panel.textRendering
                }
            }

            Rectangle {
                id: annotation

                objectName: "annotation"
                x: 36
                y: 72
                width: Math.min(216, canvas.width - 32)
                height: 60
                radius: 5
                color: "#25343b"
                border.color: "#7ac5ba"
                Accessible.name: "Draggable surface annotation"
                Accessible.description: "Drag to move this overlay without orbiting the surface"

                Column {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 4

                    DemoLabel {
                        width: parent.width
                        text: panel.annotationText
                        font.weight: Font.DemiBold
                        textRendering: panel.textRendering
                    }

                    DemoLabel {
                        width: parent.width
                        text: "2D annotation · drag to move"
                        font.pixelSize: 11
                        color: "#b2c9cd"
                        textRendering: panel.textRendering
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    preventStealing: true
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.SizeAllCursor
                    drag.target: annotation
                    drag.minimumX: 16
                    drag.minimumY: 16
                    drag.maximumX: Math.max(16, canvas.width - annotation.width - 16)
                    drag.maximumY: Math.max(16, canvas.height - annotation.height - 16)
                }
            }

            onWidthChanged: {
                annotation.x = Math.max(16, Math.min(annotation.x, width - annotation.width - 16));
            }
            onHeightChanged: {
                annotation.y = Math.max(16, Math.min(annotation.y, height - annotation.height - 16));
            }
        }

        RowLayout {
            Layout.fillWidth: true

            DemoLabel {
                text: "Drag to orbit · scroll to zoom"
                color: "#9ba8b6"
                font.pixelSize: 12
                textRendering: panel.textRendering
            }

            Item {
                Layout.fillWidth: true
            }

            DemoLabel {
                text: surfaceViewport.distance.toFixed(1) + "× distance"
                color: "#9ba8b6"
                font.pixelSize: 12
                textRendering: panel.textRendering
            }
        }
    }
}
