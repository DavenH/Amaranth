import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Menu {
    id: rootMenu
    required property var owner
    required property string token
    required property var rows
    property var contextMenu: rootMenu
    property int border: 2
    readonly property bool contextCurrent: !!contextMenu && !!owner
        && contextMenu.owner === owner && contextMenu.token === token
    signal selectionRequested(var owner, string token, int entry)
    signal actionRequested(var owner, string token, string command)

    width: rows.reduce(function(width, row) { return Math.max(width, row.width); }, 24) + 2 * border
    topPadding: border
    bottomPadding: border
    leftPadding: 0
    rightPadding: 0
    spacing: 0
    modal: contextMenu === rootMenu
    dim: false
    background: PopupMenuBackgroundItem {}
    delegate: MenuItem {
        id: category
        width: rootMenu.availableWidth
        height: 24
        padding: 0
        contentItem: Item {}
        indicator: Item {}
        arrow: Item {}
        background: PopupMenuRowItem {
            text: category.text
            highlighted: category.highlighted
            hasSubMenu: category.subMenu !== null
        }
    }

    function popupAtTarget(target) {
        popup(target, 0, target.height);
        // Menu owns row layout and edge containment. Translate the original
        // full-button anchor into an origin after its public ListView layout.
        contentItem.forceLayout();
        const window = target.Window.window;
        if (!window || !parent) {
            return;
        }
        const bounds = target.mapToItem(window.contentItem, Qt.rect(0, 0, target.width, target.height));
        const bottom = bounds.y + bounds.height;
        const top = bottom + height <= window.contentItem.height ? bottom : bounds.y - height;
        const origin = window.contentItem.mapToItem(parent, bounds.x, top);
        x = origin.x;
        y = origin.y;
    }

    function clearEntries() {
        while (count > 0) {
            const submenu = menuAt(0);
            if (submenu) {
                submenu.clearEntries();
                takeMenu(0).destroy();
            } else {
                takeItem(0).destroy();
            }
        }
    }
    function appendEntries() {
        const openingOwner = owner;
        const openingToken = token;
        for (const row of rows) {
            if (row.kind === 2) {
                const type = Qt.createComponent(Qt.resolvedUrl("MeshPresetMenu.qml"));
                const submenu = type.createObject(rootMenu, {
                    owner: openingOwner, token: openingToken, rows: row.children,
                    contextMenu: contextMenu, border: border, title: row.text
                });
                submenu.selectionRequested.connect(function(owner, token, id) {
                    rootMenu.selectionRequested(owner, token, id);
                });
                submenu.actionRequested.connect(function(owner, token, command) {
                    rootMenu.actionRequested(owner, token, command);
                });
                addMenu(submenu);
            } else if (row.kind === 1) {
                addItem(separatorFactory.createObject(contentItem, {
                    openingMenu: rootMenu, rowHeight: row.height
                }));
            } else {
                const factory = row.kind === 3 ? actionFactory : fileFactory;
                addItem(factory.createObject(contentItem, {
                    openingMenu: rootMenu, openingOwner: openingOwner, openingToken: openingToken,
                    descriptor: row, text: row.text
                }));
            }
        }
    }
    onAboutToShow: {
        clearEntries();
        appendEntries();
    }

    Component {
        id: fileFactory
        MenuItem {
            id: fileRow
            required property var openingMenu
            required property var openingOwner
            required property string openingToken
            required property var descriptor
            readonly property bool contextCurrent: !!openingMenu && openingMenu.contextCurrent && !!openingOwner
                && openingMenu.owner === openingOwner && openingMenu.token === openingToken
            objectName: "meshPresetEntry" + descriptor.id
            width: openingMenu ? openingMenu.availableWidth : 0
            height: descriptor.height
            padding: 0
            hoverEnabled: true
            contentItem: Item {}
            background: PopupMenuRowItem {
                x: fileRow.openingMenu ? fileRow.openingMenu.border : 0
                width: fileRow.width - 2 * x
                height: fileRow.height
                text: fileRow.text
                fileEntry: true
                highlighted: fileRow.hovered
            }
            onHoveredChanged: {
                if (contextCurrent) {
                    if (hovered) {
                        openingOwner.preview(openingToken, descriptor.id);
                    } else {
                        openingOwner.leave(openingToken);
                    }
                }
            }
            onTriggered: {
                if (contextCurrent) {
                    openingMenu.selectionRequested(openingOwner, openingToken, descriptor.id);
                }
            }
        }
    }
    Component {
        id: actionFactory
        MenuItem {
            id: commandRow
            required property var openingMenu
            required property var openingOwner
            required property string openingToken
            required property var descriptor
            objectName: "meshCommand" + descriptor.command
            width: openingMenu ? openingMenu.availableWidth : 0
            height: descriptor.height
            enabled: descriptor.enabled
            padding: 0
            contentItem: Item {}
            background: PopupMenuRowItem {
                text: commandRow.text
                enabled: commandRow.enabled
                highlighted: commandRow.highlighted
            }
            onTriggered: {
                if (openingMenu && openingMenu.contextCurrent && openingOwner
                        && openingMenu.owner === openingOwner && openingMenu.token === openingToken) {
                    openingMenu.actionRequested(openingOwner, openingToken, descriptor.command);
                }
            }
        }
    }
    Component {
        id: separatorFactory
        MenuSeparator {
            required property var openingMenu
            required property int rowHeight
            width: openingMenu ? openingMenu.availableWidth : 0
            height: rowHeight
            padding: 0
            contentItem: PopupMenuRowItem { separator: true }
            background: null
        }
    }
}
