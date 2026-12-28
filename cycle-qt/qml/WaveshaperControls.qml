import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

WaveshaperControlsItem {
    id: root
    objectName: "originalWaveshaperControls"
    required property var model
    property var meshChooserModel: null
    signal feedback(string text, var hints)

    visible: width > 0 && height > 0

    function closeTransientUi() {
        meshSelector.retireChooser();
        meshSelector.retireSave();
    }

    EffectRowControls {
        anchors.fill: parent
        paintRow: root
        model: root.model
        controlPrefix: "waveshaper"
        captionsVisible: false
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    Repeater {
        model: root.knobRects
        delegate: NativeText {
            required property int index
            required property rect modelData
            x: modelData.x
            y: Math.max(0, Math.min(modelData.y + modelData.height - 1, root.height - height))
            width: modelData.width
            height: 10
            text: root.captions[index] || ""
            font.pixelSize: 9
            font.hintingPreference: Font.PreferFullHinting
            visible: width >= 12 && root.height >= height
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
    NativeText {
        readonly property rect bounds: root.oversampleLabelRect
        x: bounds.x
        y: bounds.y - 2
        width: bounds.width
        height: bounds.height + 2
        text: root.oversampleCaption
        font.pixelSize: 9
        font.hintingPreference: Font.PreferFullHinting
        verticalAlignment: Text.AlignVCenter
    }

    MeshSelector {
        id: meshSelector
        objectName: "waveshaperMeshSelector"
        x: root.selectorRect.x
        y: root.selectorRect.y
        width: root.selectorRect.width
        height: root.selectorRect.height
        horizontal: false
        model: root.meshChooserModel
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }

    ComboBox {
        id: oversample
        objectName: "waveshaperOversample"
        x: root.oversampleRect.x
        y: root.oversampleRect.y
        width: root.oversampleRect.width
        height: root.oversampleRect.height
        model: root.oversampleChoices
        currentIndex: root.selectedIndex(root.model.oversampleFactor)
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        wheelEnabled: false
        padding: 0
        leftPadding: 4
        rightPadding: 14
        font.pixelSize: 11
        font.hintingPreference: Font.PreferVerticalHinting
        palette.window: "#212121"
        palette.text: "#b3b3b3"
        palette.buttonText: "#b3b3b3"
        palette.dark: "#000000"
        palette.highlight: "#171717"
        palette.highlightedText: "#dedbd4"

        readonly property string helpText: "Waveshaper anti-aliasing: " + root.model.oversampleFactor
                + "× oversampling. Higher factors use more CPU."
        Accessible.name: "Waveshaper anti-aliasing factor"
        Accessible.description: helpText

        function reportFeedback() {
            root.feedback(helpText, {
                keys: popup.visible ? "Up/Down, Enter, Esc" : "Up/Down, Space (open)",
                left: true, right: false, scroll: false, middle: false
            });
        }
        onActivated: function(index) {
            root.model.setOversampleFactor(root.factorAt(index));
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

        contentItem: NativeText {
            text: oversample.displayText
            font: oversample.font
            color: oversample.enabled ? "#b3b3b3" : "#858585"
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: oversample.down ? "#171717" : oversample.hovered ? "#292929" : "#212121"
            border.color: oversample.visualFocus ? "#b3b3b3" : "#000000"
        }
        indicator: NativeText {
            x: oversample.width - width - 3
            y: (oversample.height - height) / 2
            width: 10
            height: oversample.height
            text: "▾"
            font: oversample.font
            color: oversample.enabled ? "#b3b3b3" : "#858585"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        delegate: ItemDelegate {
            id: choice
            required property int index
            required property string modelData
            width: oversample.width
            height: 24
            padding: 4
            text: modelData
            font: oversample.font
            highlighted: oversample.highlightedIndex === index
            hoverEnabled: oversample.hoverEnabled

            contentItem: NativeText {
                text: choice.text
                font: choice.font
                color: choice.highlighted ? "#dedbd4" : "#b3b3b3"
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                color: choice.highlighted ? "#171717" : "#212121"
            }
        }
        ToolTip.visible: hovered && !popup.visible
        ToolTip.delay: 800
        ToolTip.text: helpText

        Connections {
            target: oversample.popup
            function onOpened() { oversample.reportFeedback(); }
            function onClosed() {
                if (oversample.activeFocus) {
                    oversample.reportFeedback();
                }
            }
        }
    }
}
