import QtQuick
import Cycle.Native 1.0

EqualizerRowItem {
    id: root
    objectName: "originalEqualizerPanel"
    title: "EQ"
    required property var model
    property string controlPrefix: "equalizer"
    signal feedback(string text, var hints)

    captions: root.model.values.length ? root.model.captions(width) : []
    visible: width > 0 && height > 0

    EffectRowControls {
        anchors.fill: parent
        paintRow: root
        model: root.model
        controlPrefix: root.controlPrefix
        onFeedback: function(text, hints) { root.feedback(text, hints); }
    }
}
