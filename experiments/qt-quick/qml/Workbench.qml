import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

Pane {
    id: root

    objectName: "workbench"
    width: 1200
    height: 800
    padding: 0
    font.family: "DejaVu Sans"
    font.pixelSize: 13
    font.hintingPreference: textRendering === Text.NativeRendering
                            ? Font.PreferVerticalHinting : Font.PreferNoHinting

    readonly property int textRendering: inspector.textRendering

    palette: Palette {
        window: "#14171b"
        windowText: "#e0e5ea"
        base: "#171b20"
        alternateBase: "#222830"
        text: "#e0e5ea"
        button: "#2b333d"
        buttonText: "#e0e5ea"
        highlight: "#7ac5ba"
        highlightedText: "#101b19"
        mid: "#414b57"
        dark: "#101317"
        light: "#586574"
        placeholderText: "#8995a2"
    }

    background: Rectangle {
        color: root.palette.window
    }

    Rectangle {
        id: header

        objectName: "workbenchHeader"
        anchors.top: parent.top
        width: parent.width
        height: 60
        color: "#1c2127"

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            spacing: 16

            Rectangle {
                width: 4
                height: 24
                radius: 2
                color: root.palette.highlight
            }

            DemoLabel {
                text: "Amaranth"
                font.pixelSize: 18
                font.weight: Font.DemiBold
                textRendering: root.textRendering
            }

            DemoLabel {
                text: "QT QUICK LAB"
                font.pixelSize: 12
                font.letterSpacing: 1.4
                color: "#9ba8b6"
                textRendering: root.textRendering
            }

            Item {
                Layout.fillWidth: true
            }

            DemoLabel {
                text: "OpenGL · Qt Quick overlay"
                color: "#a9b7c4"
                textRendering: root.textRendering
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: "#303842"
        }
    }

    RowLayout {
        objectName: "workbenchBody"
        anchors.top: header.bottom
        anchors.bottom: footer.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 24
        spacing: 24

        SurfacePanel {
            id: viewportPanel

            Layout.fillWidth: true
            Layout.fillHeight: true
            textRendering: root.textRendering
            annotationText: inspector.annotationText
        }

        WorkbenchInspector {
            id: inspector

            Layout.preferredWidth: 300
            Layout.fillHeight: true
            surface: viewportPanel.surface
        }
    }

    Rectangle {
        id: footer

        objectName: "workbenchFooter"
        anchors.bottom: parent.bottom
        width: parent.width
        height: 32
        color: "#1c2127"

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24

            DemoLabel {
                text: "COMPOSITION STUDY  /  01"
                font.pixelSize: 11
                font.letterSpacing: 0.8
                color: "#9ba8b6"
                textRendering: root.textRendering
            }

            Item {
                Layout.fillWidth: true
            }

            DemoLabel {
                text: "Synthetic surface · no audio engine"
                font.pixelSize: 12
                color: "#9ba8b6"
                textRendering: root.textRendering
            }
        }
    }
}
