import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window
import Cycle.Native 1.0

SelectorItem {
    id: selector
    required property QtObject model
    property string itemName: qsTr("Layer")
    property var capturedContext: null
    property var capturedMenu: null
    property var menuChoices: []
    readonly property alias popup: menu
    signal feedback(string text, var hints)

    currentIndex: model ? model.current : 0
    count: model ? model.count : 0
    enabled: model !== null && model.valid
    Accessible.role: Accessible.SpinBox
    Accessible.name: itemName
    Accessible.description: qsTr("%1 %2 of %3").arg(itemName).arg(previewIndex + 1).arg(count)

    function hasTarget(target) {
        return target && target.generation !== undefined && target.slot !== undefined
            && target.group !== undefined && target.layer !== undefined;
    }
    function retireContext() {
        capturedContext = null;
        capturedMenu = null;
        cancelInput();
        if (menu) {
            menu.close();
        }
    }
    function selectCaptured(context, destination) {
        const owner = selector.model;
        if (owner && hasTarget(context) && hasTarget(destination)) {
            owner.select(context, destination);
        }
    }
    function reportFeedback(preview) {
        const text = preview
            ? qsTr("Current %1 %2").arg(itemName).arg(previewIndex + 1)
            : Accessible.description;
        feedback(text, {
            keys: dragging ? "Esc (cancel)" : "Up/Down, Home/End",
            left: true, right: true, scroll: true, middle: false
        });
    }

    onInputStarted: {
        const context = model ? model.captureContext() : null;
        capturedContext = hasTarget(context) ? context : null;
        if (capturedContext === null) {
            cancelInput();
        }
    }
    onInputFinished: capturedContext = null
    onSelectionRequested: function(index) {
        const owner = model;
        const context = capturedContext;
        capturedContext = null;
        if (owner && hasTarget(context)) {
            const destination = owner.destinationTarget(context, index);
            selectCaptured(context, destination);
        }
    }
    onMenuRequested: function(position) {
        const captured = model ? model.captureMenu() : null;
        capturedMenu = captured && hasTarget(captured.source) ? captured : null;
        menuChoices = capturedMenu ? capturedMenu.choices : [];
        if (capturedMenu && menuChoices.length > 0) {
            menu.popup(position.x, position.y);
        }
    }
    onFeedbackRequested: function(preview) { reportFeedback(preview); }
    onModelChanged: retireContext()
    onVisibleChanged: {
        if (!visible) {
            retireContext();
        }
    }
    onEnabledChanged: {
        if (!enabled) {
            retireContext();
        }
    }

    Connections {
        target: selector.model
        function onContextInvalidated() { selector.retireContext(); }
    }
    Connections {
        target: selector.Window.window
        function onActiveChanged() {
            if (!selector.Window.window.active && !menu.visible) {
                selector.retireContext();
            }
        }
    }

    Menu {
        id: menu
        objectName: selector.objectName + "Menu"
        width: Math.max(54, selector.width)
        modal: true
        dim: false
        palette.window: "#212121"
        palette.text: "#b3b3b3"
        palette.windowText: "#b3b3b3"
        readonly property color rowHighlight: "#171717"
        palette.highlight: rowHighlight
        palette.highlightedText: "#dedbd4"
        palette.light: rowHighlight
        palette.midlight: rowHighlight
        background: PopupMenuBackgroundItem {}
        onClosed: {
            const closingMenu = selector.capturedMenu;
            Qt.callLater(function() {
                if (selector.capturedMenu === closingMenu) {
                    selector.capturedMenu = null;
                }
            });
        }
        Instantiator {
            model: selector.menuChoices
            delegate: MenuItem {
                required property var modelData
                palette: menu.palette
                objectName: selector.objectName + "Choice" + modelData.index
                text: modelData.text
                height: 24
                font.pixelSize: 13
                onTriggered: {
                    const captured = selector.capturedMenu;
                    selector.capturedMenu = null;
                    if (captured) {
                        selector.selectCaptured(captured.source, modelData.target);
                    }
                }
            }
            onObjectAdded: function(index, object) { menu.insertItem(index, object); }
            onObjectRemoved: function(index, object) { menu.removeItem(object); }
        }
    }
}
