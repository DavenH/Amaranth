import QtQuick

OriginalTextButton {
    property var scope: null
    required property var accepts
    property var prepare: function(context) { return context; }
    property var pending: null
    signal submitted(var values)

    function capture() {
        if (!pending && accepts(scope)) {
            pending = { scope: scope, values: prepare(scope) };
        }
    }
    function discard() { pending = null; }
    function execute() {
        const command = pending;
        discard();
        if (command && scope === command.scope && accepts(command.scope)) {
            submitted(command.values);
        }
    }
    function activate() {
        capture();
        execute();
    }
    onPressedChanged: {
        if (pressed) {
            capture();
        }
    }
    onCanceled: discard()
    onClicked: execute()
    Keys.onReturnPressed: activate()
    Keys.onEnterPressed: activate()
}
