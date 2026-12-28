import QtQuick
import Cycle.Native 1.0

SpectrumDomainItem {
    id: root
    objectName: "originalSpectrumDomainControls"
    legibleText: true
    required property var model
    signal feedback(string text, var hints)

    visible: width > 0 && height > 0

    // Original expanded pair at the production strip width. Compact selector
    // retraction belongs to the shared callout extraction, not a second state machine.
    component DomainButton: CycleIconButton {
        id: button
        required property bool magnitudeDomain
        readonly property bool powered: root.model
            ? (magnitudeDomain ? root.model.magnitudePowered : root.model.phasePowered) : false
        x: root.domainCalloutRect.x + (magnitudeDomain ? 0 : 24)
        y: root.domainCalloutRect.y
        width: 24
        height: 24
        enabled: root.model !== null
        checked: root.model ? root.model.magnitude === magnitudeDomain : false
        iconCell: magnitudeDomain ? Qt.point(1, 4) : Qt.point(3, 6)
        helpText: magnitudeDomain ? qsTr("Magnitude spectrum") : qsTr("Phase spectrum")

        function selectDomain() {
            if (root.model) {
                root.model.selectMagnitude(magnitudeDomain);
            }
        }
        onClicked: selectDomain()
        Keys.onReturnPressed: selectDomain()
        Keys.onEnterPressed: selectDomain()
        contentItem: IconButtonItem {
            iconCell: button.iconCell
            highlit: button.checked
            powered: button.powered
            hovered: button.hovered
            pressed: button.down
        }
        background: Rectangle {
            color: "transparent"
            radius: 2
            border.color: "#b3b3b3"
            visible: button.visualFocus
        }
        onFeedback: function(text, hints) {
            root.feedback(text, {
                keys: "Space, Enter", left: true, right: false, scroll: false, middle: false
            });
        }
    }

    DomainButton {
        objectName: "spectrumMagnitudeDomain"
        magnitudeDomain: true
    }
    DomainButton {
        objectName: "spectrumPhaseDomain"
        magnitudeDomain: false
    }
}
