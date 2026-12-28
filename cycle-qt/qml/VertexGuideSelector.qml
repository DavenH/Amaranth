import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

ComboBox {
    id: selector
    required property QtObject owner
    required property int dimension
    required property var spec
    property var opening: null
    property var rows: []
    property var keyboardActivation: null
    property int menuSerial: 0
    signal feedback(string text, var hints)

    model: rows
    textRole: "text"
    displayText: spec.text
    enabled: spec.applicable
    padding: 0
    hoverEnabled: true
    wheelEnabled: false
    focusPolicy: Qt.StrongFocus
    Accessible.name: spec.help

    function captureMenu() {
        const openingSerial = ++menuSerial;
        const capturedOwner = owner;
        const capturedDimension = dimension;
        const menu = capturedOwner ? capturedOwner.openMenu(dimension, Math.max(1, Math.floor(height) - 2)) : null;
        if (!selector || selector.menuSerial !== openingSerial || !menu || !menu.token
                || capturedOwner !== owner || dimension !== capturedDimension || !visible || !enabled) {
            if (capturedOwner && menu && menu.token) {
                capturedOwner.closeMenu(menu.token);
            }
            return;
        }
        opening = { owner: capturedOwner, token: menu.token, currentIndex: menu.currentIndex,
                    border: menu.border, rows: menu.rows };
        rows = menu.rows;
        currentIndex = menu.currentIndex;
    }
    function retireMenu() {
        const control = selector;
        const captured = opening;
        const retiring = ++menuSerial;
        opening = null;
        if (control && control.menuSerial === retiring) {
            control.keyboardActivation = null;
            if (control && control.menuSerial === retiring && control.popup) {
                control.popup.close();
            }
        }
        if (captured && captured.owner) {
            captured.owner.closeMenu(captured.token);
        }
    }
    function activate(captured, index) {
        if (!captured || captured !== opening || !captured.owner || captured.owner !== owner) {
            return;
        }
        const control = selector;
        const completing = ++menuSerial;
        opening = null;
        if (control && control.menuSerial === completing) {
            control.keyboardActivation = null;
            if (control && control.menuSerial === completing && control.popup) {
                control.popup.close();
            }
        }
        if (captured.owner) {
            captured.owner.choose(captured.token, index);
        }
    }
    function reportFeedback() {
        feedback(spec.help, { keys: "Up/Down, Return, Esc", left: true, right: false, scroll: false, middle: false });
    }

    onActivated: function(index) {
        const captured = keyboardActivation;
        keyboardActivation = null;
        if (captured) {
            activate(captured, index);
        }
    }
    onOwnerChanged: retireMenu()
    onDimensionChanged: retireMenu()
    onEnabledChanged: { if (!enabled) { retireMenu(); } }
    onVisibleChanged: { if (!visible) { retireMenu(); } }
    onHoveredChanged: { if (hovered) { reportFeedback(); } }
    onActiveFocusChanged: { if (activeFocus) { reportFeedback(); } }
    Component.onDestruction: retireMenu()

    Keys.onPressed: function(event) {
        const nudging = [Qt.Key_Up, Qt.Key_Down, Qt.Key_Left, Qt.Key_Right,
                         Qt.Key_Home, Qt.Key_End].indexOf(event.key) >= 0;
        const accepting = [Qt.Key_Space, Qt.Key_Return, Qt.Key_Enter].indexOf(event.key) >= 0;
        if (!popup.visible && (nudging || accepting)) {
            captureMenu();
        }
        keyboardActivation = nudging || (popup.visible && accepting) ? opening : null;
        event.accepted = false;
    }

    Connections {
        target: selector.owner
        function onMenuInvalidated(token) {
            if (selector.opening && selector.opening.token === token) {
                selector.retireMenu();
            }
        }
    }
    Connections {
        target: selector.popup
        function onAboutToShow() {
            if (!selector.opening) {
                selector.captureMenu();
            }
        }
        function onClosed() {
            const closed = selector.opening;
            Qt.callLater(function() {
                if (selector && selector.opening === closed) {
                    selector.retireMenu();
                }
            });
        }
    }

    contentItem: Item {
        NativeText {
            readonly property rect bounds: guideFrame.textRect
            x: bounds.x
            y: bounds.y
            width: bounds.width
            height: bounds.height
            text: selector.displayText
            font.pixelSize: 12
            font.hintingPreference: Font.PreferFullHinting
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: selector.enabled ? "#c4c4c4" : "#848484"
        }
    }
    indicator: Item {}
    background: IndexedComboItem {
        id: guideFrame
        indexed: selector.spec.indexed
        compactIndexed: selector.spec.compact
        pressed: selector.down
        enabled: selector.enabled
    }
    delegate: ItemDelegate {
        id: row
        required property var modelData
        required property int index
        property var pressedMenu: null
        objectName: "vertexGuideChoice" + index
        width: selector.popup.availableWidth
        height: modelData.height
        padding: 0
        highlighted: selector.highlightedIndex === index
        contentItem: Item {}
        background: PopupMenuRowItem {
            text: row.modelData.text
            highlighted: row.highlighted
            ticked: selector.opening !== null && selector.opening.currentIndex === row.index
        }
        onPressedChanged: {
            if (pressed) {
                pressedMenu = selector.opening;
            }
        }
        onClicked: {
            const captured = pressedMenu;
            pressedMenu = null;
            selector.activate(captured, index);
        }
    }
    popup.width: Math.max(selector.width, rows.reduce(function(width, row) { return Math.max(width, row.width); }, 0)
            + 2 * popup.padding)
    popup.padding: opening ? opening.border : 0
    popup.height: Math.min(popup.contentItem.implicitHeight + popup.topPadding + popup.bottomPadding,
            selector.Window.window ? selector.Window.window.height - popup.topMargin - popup.bottomMargin : 0)
    popup.contentItem: ListView {
        clip: true
        implicitHeight: contentHeight
        model: selector.delegateModel
        currentIndex: selector.highlightedIndex
        highlightMoveDuration: 0
        ScrollIndicator.vertical: ScrollIndicator {}
    }
    popup.background: PopupMenuBackgroundItem {}
}
