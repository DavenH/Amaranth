import QtQuick
import Cycle.Native 1.0

EffectRowItem {
    id: root
    required property var model
    required property string controlPrefix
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
