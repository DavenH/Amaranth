import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import Cycle.Native 1.0

Item {
    id: transport
    required property var toolbar
    required property string caption
    required property string namePrefix
    required property string accessibleName
    required property var buttonNames
    property var enabledButtons: []
    property var checkedButtons: []
    property var buttonHelp: []
    property Component buttonArt: null
    signal activated(int index)
    signal feedback(string text, var hints)

    NativeText {
        readonly property rect bounds: transport.toolbar.captionRect
        x: bounds.x
        y: bounds.y
        width: bounds.width
        height: bounds.height
        text: transport.caption
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: width < 36 ? 9 : 11
        font.hintingPreference: Font.PreferFullHinting
        color: "#b3b3b3"
    }

    T.Button {
        id: trigger
        objectName: transport.namePrefix + "ToolbarTrigger"
        x: transport.toolbar.calloutRect.x
        y: transport.toolbar.calloutRect.y
        width: 24
        height: 24
        visible: transport.toolbar.collapsed
        padding: 0
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: transport.accessibleName
        background: Rectangle {
            color: "transparent"
            border.color: "#b3b3b3"
            visible: trigger.visualFocus
        }
        contentItem: Item {}
        function openFromButton() {
            transport.toolbar.triggerEntered();
            if (buttons.count > 0) {
                buttons.itemAt(0).forceActiveFocus(Qt.PopupFocusReason);
            }
        }
        onHoveredChanged: {
            if (hovered) {
                transport.toolbar.triggerEntered();
            } else {
                transport.toolbar.triggerExited();
            }
        }
        onClicked: openFromButton()
        Keys.onReturnPressed: openFromButton()
        Keys.onEnterPressed: openFromButton()
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    Popup {
        id: callout
        objectName: transport.namePrefix + "ToolbarPopup"
        x: transport.toolbar.calloutRect.x + transport.toolbar.popupOffset.x
        y: transport.toolbar.calloutRect.y + transport.toolbar.popupOffset.y
        width: transport.toolbar.popupSize.width
        height: transport.toolbar.popupSize.height
        padding: 0
        modal: false
        dim: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: PulloutBoxItem {}
        contentItem: Item {
            HoverHandler {
                onHoveredChanged: {
                    if (hovered) {
                        transport.toolbar.popupEntered();
                    } else {
                        transport.toolbar.popupExited();
                    }
                }
            }
        }
        onClosed: transport.toolbar.closePopup()
    }

    Connections {
        target: transport.toolbar
        function onPopupVisibleChanged() {
            if (transport.toolbar.popupVisible) {
                callout.open();
            } else {
                callout.close();
            }
        }
    }

    Repeater {
        id: buttons
        parent: transport.toolbar
        model: transport.toolbar.buttons
        delegate: CycleIconButton {
            id: button
            required property int index
            required property var modelData
            readonly property rect bounds: {
                const changed = transport.toolbar.calloutRect;
                return transport.toolbar.collapsed ? transport.toolbar.popupButtonRect(index)
                                                   : transport.toolbar.inlineButtonRect(index);
            }
            parent: transport.toolbar.collapsed ? callout.contentItem : transport.toolbar
            objectName: transport.buttonNames[index]
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            visible: transport.toolbar.collapsed ? callout.visible : true
            enabled: transport.enabledButtons.length > index ? transport.enabledButtons[index] : true
            checked: transport.checkedButtons.length > index ? transport.checkedButtons[index] : false
            iconCell: modelData.cell
            helpText: transport.buttonHelp.length > index ? transport.buttonHelp[index] : modelData.help
            contentItem: transport.buttonArt ? customArt : originalArt
            IconButtonItem {
                id: originalArt
                visible: transport.buttonArt === null
                iconCell: button.iconCell
                highlit: button.checked
                hovered: button.hovered
                pressed: button.down
            }
            Loader {
                id: customArt
                active: transport.buttonArt !== null
                visible: active
                sourceComponent: transport.buttonArt
                readonly property int index: button.index
                readonly property var modelData: button.modelData
                readonly property bool hovered: button.hovered
                readonly property bool pressed: button.down
                readonly property bool highlit: button.checked
            }
            onClicked: transport.activated(index)
            Keys.onReturnPressed: transport.activated(index)
            Keys.onEnterPressed: transport.activated(index)
            onFeedback: function(text, hints) {
                transport.feedback(text, {
                    keys: modelData.keys, left: true, right: false, scroll: false, middle: false
                });
            }
        }
    }
    onVisibleChanged: {
        if (!visible && toolbar) {
            toolbar.closePopup();
        }
    }
    Component.onDestruction: {
        if (toolbar) {
            toolbar.closePopup();
        }
    }
}
