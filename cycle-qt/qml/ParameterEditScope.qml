import QtQuick
import QtQuick.Window

Item {
    id: scope
    visible: false

    required property Item control
    property QtObject owner: null
    property int parameterId: -1
    property var lease: null
    property int serial: 0
    readonly property bool editing: lease !== null
    readonly property bool controlVisible: control !== null && control.visible
    readonly property bool controlEnabled: control !== null && control.enabled
    readonly property bool controlFocused: control !== null && control.activeFocus
    readonly property bool windowActive: control !== null && control.Window.window !== null && control.Window.window.active
    property var cancelPointer: function() {}
    property var captureEdit: function(owner, index) {
        if (!owner || !owner.beginEdit(index)) {
            return null;
        }
        return {
            owner: owner,
            valid: function() { return owner && owner.editing; },
            update: function(value) { return owner && owner.updateValue(value); },
            commit: function() { return owner && owner.commitEdit(); },
            cancel: function() { return owner && owner.cancelEdit(); }
        };
    }

    function valid() {
        return lease !== null && lease.owner === owner && lease.valid();
    }
    function cancel(clearPointer) {
        const target = scope;
        const captured = lease;
        const retiring = ++serial;
        lease = null;
        if (clearPointer !== false && target && target.serial === retiring) {
            target.cancelPointer();
        }
        if (captured && captured.valid()) {
            captured.cancel();
        }
    }
    function begin() {
        const target = scope;
        const previous = serial;
        cancel(false);
        if (!target || serial !== previous + 1) {
            return null;
        }
        const opening = ++serial;
        const openingOwner = owner;
        const captured = captureEdit(openingOwner, parameterId);
        if (!target || target.serial !== opening || target.owner !== openingOwner
                || !target.control || !target.control.visible || !target.control.enabled
                || !captured || !captured.valid()) {
            if (target && target.serial === opening) {
                target.cancelPointer();
            }
            if (captured && captured.valid()) {
                captured.cancel();
            }
            return null;
        }
        lease = captured;
        return captured;
    }
    function commit() {
        if (!control || !control.visible || !control.enabled || !control.activeFocus
                || !control.Window.window || !control.Window.window.active || !valid()) {
            cancel();
            return;
        }
        const captured = lease;
        ++serial;
        lease = null;
        captured.commit();
    }
    function update(value) {
        if (valid()) {
            return lease.update(value);
        }
        return false;
    }
    function reconcileOwner() {
        if (editing && !valid()) {
            cancel();
        }
    }

    onOwnerChanged: cancel()
    onParameterIdChanged: cancel()
    onControlVisibleChanged: { if (!controlVisible) { cancel(); } }
    onControlEnabledChanged: { if (!controlEnabled) { cancel(); } }
    onControlFocusedChanged: { if (!controlFocused) { cancel(); } }
    onWindowActiveChanged: { if (!windowActive) { cancel(); } }
    Component.onDestruction: cancel()

    Connections {
        target: scope.owner
        ignoreUnknownSignals: true
        function onValuesChanged() { scope.reconcileOwner(); }
        function onEditingChanged() { scope.reconcileOwner(); }
    }
}
