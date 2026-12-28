import QtQuick
import Cycle.Native 1.0

Item {
    id: panel
    objectName: "originalPlaybackPanel"
    required property var model
    signal feedback(string text, var hints)

    PlaybackItem {
        id: strip
        objectName: "playbackStrip"
        anchors.fill: parent
        model: panel.model
        viewport: panel.model ? panel.model.waveformViewport : null
        onFeedback: function(text, hints) { panel.feedback(text, hints); }
    }
    CycleIconButton {
        objectName: "playbackZoomAttack"
        x: strip.attackRect.x
        y: strip.attackRect.y
        width: strip.attackRect.width
        height: strip.attackRect.height
        iconCell: Qt.point(6, 2)
        helpText: qsTr("Zoom to attack")
        enabled: panel.model !== null && panel.model.available
        onClicked: panel.model.zoomToAttack()
        onFeedback: function(text, hints) { panel.feedback(text, hints); }
    }
    CycleIconButton {
        objectName: "playbackZoomFull"
        x: strip.fullRect.x
        y: strip.fullRect.y
        width: strip.fullRect.width
        height: strip.fullRect.height
        iconCell: Qt.point(6, 3)
        helpText: qsTr("Zoom out to sustain region")
        enabled: panel.model !== null && panel.model.available
        onClicked: panel.model.zoomToFull()
        onFeedback: function(text, hints) { panel.feedback(text, hints); }
    }
}
