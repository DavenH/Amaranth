import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

ComboBox {
    id: selector
    required property var choiceOwner
    required property var choices
    required property var selectedItem
    required property var commit
    required property real popupAvailableHeight
    property int popupBorder: 2
    property string fallbackText: ""
    property string choiceToken: ""
    model: selector.choices
    textRole: "text"
    currentIndex: selectedIndex()
    displayText: currentIndex >= 0 ? currentText : fallbackText
    padding: 4
    rightPadding: 16
    hoverEnabled: input.hoverAllowed
    wheelEnabled: false
    focusPolicy: Qt.StrongFocus
    font.pixelSize: 13
    font.hintingPreference: Font.PreferVerticalHinting
    palette.window: "#212121"
    palette.text: "#c2c2c2"
    palette.buttonText: "#c2c2c2"
    palette.highlight: "#171717"
    palette.highlightedText: "#dedbd4"

    function selectedIndex() {
        return selector.choices.findIndex(function(row) { return row.item === selector.selectedItem; });
    }
    function captureChoice() {
        const previous = choiceToken;
        choiceToken = "";
        if (previous) {
            selector.choiceOwner.retireChoice(previous);
        }
        choiceToken = selector.choiceOwner.captureChoice();
    }
    function retireChoice() {
        const token = choiceToken;
        choiceToken = "";
        popup.close();
        if (token && selector.choiceOwner) {
            selector.choiceOwner.retireChoice(token);
        }
    }
    function restoreSelection() {
        currentIndex = Qt.binding(function() { return selector.selectedIndex(); });
    }
    onActivated: function(index) {
        const token = choiceToken;
        choiceToken = "";
        if (token && index >= 0 && index < selector.choices.length) {
            selector.commit(token, selector.choices[index].item);
        }
        restoreSelection();
    }
    onVisibleChanged: { if (!visible) { retireChoice(); } }
    onActiveFocusChanged: {
        if (!activeFocus) {
            const losingToken = choiceToken;
            Qt.callLater(function() {
                if (selector && !selector.activeFocus && !selector.popup.visible
                        && selector.choiceToken === losingToken) {
                    selector.retireChoice();
                }
            });
        }
    }
    Component.onDestruction: retireChoice()
    Keys.onPressed: function(event) {
        const navigation = [Qt.Key_Up, Qt.Key_Down, Qt.Key_Home, Qt.Key_End,
                            Qt.Key_Space, Qt.Key_Return, Qt.Key_Enter].indexOf(event.key) >= 0;
        if (navigation || event.text.length > 0) {
            input.beginKeyboardNavigation();
        }
        // Qt also activates non-editable combos through text-key search.
        // Preserve an open popup's original context until it is retired.
        if (!popup.visible && (navigation || event.text.length > 0)) {
            captureChoice();
        }
        event.accepted = false;
    }
    SettingsChoiceInput {
        id: input
        objectName: "settingsChoiceInput"
        target: selector
    }
    Connections {
        target: selector.popup
        function onAboutToShow() { selector.captureChoice(); }
        function onClosed() {
            const closingToken = selector.choiceToken;
            Qt.callLater(function() {
                if (selector.choiceToken === closingToken && !selector.popup.visible) {
                    selector.retireChoice();
                }
            });
        }
    }
    Connections {
        target: selector.choiceOwner
        function onChoiceInvalidated() { selector.retireChoice(); }
        function onChanged() {
            selector.retireChoice();
            selector.restoreSelection();
        }
    }
    contentItem: Item {}
    indicator: Item {}
    background: IndexedComboItem {
        indexed: false
        text: selector.displayText
        pressed: selector.down
        enabled: selector.enabled
        backgroundColour: "#212121"
        outlineColour: selector.visualFocus ? "#c2c2c2" : "#000000"
        textColour: "#b3b3b3"
    }
    delegate: ItemDelegate {
        id: row
        required property var modelData
        required property int index
        width: selector.popup.availableWidth
        height: modelData.height
        highlighted: selector.highlightedIndex === index
        hoverEnabled: selector.hoverEnabled
        contentItem: Item {}
        background: PopupMenuRowItem {
            text: row.modelData.text
            elideLabel: true
            highlighted: row.highlighted
            ticked: selector.currentIndex === row.index
        }
    }
    popup.width: {
        const preferred = Math.max(selector.width, selector.choices.reduce(function(width, row) {
            return Math.max(width, row.width + 2 * selector.popupBorder);
        }, 0));
        const window = selector.Window.window;
        const available = window ? window.contentItem.width - popup.leftMargin - popup.rightMargin : selector.width;
        return Math.min(preferred, Math.max(0, available));
    }
    popup.leftMargin: selector.popupBorder
    popup.rightMargin: selector.popupBorder
    popup.leftPadding: 0
    popup.rightPadding: 0
    popup.topPadding: selector.popupBorder
    popup.bottomPadding: selector.popupBorder
    popup.height: Math.min(popup.contentItem.implicitHeight + popup.topPadding + popup.bottomPadding,
            selector.popupAvailableHeight - popup.topMargin - popup.bottomMargin)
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
