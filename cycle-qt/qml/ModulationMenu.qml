import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Menu {
    id: root

    property var entries: []
    signal chosen(int id)

    font.pixelSize: 14
    palette.window: "#1a1a1a"
    palette.text: "#b3b3b3"
    palette.windowText: "#b3b3b3"
    readonly property color rowHighlight: "#080808"
    palette.highlight: rowHighlight
    palette.highlightedText: "#cccccc"
    palette.light: rowHighlight
    palette.midlight: rowHighlight
    background: PopupMenuBackgroundItem {
        implicitWidth: 200
        implicitHeight: 40
    }
    delegate: MenuItem { implicitHeight: 24 }

    function clearEntries(menu) {
        while (menu.count > 0) {
            const submenu = menu.menuAt(0);
            if (submenu) {
                clearEntries(submenu);
                menu.takeMenu(0).destroy();
            } else {
                menu.takeItem(0).destroy();
            }
        }
    }

    function appendEntries(menu, descriptors) {
        for (const entry of descriptors) {
            // Zero is a submenu even when all of its original leaves are absent.
            if (entry.id === 0) {
                const submenu = submenuFactory.createObject(menu, { title: entry.text });
                menu.addMenu(submenu);
                appendEntries(submenu, entry.children);
            } else {
                menu.addItem(itemFactory.createObject(menu.contentItem, { text: entry.text, commandId: entry.id }));
            }
        }
    }

    onAboutToShow: {
        clearEntries(root);
        appendEntries(root, entries);
    }

    Component {
        id: submenuFactory
        Menu {
            font: root.font
            palette: root.palette
            background: PopupMenuBackgroundItem {
                implicitWidth: 200
                implicitHeight: 40
            }
            delegate: MenuItem { implicitHeight: 24 }
        }
    }
    Component {
        id: itemFactory
        MenuItem {
            palette: root.palette
            required property int commandId
            implicitHeight: 24
            onTriggered: root.chosen(commandId)
        }
    }
}
