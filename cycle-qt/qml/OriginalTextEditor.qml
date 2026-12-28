import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

TextField {
    id: editor
    property alias backgroundColour: editorPaint.backgroundColour
    property alias textColour: editorPaint.textColour
    property alias outlineColour: editorPaint.outlineColour
    property alias focusedOutlineColour: editorPaint.focusedOutlineColour

    height: 26
    leftPadding: 5
    rightPadding: 5
    topPadding: 4
    bottomPadding: 2
    renderType: Text.NativeRendering
    color: editorPaint.textColour
    selectionColor: editorPaint.selectionColour
    selectedTextColor: editorPaint.selectedTextColour
    selectByMouse: true
    onActiveFocusChanged: {
        if (activeFocus) {
            selectAll();
        }
    }
    background: TextEditorFrameItem {
        id: editorPaint
        focused: editor.activeFocus
        readOnly: editor.readOnly
    }
    cursorDelegate: Rectangle {
        width: 1
        height: editor.cursorRectangle.height
        color: editorPaint.caretColour
    }
}
