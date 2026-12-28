import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: inspector

    objectName: "inspector"
    required property var surface
    readonly property int textRendering: textMode.currentIndex === 0
                                        ? Text.NativeRendering : Text.QtRendering
    readonly property string annotationText: nameField.text

    color: "#1c2127"
    border.color: "#323c47"
    radius: 8

    ScrollView {
        id: inspectorScroll

        anchors.fill: parent
        anchors.margins: 16
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: inspectorScroll.availableWidth
            spacing: 8

            DemoLabel {
                text: "Inspector"
                font.pixelSize: 18
                textRendering: inspector.textRendering
            }

            DemoLabel {
                text: "ANNOTATION"
                font.pixelSize: 11
                font.letterSpacing: 1
                color: "#9ba8b6"
                Layout.topMargin: 4
                textRendering: inspector.textRendering
            }

            TextField {
                id: nameField

                objectName: "nameField"
                Layout.fillWidth: true
                text: "Surface study"
                selectByMouse: true
                Accessible.name: "Annotation name"
                renderType: inspector.textRendering
                font.pixelSize: 13
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                height: 1
                color: "#343d48"
            }

            RowLayout {
                Layout.fillWidth: true

                DemoLabel {
                    text: "Height"
                    textRendering: inspector.textRendering
                }

                Item {
                    Layout.fillWidth: true
                }

                DemoLabel {
                    text: inspector.surface.heightScale.toFixed(2)
                    color: "#9fd5cc"
                    textRendering: inspector.textRendering
                }
            }

            Slider {
                objectName: "heightSlider"
                Layout.fillWidth: true
                from: 0
                to: 1.5
                stepSize: 0.01
                value: inspector.surface.heightScale
                Accessible.name: "Surface height"
                onMoved: inspector.surface.heightScale = value
            }

            CheckBox {
                objectName: "wireframeToggle"
                text: "Wireframe"
                checked: inspector.surface.wireframe
                Accessible.name: text
                onToggled: inspector.surface.wireframe = checked
                contentItem: DemoLabel {
                    text: parent.text
                    leftPadding: parent.indicator.width + parent.spacing
                    verticalAlignment: Text.AlignVCenter
                    textRendering: inspector.textRendering
                }
            }

            RowLayout {
                Layout.fillWidth: true

                DemoLabel {
                    text: "Phase"
                    textRendering: inspector.textRendering
                }

                Item {
                    Layout.fillWidth: true
                }

                DemoLabel {
                    text: inspector.surface.phase.toFixed(2)
                    color: "#9fd5cc"
                    textRendering: inspector.textRendering
                }
            }

            Slider {
                objectName: "phaseSlider"
                Layout.fillWidth: true
                from: 0
                to: Math.PI * 2
                stepSize: 0.01
                value: inspector.surface.phase
                enabled: !animationToggle.checked
                Accessible.name: "Surface phase"
                onMoved: inspector.surface.phase = value
            }

            Switch {
                id: animationToggle

                objectName: "animationToggle"
                text: "Run animation"
                checked: false
                Accessible.name: text
                contentItem: DemoLabel {
                    text: parent.text
                    leftPadding: parent.indicator.width + parent.spacing
                    verticalAlignment: Text.AlignVCenter
                    textRendering: inspector.textRendering
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                height: 1
                color: "#343d48"
            }

            DemoLabel {
                text: "Text rendering"
                textRendering: inspector.textRendering
            }

            ComboBox {
                id: textMode

                objectName: "textMode"
                Layout.fillWidth: true
                model: ["Native Rendering", "Distance Field"]
                Accessible.name: "Text rendering mode"
                contentItem: DemoLabel {
                    text: textMode.displayText
                    verticalAlignment: Text.AlignVCenter
                    rightPadding: textMode.indicator.width + textMode.spacing
                    textRendering: inspector.textRendering
                }
                delegate: ItemDelegate {
                    required property string modelData
                    required property int index

                    width: textMode.width
                    text: modelData
                    highlighted: textMode.highlightedIndex === index
                    contentItem: DemoLabel {
                        text: parent.text
                        textRendering: inspector.textRendering
                    }
                }
            }

            Repeater {
                model: [
                    { title: "NATIVE / 12 PX", mode: Text.NativeRendering },
                    { title: "DISTANCE FIELD / 12 PX", mode: Text.QtRendering }
                ]

                delegate: Rectangle {
                    required property var modelData

                    Layout.fillWidth: true
                    implicitHeight: 72
                    color: "#171b20"
                    border.color: "#343d48"
                    radius: 4

                    Column {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        DemoLabel {
                            width: parent.width
                            text: modelData.title
                            font.pixelSize: 10
                            font.letterSpacing: 0.8
                            color: "#9ba8b6"
                            textRendering: modelData.mode
                        }

                        DemoLabel {
                            width: parent.width
                            text: "Surface study · Hg 012345\nMinimum / maximum / 0.65"
                            font.family: nameField.font.family
                            font.pixelSize: 12
                            font.weight: Font.Normal
                            font.hintingPreference: Font.PreferVerticalHinting
                            textRendering: modelData.mode
                        }
                    }
                }
            }
        }
    }

    NumberAnimation {
        target: inspector.surface
        property: "phase"
        from: 0
        to: Math.PI * 2
        duration: 8000
        loops: Animation.Infinite
        running: animationToggle.checked
    }
}
