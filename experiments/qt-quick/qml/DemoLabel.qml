import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic

Label {
    property int textRendering: Text.NativeRendering

    color: palette.text
    font.pixelSize: 13
    font.hintingPreference: textRendering === Text.NativeRendering
                            ? Font.PreferVerticalHinting : Font.PreferNoHinting
    renderType: textRendering
    elide: Text.ElideRight
}
