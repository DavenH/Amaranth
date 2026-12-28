import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

Flickable {
    id: pane
    objectName: "audioSettingsViewport"
    required property var model
    required property real dialogHeight
    readonly property bool choicePopupOpen: typeChoice.popup.visible || outputChoice.popup.visible
            || rateChoice.popup.visible || bufferChoice.popup.visible || warning.visible
    contentWidth: width
    contentHeight: Math.max(height, content.contentEnd + 24)
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

    function focusInitialControl() {
        if (typeChoice.visible) {
            typeChoice.forceActiveFocus(Qt.PopupFocusReason);
        } else {
            outputChoice.forceActiveFocus(Qt.PopupFocusReason);
        }
    }
    Connections {
        target: pane.model
        function onCommandFailed(error) {
            if (pane.visible) {
                warning.message = error;
                warning.open();
            }
        }
    }
    Dialog {
        id: warning
        property string message: ""
        title: pane.model.captions.error
        modal: true
        standardButtons: Dialog.Ok
        width: Math.min(440, pane.width - 24)
        anchors.centerIn: parent
        background: Rectangle {
            color: "#212121"
            border.color: "#4d4d4d"
        }
        header: NativeText {
            text: warning.title
            color: "#b3b3b3"
            font.pixelSize: 15
            leftPadding: 12
            rightPadding: 12
            topPadding: 8
            bottomPadding: 8
            wrapMode: Text.Wrap
            elide: Text.ElideNone
        }
        footer: DialogButtonBox {
            palette.window: "#212121"
            standardButtons: Dialog.Ok
            delegate: OriginalTextButton {}
            onAccepted: warning.accept()
        }
        contentItem: NativeText {
            text: warning.message
            color: "#b3b3b3"
            wrapMode: Text.Wrap
            elide: Text.ElideNone
        }
    }
    onVisibleChanged: {
        if (!visible) {
            warning.close();
        }
    }

    Item {
        id: content
        width: pane.contentWidth
        readonly property int controlX: Math.round(width * 0.35)
        readonly property int controlWidth: Math.round(width * 0.6)
        readonly property real contentEnd: midiRows.y + midiRows.height + (bluetooth.visible ? 30 : 6)

        component Label: NativeText {
            width: content.controlX - 5
            height: 24
            color: "#b3b3b3"
            font.pixelSize: 15
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
        }
        component Choice: SettingsChoice {
            x: content.controlX
            width: content.controlWidth
            height: 24
            choiceOwner: pane.model
            popupAvailableHeight: pane.dialogHeight
        }
        component ActionButton: ScopedTextButton {
            id: actionButton
            required property var submitAction
            height: 24
            width: metrics.advanceWidth + 24
            scope: pane.model
            accepts: function(owner) { return owner && pane.visible; }
            prepare: function(owner) { return owner.captureChoice(); }
            onSubmitted: function(token) { submitAction(token); }
            TextMetrics {
                id: metrics
                font.pixelSize: 16
                text: actionButton.text
            }
        }
        Label {
            y: typeChoice.y
            visible: typeChoice.visible
            text: pane.model.captions.type
        }
        Choice {
            id: typeChoice
            objectName: "audioDeviceType"
            y: 15
            visible: pane.model.state.types.length > 1
            choices: pane.model.state.types
            selectedItem: pane.model.state.type
            fallbackText: pane.model.state.type
            commit: function(token, item) { return pane.model.chooseType(token, item); }
            Accessible.name: pane.model.captions.type
        }
        Label {
            y: outputChoice.y
            visible: outputChoice.visible
            text: pane.model.state.separateOutputs ? pane.model.captions.output : pane.model.captions.device
        }
        Choice {
            id: outputChoice
            objectName: "audioOutputDevice"
            visible: pane.model.state.backendAvailable
            y: typeChoice.visible ? typeChoice.y + typeChoice.height + 18 : 15
            width: content.controlWidth - test.width - 6
            choices: pane.model.state.outputs
            selectedItem: pane.model.state.output
            commit: function(token, item) { return pane.model.chooseOutput(token, item); }
            Accessible.name: pane.model.captions.output
        }
        ActionButton {
            id: test
            objectName: "audioTestSound"
            x: content.controlX + content.controlWidth - width
            y: outputChoice.y
            visible: outputChoice.visible
            text: "Test"
            enabled: pane.model.state.testAvailable
            submitAction: function(token) { return pane.model.test(token); }
        }

        component DeviceRows: Rectangle {
            id: box
            required property var rows
            required property var activate
            property bool midi: false
            color: "transparent"
            border.width: 1
            border.color: "#b2808080"
            x: content.controlX
            width: content.controlWidth

            function synchronizeRows() {
                if (!retainedRows || !list) {
                    return;
                }
                const selected = list.currentIndex >= 0 && list.currentIndex < retainedRows.count
                        ? retainedRows.get(list.currentIndex).item : null;
                for (let index = 0; index < rows.length; ++index) {
                    if (index < retainedRows.count) {
                        retainedRows.set(index, rows[index]);
                    } else {
                        retainedRows.append(rows[index]);
                    }
                }
                if (retainedRows.count > rows.length) {
                    retainedRows.remove(rows.length, retainedRows.count - rows.length);
                }
                list.currentIndex = selected === null ? -1 : rows.findIndex(function(row) {
                    return row.item === selected;
                });
            }
            onRowsChanged: synchronizeRows()
            Component.onCompleted: synchronizeRows()
            ListModel { id: retainedRows }

            ListView {
                id: list
                objectName: box.midi ? "audioMidiInputRows" : "audioOutputChannelRows"
                activeFocusOnTab: true
                anchors.fill: parent
                anchors.margins: 1
                model: retainedRows
                clip: true
                currentIndex: -1
                keyNavigationEnabled: true
                focus: false
                Keys.onReturnPressed: {
                    if (currentIndex >= 0 && currentIndex < box.rows.length) {
                        box.activate(pane.model.captureChoice(), box.rows[currentIndex].item);
                    }
                }
                Keys.onEnterPressed: {
                    if (currentIndex >= 0 && currentIndex < box.rows.length) {
                        box.activate(pane.model.captureChoice(), box.rows[currentIndex].item);
                    }
                }
                delegate: Item {
                    id: row
                    required property string item
                    required property string text
                    required property bool checked
                    required property int index
                    width: list.width - (bar.visible ? bar.width : 0)
                    height: 22
                    Rectangle {
                        anchors.fill: parent
                        color: box.midi && ListView.isCurrentItem ? "#4d808080" : "transparent"
                    }
                    TickBoxItem {
                        width: 22
                        height: row.height
                        tickBounds: Qt.rect(5.5, 2.75, 16.5, 16.5)
                        ticked: row.checked
                    }
                    NativeText {
                        x: 27
                        width: parent.width - x
                        height: parent.height
                        text: row.text
                        color: "#b3b3b3"
                        opacity: row.checked ? 1 : 0.6
                        font.pixelSize: 13
                        verticalAlignment: Text.AlignVCenter
                    }
                    MouseArea {
                        anchors.fill: parent
                        property string token: ""
                        property var item: null
                        function discard() {
                            const pending = token;
                            token = "";
                            if (pending && pane.model) {
                                pane.model.retireChoice(pending);
                            }
                        }
                        onPressed: {
                            item = row.item;
                            token = pane.model.captureChoice();
                        }
                        onClicked: function(mouse) {
                            list.currentIndex = row.index;
                            list.forceActiveFocus(Qt.MouseFocusReason);
                            const pending = token;
                            token = "";
                            if (mouse.x < 22) {
                                box.activate(pending, item);
                            } else {
                                pane.model.retireChoice(pending);
                            }
                        }
                        onDoubleClicked: {
                            list.currentIndex = row.index;
                            list.forceActiveFocus(Qt.MouseFocusReason);
                            discard();
                            box.activate(pane.model.captureChoice(), row.item);
                        }
                        onCanceled: discard()
                        Component.onDestruction: discard()
                    }
                }
                NativeText {
                    anchors.top: parent.top
                    width: parent.width
                    height: parent.height / 2
                    visible: box.midi && box.rows.length === 0
                    text: pane.model.captions.noMidi
                    font.pixelSize: 12
                    color: "#808080"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                ScrollBar.vertical: ScrollBar {
                    id: bar
                    width: 18
                    visible: list.contentHeight > list.height
                    policy: ScrollBar.AlwaysOn
                    padding: 0
                    minimumSize: height > 0 ? Math.min(1, 2 * width / height) : 1
                    contentItem: Item {}
                    background: ViewportScrollbarItem {
                        vertical: true
                        position: bar.visualPosition
                        size: bar.visualSize
                    }
                }
            }
        }
        Label {
            y: channelRows.y + (channelRows.height - height) / 2
            visible: channelRows.visible
            text: pane.model.captions.channels
        }
        DeviceRows {
            id: channelRows
            objectName: "audioOutputChannels"
            y: outputChoice.y + outputChoice.height + 6
            height: 22 * Math.min(4, Math.max(2, rows.length)) + 2
            visible: rows.length > 0
            rows: pane.model.state.channels
            activate: function(token, item) { return pane.model.toggleOutput(token, Number(item)); }
        }
        Label {
            y: rateChoice.y
            visible: rateChoice.visible
            text: pane.model.captions.rate
        }
        Choice {
            id: rateChoice
            objectName: "audioSampleRate"
            y: (channelRows.visible ? channelRows.y + channelRows.height + 6
                                    : outputChoice.y + outputChoice.height + 6) + 12
            visible: pane.model.state.currentDevice
            choices: pane.model.state.rates
            selectedItem: pane.model.state.rate
            fallbackText: pane.model.state.rateText
            commit: function(token, item) { return pane.model.chooseRate(token, item); }
            Accessible.name: pane.model.captions.rate
        }
        Label {
            y: bufferChoice.y
            visible: bufferChoice.visible
            text: pane.model.captions.buffer
        }
        Choice {
            id: bufferChoice
            objectName: "audioBufferSize"
            y: rateChoice.y + rateChoice.height + 6
            visible: pane.model.state.currentDevice
            choices: pane.model.state.buffers
            selectedItem: pane.model.state.buffer
            commit: function(token, item) { return pane.model.chooseBuffer(token, item); }
            Accessible.name: pane.model.captions.buffer
        }
        ActionButton {
            id: panelButton
            objectName: "audioControlPanel"
            x: content.controlX
            y: bufferChoice.y + bufferChoice.height + 12
            visible: pane.model.state.controlPanel
            text: "Control Panel"
            submitAction: function(token) { return pane.model.controlPanel(token); }
        }
        ActionButton {
            objectName: "audioResetDevice"
            x: panelButton.x + panelButton.width + 6
            y: panelButton.y
            visible: panelButton.visible
            text: "Reset Device"
            submitAction: function(token) { return pane.model.reset(token); }
        }
        Label {
            y: midiRows.y
            text: pane.model.captions.midi
        }
        DeviceRows {
            id: midiRows
            objectName: "audioMidiInputs"
            y: !pane.model.state.backendAvailable ? (typeChoice.visible ? typeChoice.y + 42 : 15)
                    : (panelButton.visible ? panelButton.y + panelButton.height + 6
                    : bufferChoice.visible ? bufferChoice.y + bufferChoice.height + 12
                    : channelRows.visible ? channelRows.y + channelRows.height + 18
                    : outputChoice.y + outputChoice.height + 18) + 6
            height: Math.max(46, Math.min(22 * rows.length + 2,
                    Math.min(192, pane.height - y - 30)))
            rows: pane.model.state.midi
            midi: true
            activate: function(token, item) { return pane.model.toggleMidi(token, item); }
        }
        ActionButton {
            id: bluetooth
            objectName: "audioBluetoothMidi"
            x: content.controlX
            y: midiRows.y + midiRows.height + 6
            visible: pane.model.state.bluetooth
            text: "Bluetooth MIDI"
            submitAction: function(token) { return pane.model.bluetooth(token); }
        }
    }
}
