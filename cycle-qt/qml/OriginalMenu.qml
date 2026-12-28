import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Menu {
    id: menu
    readonly property real preferredContentWidth: {
        let maximum = 0;
        for (let index = 0; index < count; ++index) {
            const item = menu.itemAt(index);
            if (item) {
                maximum = Math.max(maximum, item.implicitWidth);
            }
        }
        return maximum;
    }
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
        preferredContentWidth + leftPadding + rightPadding)
    padding: 2
    spacing: 0
    dim: false
    delegate: OriginalMenuItem {}
    background: PopupMenuBackgroundItem {}
}
