import QtQuick

Item {
    id: binding
    visible: false
    required property QtObject pointer
    required property QtObject editScope
    property var captured: null
    signal started()
    signal aboutToUpdate()
    signal updated()
    signal settled()

    function owns(active) {
        return active !== null && active.pointer === pointer && active.scope === editScope
            && active.scope && active.scope.lease === active.lease && active.scope.valid();
    }
    function current(active, serial) {
        return active !== null && active.serial === serial && owns(active)
            && active.pointer.captureSerial === serial && active.pointer.pressed;
    }
    function finishLease(active, cancel) {
        if (active && active.lease && active.scope && active.scope.lease === active.lease) {
            if (cancel) {
                active.scope.cancel();
            } else {
                active.scope.commit();
            }
        }
    }
    function cancel() {
        const item = binding;
        const active = captured;
        const complete = finishLease;
        captured = null;
        const source = active ? active.pointer : pointer;
        if (source) {
            source.cancelInput(active ? active.serial : source.captureSerial);
        }
        complete(active, true);
        if (active && item && item.captured === null) {
            item.settled();
        }
    }
    function begin(serial) {
        const item = binding;
        const source = pointer;
        const scope = editScope;
        const complete = finishLease;
        if (captured !== null) {
            cancel();
        }
        if (!item || item.pointer !== source || item.editScope !== scope || !source || !scope
                || source.captureSerial !== serial) {
            return;
        }
        const lease = scope.begin();
        if (!item || item.pointer !== source || item.editScope !== scope || !source || !scope
                || source.captureSerial !== serial || !lease || scope.lease !== lease || !scope.valid()) {
            if (source) {
                source.cancelInput(serial);
            }
            complete({ scope: scope, lease: lease }, true);
            return;
        }
        const active = { pointer: source, scope: scope, lease: lease, serial: serial };
        captured = active;
        if (!source.admit(serial)) {
            if (item && item.captured === active) {
                item.cancel();
            }
            return;
        }
        if (item && item.current(active, serial)) {
            item.started();
        }
    }
    function finish(serial, cancel) {
        const item = binding;
        const active = captured;
        const complete = finishLease;
        if (!active || active.serial !== serial) {
            return;
        }
        captured = null;
        complete(active, cancel);
        if (item && item.captured === null) {
            item.settled();
        }
    }

    onPointerChanged: cancel()
    onEditScopeChanged: cancel()
    Component.onDestruction: cancel()

    Connections {
        target: binding.editScope
        function onLeaseChanged() {
            if (binding.captured !== null && !binding.owns(binding.captured)) {
                binding.cancel();
            }
        }
    }
    Connections {
        target: binding.pointer
        function onPressRequested(serial) { binding.begin(serial); }
        function onAboutToUpdate(serial) {
            if (binding.current(binding.captured, serial)) {
                binding.aboutToUpdate();
            }
        }
        function onValueRequested(serial, value) {
            const active = binding.captured;
            if (binding.current(active, serial)) {
                active.lease.update(value);
            } else if (binding.pointer) {
                binding.pointer.cancelInput(serial);
            }
        }
        function onUpdated(serial) {
            if (binding.current(binding.captured, serial)) {
                binding.updated();
            }
        }
        function onFinished(serial, cancelled) { binding.finish(serial, cancelled); }
    }
}
