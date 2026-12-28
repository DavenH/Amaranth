import QtQuick
import Cycle.Native 1.0

TransportToolbarItem {
    id: toolbar
    objectName: "originalTransportToolbar"
    property bool playing: false
    property bool transportEnabled: true
    signal playRequested()
    signal rewindRequested()
    signal endRequested()
    signal feedback(string text, var hints)

    CalloutToolbar {
        anchors.fill: parent
        toolbar: parent
        caption: qsTr("Transport")
        namePrefix: "transport"
        accessibleName: qsTr("Transport controls")
        buttonNames: ["transportPlay", "transportRewind", "transportEnd"]
        enabledButtons: [toolbar.transportEnabled, toolbar.transportEnabled, toolbar.transportEnabled]
        checkedButtons: [toolbar.playing, false, false]
        buttonHelp: [toolbar.playing ? toolbar.pauseButton.help : toolbar.buttons[0].help]
        buttonArt: Component {
            Item {
                id: art
                readonly property var facts: parent
                TwoStateButtonItem {
                    anchors.fill: parent
                    visible: art.facts.index === 0
                    firstIconCell: art.facts.modelData.cell
                    secondIconCell: toolbar.pauseButton.cell
                    buttonState: toolbar.playing ? 1 : 0
                }
                IconButtonItem {
                    anchors.fill: parent
                    visible: art.facts.index !== 0
                    iconCell: art.facts.modelData.cell
                    highlit: art.facts.highlit
                    hovered: art.facts.hovered
                    pressed: art.facts.pressed
                }
            }
        }
        onActivated: function(index) {
            if (index === 0) {
                toolbar.playRequested();
            } else if (index === 1) {
                toolbar.rewindRequested();
            } else {
                toolbar.endRequested();
            }
        }
        onFeedback: function(text, hints) { toolbar.feedback(text, hints); }
    }
}
