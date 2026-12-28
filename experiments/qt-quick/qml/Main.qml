import QtQuick
import QtQuick.Controls

ApplicationWindow {
    visible: true
    width: 1200
    height: 800
    minimumWidth: 960
    minimumHeight: 680
    title: "Amaranth · Qt Quick Lab"

    readonly property int textRendering: workbench.textRendering

    Workbench {
        id: workbench

        anchors.fill: parent
    }
}
