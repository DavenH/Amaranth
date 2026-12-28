import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

UnisonRowItem {
    id: root
    objectName: "originalUnisonPanel"
    title: "UNISON"
    required property var model
    property string controlPrefix: "unison"
    signal feedback(string text, var hints)

    groupMode: root.model.groupMode
    captions: {
        root.groupMode;
        return root.model.captions(width);
    }
    visible: width > 0 && height > 0

    EffectRowControls {
        anchors.fill: parent
        paintRow: root
        model: root.model
        controlPrefix: root.controlPrefix
        parameterIds: root.model.visibleParameters
        knobColors: root.model.knobColors
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    Item {
        x: root.modeRect.x
        y: root.modeRect.y
        width: root.modeRect.width
        height: root.modeRect.height
        enabled: !root.model.editing

        component ModeButton: Button {
            id: modeButton
            property string helpText

            function reportFeedback() {
                root.feedback(helpText, {
                    keys: "", left: true, right: false, scroll: false, middle: false
                });
            }
            onHoveredChanged: {
                if (hovered) {
                    reportFeedback();
                }
            }
            onActiveFocusChanged: {
                if (activeFocus) {
                    reportFeedback();
                }
            }

            width: parent.width / 2
            height: parent.height
            padding: 0
            hoverEnabled: true
            checkable: true
            autoExclusive: true
            font.pixelSize: 9
            font.bold: checked
            font.hintingPreference: Font.PreferVerticalHinting

            contentItem: NativeText {
                text: modeButton.text
                font: modeButton.font
                color: !modeButton.enabled ? "#858585" : modeButton.checked ? "#dedbd4" : "#b3b3b3"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                color: !modeButton.enabled ? "#212121" : modeButton.down ? "#171717"
                       : modeButton.checked ? "#303030" : modeButton.hovered ? "#292929" : "#212121"
                border.color: modeButton.visualFocus ? "#b3b3b3" : "#0d0d0d"

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 5
                    anchors.rightMargin: 5
                    anchors.bottomMargin: 3
                    height: 1
                    visible: modeButton.checked
                    color: modeButton.enabled ? "#b3b3b3" : "#858585"
                }
            }
        }

        ModeButton {
            objectName: "unisonModeGroup"
            text: "Group"
            checked: root.groupMode
            Accessible.name: "Unison Group mode"
            helpText: "Edit the Unison voice group"
            onClicked: root.model.setMode(true)
        }
        ModeButton {
            objectName: "unisonModeSingle"
            x: parent.width / 2
            text: "Single"
            checked: !root.groupMode
            Accessible.name: "Unison Single voice mode"
            helpText: "Edit an individual Unison voice"
            onClicked: root.model.setMode(false)
        }
    }

    SpinBox {
        id: voiceSelector
        objectName: "unisonVoiceSelector"
        x: root.selectorRect.x
        y: root.selectorRect.y
        width: root.selectorRect.width
        height: root.selectorRect.height
        visible: !root.groupMode
        enabled: !root.model.editing
        from: 1
        to: root.model.voiceCount
        value: root.model.selectedVoice + 1
        font.pixelSize: 9
        font.bold: true
        font.hintingPreference: Font.PreferVerticalHinting
        padding: 0
        leftPadding: 0
        rightPadding: 0
        bottomPadding: 24
        Accessible.name: "Unison voice"
        Accessible.description: "Voice " + value + " of " + to

        function reportFeedback() {
            root.feedback(Accessible.description, {
                keys: "Up, Down", left: true, right: false, scroll: wheelEnabled, middle: false
            });
        }
        onValueModified: {
            root.model.selectVoice(value - 1);
            reportFeedback();
        }
        onHoveredChanged: {
            if (hovered) {
                reportFeedback();
            }
        }
        onActiveFocusChanged: {
            if (activeFocus) {
                reportFeedback();
            }
        }

        contentItem: TextInput {
            z: 2
            text: voiceSelector.displayText
            font: voiceSelector.font
            color: voiceSelector.enabled ? "#dedbd4" : "#858585"
            selectionColor: "#575757"
            selectedTextColor: "#f0f0f0"
            horizontalAlignment: TextInput.AlignHCenter
            verticalAlignment: TextInput.AlignVCenter
            readOnly: !voiceSelector.editable
            selectByMouse: voiceSelector.editable
            validator: voiceSelector.validator
            inputMethodHints: voiceSelector.inputMethodHints
            renderType: TextInput.NativeRendering
            clip: width < implicitWidth
        }
        background: Rectangle {
            color: "#212121"
            border.color: "#0d0d0d"
            radius: 2
        }

        component VoiceStep: Rectangle {
            required property string label
            required property bool pressed
            required property bool hovered
            width: voiceSelector.width / 2
            height: 12
            y: voiceSelector.height - height
            color: !enabled ? "#212121" : pressed ? "#171717" : hovered ? "#303030" : "#292929"
            border.color: "#0d0d0d"

            NativeText {
                anchors.fill: parent
                text: parent.label
                font.pixelSize: 9
                color: parent.enabled ? "#b3b3b3" : "#858585"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
        up.indicator: VoiceStep {
            x: voiceSelector.width / 2
            label: "+"
            pressed: voiceSelector.up.pressed
            hovered: voiceSelector.up.hovered
            enabled: voiceSelector.wrap || voiceSelector.value < voiceSelector.to
        }
        down.indicator: VoiceStep {
            label: "−"
            pressed: voiceSelector.down.pressed
            hovered: voiceSelector.down.hovered
            enabled: voiceSelector.wrap || voiceSelector.value > voiceSelector.from
        }

        NativeText {
            x: 0
            y: voiceSelector.height - 24
            width: parent.width
            height: 12
            text: "/" + root.model.voiceCount
            font.pixelSize: 8
            color: voiceSelector.enabled ? "#b3b3b3" : "#858585"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            z: 3
            color: "transparent"
            border.color: "#b3b3b3"
            visible: voiceSelector.visualFocus
        }
    }

    Item {
        x: root.addRemoveRect.x
        y: root.addRemoveRect.y
        width: root.addRemoveRect.width
        height: root.addRemoveRect.height
        visible: !root.groupMode
        enabled: !root.model.editing

        CycleIconButton {
            objectName: "unisonAddVoice"
            width: parent.width
            height: parent.height / 2
            iconCell: Qt.point(4, 7)
            helpText: "Add Unison voice"
            onClicked: root.model.addVoice()
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
        CycleIconButton {
            objectName: "unisonRemoveVoice"
            y: parent.height / 2
            width: parent.width
            height: parent.height / 2
            enabled: root.model.voiceCount > 1
            iconCell: Qt.point(5, 7)
            helpText: "Remove selected Unison voice"
            onClicked: root.model.removeVoice()
            onFeedback: function(text, hints) { root.feedback(text, hints); }
        }
    }
}
