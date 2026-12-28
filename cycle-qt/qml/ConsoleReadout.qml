import QtQuick
import Cycle.Native 1.0

ConsoleItem {
    id: consoleReadout
    readonly property string text: model ? model.text : ""

    NativeText {
        readonly property rect bounds: consoleReadout.messageRect
        x: bounds.x
        y: bounds.y
        width: Math.max(0, Math.min(bounds.width, keyHints.x - x - 8))
        height: bounds.height
        text: consoleReadout.text
        opacity: consoleReadout.model ? consoleReadout.model.textOpacity : 0
        font.pixelSize: 14
        font.hintingPreference: Font.PreferFullHinting
        verticalAlignment: Text.AlignVCenter
    }
    NativeText {
        id: keyHints
        readonly property rect bounds: consoleReadout.keysRect
        x: bounds.x + Math.max(0, bounds.width - width)
        y: bounds.y
        width: Math.max(0, Math.min(Math.ceil(implicitWidth), Math.floor(bounds.width * 0.44)))
        height: bounds.height
        text: consoleReadout.model ? consoleReadout.model.keys : ""
        font.pixelSize: 12
        font.hintingPreference: Font.PreferFullHinting
        color: "#909090"
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignRight
    }
}
