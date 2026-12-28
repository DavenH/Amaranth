import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

MenuSeparator {
    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight
    padding: 0
    background: null
    contentItem: PopupMenuRowItem {
        id: row
        separator: true
    }
}
