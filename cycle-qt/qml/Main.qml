import QtQuick
import QtQuick.Controls.Basic
import Cycle.Native 1.0

ApplicationWindow {
    id: window
    objectName: "nativeCycleWindow"
    width: 1920
    height: 1016
    minimumWidth: 880
    minimumHeight: 540
    visible: true
    color: "#141414"
    title: (preset.title.length ? preset.title + " — " : "") + "Cycle Native"
    font.pixelSize: 12

    readonly property var presetOpenController: nativePresetOpenController
    readonly property var presetBrowserModel: nativePresetBrowserModel
    readonly property alias presetBrowserWindow: browserWindow
    property var presetSaveWindow: null
    property string closingToken: ""
    readonly property var fileMenuModel: nativeFileMenuModel
    readonly property var editMenuModel: nativeEditMenuModel
    readonly property var audioMenuModel: nativeAudioMenuModel
    readonly property var aboutModel: nativeAboutModel
    readonly property var audioSettingsModel: nativeAudioSettingsModel
    readonly property var qualitySettingsModel: nativeQualitySettingsModel
    readonly property var visualSettingsModel: nativeVisualSettingsModel
    readonly property alias settingsWindow: settingsDialog
    readonly property alias aboutWindow: aboutDialog
    readonly property var viewMenuModel: nativeViewMenuModel
    readonly property var viewDisplayOptionsModel: nativeViewDisplayOptionsModel
    readonly property bool fileCommandsAvailable: presetOpenController.acceptingRequests
            && !presetFiles.saving && !presetFiles.formToken.length && !openDialog.opened
    readonly property var presetFiles: nativePresetFileModel
    readonly property var preset: nativePresetModel
    readonly property var model: preset
    readonly property var modulationModel: nativeModulationModel
    readonly property alias modulationWindow: matrixWindow
    readonly property var morphModel: nativeMorphModel
    readonly property var oscillatorModel: nativeOscillatorModel
    readonly property var delayModel: nativeDelayModel
    readonly property var reverbModel: nativeReverbModel
    readonly property var equalizerModel: nativeEqualizerModel
    readonly property var unisonModel: nativeUnisonModel
    readonly property var keyboardModel: nativeKeyboardModel
    readonly property var playbackModel: nativePlaybackModel
    readonly property var transportMenuModel: nativeTransportMenuModel
    readonly property var envelopeCurveModel: nativeEnvelopeCurveModel
    readonly property var envelopeSurfaceModel: nativeEnvelopeSurfaceModel
    readonly property var envelopeSurfaceOverlayModel: nativeEnvelopeSurfaceOverlayModel
    readonly property var envelopePointSelectionModel: nativeEnvelopePointSelectionModel
    readonly property var envelopeDepthLineModel: nativeEnvelopeDepthLineModel
    readonly property var envelopeModel: nativeEnvelopeModel
    readonly property var spectrogramModel: nativeSpectrogramModel
    readonly property var graphicProducts: nativeGraphicProducts
    readonly property var spectrum2DModel: nativeSpectrum2DModel
    readonly property var spectrumOverlayModel: nativeSpectrumOverlayModel
    readonly property var spectrumDomainModel: nativeSpectrumDomainModel
    readonly property var timeMeshChooserModel: nativeTimeMeshChooserModel
    readonly property var spectrumMeshChooserModel: nativeSpectrumMeshChooserModel
    readonly property var timeLayerControlsModel: nativeTimeLayerControlsModel
    readonly property var spectrumLayerControlsModel: nativeSpectrumLayerControlsModel
    readonly property var timeLayerParametersModel: nativeTimeLayerParametersModel
    readonly property var spectrumLayerParametersModel: nativeSpectrumLayerParametersModel
    readonly property var timeLayerSelectorModel: nativeTimeLayerSelectorModel
    readonly property var spectrumLayerSelectorModel: nativeSpectrumLayerSelectorModel
    readonly property var envelopeLayerSelectorModel: nativeEnvelopeLayerSelectorModel
    readonly property var guideCurveModel: nativeGuideCurveModel
    readonly property var vertexPropertiesModel: nativeVertexPropertiesModel
    readonly property var vertexGuideModel: nativeVertexGuideModel
    readonly property var guidePointEditorModel: nativeGuidePointEditorModel
    readonly property bool authoringMiddleAvailable: guidePointEditorModel.tool === 0
    readonly property var timePointEditorModel: nativeTimePointEditorModel
    readonly property var timeDepthLineModel: nativeTimeDepthLineModel
    readonly property var guideLayerSelectorModel: nativeGuideLayerSelectorModel
    readonly property var guideMeshChooserModel: nativeGuideMeshChooserModel
    readonly property var envelopeMeshChooserModel: nativeEnvelopeMeshChooserModel
    readonly property var waveformSurfaceModel: nativeWaveformSurfaceModel
    readonly property var waveformSurfaceOverlayModel: nativeWaveformSurfaceOverlayModel
    readonly property var spectrogramOverlayModel: nativeSpectrogramOverlayModel
    readonly property var waveformProcessedModel: nativeWaveformProcessedModel
    readonly property var waveshaperModel: nativeWaveshaperModel
    readonly property var waveshaperMeshChooserModel: nativeWaveshaperMeshChooserModel
    readonly property var waveshaperCurveModel: nativeWaveshaperCurveModel
    readonly property var waveshaperPointEditorModel: nativeWaveshaperPointEditorModel
    readonly property var irModellerModel: nativeIrModellerModel
    readonly property var irModellerMeshChooserModel: nativeIrModellerMeshChooserModel
    readonly property var irModellerCurveModel: nativeIrModellerCurveModel
    readonly property var irModellerPointEditorModel: nativeIrModellerPointEditorModel
    readonly property var consoleModel: nativeConsoleModel

    Connections {
        target: window.timeMeshChooserModel
        function onChanged() {
            if (window.guidePointEditorModel) {
                window.guidePointEditorModel.refreshPresentationMetadata();
            }
            if (window.timePointEditorModel) {
                window.timePointEditorModel.refreshPresentationMetadata();
            }
        }
    }
    Connections {
        target: window.spectrumMeshChooserModel
        function onChanged() {
            if (window.guidePointEditorModel) {
                window.guidePointEditorModel.refreshPresentationMetadata();
            }
            if (window.timePointEditorModel) {
                window.timePointEditorModel.refreshPresentationMetadata();
            }
        }
    }
    Connections {
        target: window.guideMeshChooserModel
        function onChanged() {
            if (window.guidePointEditorModel) {
                window.guidePointEditorModel.refreshPresentationMetadata();
            }
            if (window.timePointEditorModel) {
                window.timePointEditorModel.refreshPresentationMetadata();
            }
        }
    }

    function showFeedback(text, hints, priority = 0) {
        if (hints) {
            consoleModel.updateAll(hints.keys, text, hints.left, hints.right, hints.scroll, hints.middle, priority);
        } else {
            consoleModel.write(text, priority);
        }
    }
    function showAuthoringFeedback(text, priority, hints, canvas) {
        const usage = hints || (canvas ? canvas.viewportHints() : null);
        showFeedback(text, usage ? {
            keys: usage.keys, left: usage.left, right: usage.right, scroll: usage.scroll,
            middle: usage.middle && authoringMiddleAvailable
        } : null, priority);
    }
    Connections {
        target: window.timePointEditorModel
        function onFeedback(text, priority, hints) { window.showAuthoringFeedback(text, priority, hints, timeCanvas); }
    }
    Connections {
        target: window.guidePointEditorModel
        function onFeedback(text, priority, hints) { window.showAuthoringFeedback(text, priority, hints, guideCanvas); }
    }
    Connections {
        target: window.waveshaperPointEditorModel
        function onFeedback(text, priority, hints) { window.showAuthoringFeedback(text, priority, hints, waveshaperCanvas); }
    }
    Connections {
        target: window.irModellerPointEditorModel
        function onFeedback(text, priority, hints) { window.showAuthoringFeedback(text, priority, hints, irCanvas); }
    }
    Connections {
        target: window.waveformSurfaceOverlayModel
        function onFeedback(message) { window.consoleModel.write(message); }
    }
    Connections {
        target: window.spectrogramOverlayModel
        function onFeedback(message) { window.consoleModel.write(message); }
    }
    Connections {
        target: window.envelopeSurfaceOverlayModel
        function onFeedback(message) { window.consoleModel.write(message); }
    }
    Connections {
        target: window.preset
        function onErrorOccurred(message) { window.consoleModel.write(message); }
    }

    Connections {
        target: window.graphicProducts
        function onErrorOccurred(message) { window.consoleModel.write(message); }
    }

    Connections {
        target: window.spectrum2DModel
        function onErrorOccurred(message) { window.consoleModel.write(message); }
        function onFeedback(message) { window.consoleModel.write(message); }
    }

    Connections {
        target: window.envelopeCurveModel
        function onErrorOccurred(message) { window.consoleModel.write(message); }
    }
    Connections {
        target: window.envelopePointSelectionModel
        function onFeedback(text, priority, hints) { window.showAuthoringFeedback(text, priority, hints, envelopeCanvas); }
    }

    onClosing: function(event) {
        const approved = window.presetOpenController.consumeCloseApproval(window.closingToken);
        window.closingToken = "";
        if (!approved) {
            event.accepted = false;
            window.presetOpenController.requestClose();
            return;
        }
        if (window.presetSaveWindow) {
            window.presetSaveWindow.close();
        }
        matrixWindow.close();
        aboutDialog.retire();
        settingsDialog.retire();
        openDialog.retire();
        irControls.closeTransientUi();
        envelopeControls.closeTransientUi();
        waveshaperControls.closeTransientUi();
        browserWindow.close();
        presetOpenController.cancel(presetOpenController.requestToken);
    }

    Component.onDestruction: {
        aboutDialog.retire();
        settingsDialog.retire();
        openDialog.retire();
        presetOpenController.cancel(presetOpenController.requestToken);
        if (window.presetSaveWindow) {
            window.presetSaveWindow.close();
        }
    }

    Component { id: presetSaveComponent; PresetSaveWindow {} }
    Connections {
        target: window.presetSaveWindow
        function onClosing(event) {
            const retired = window.presetSaveWindow;
            window.presetSaveWindow = null;
            Qt.callLater(function() {
                if (retired) {
                    retired.destroy();
                }
            });
        }
    }
    Connections {
        target: window.presetFiles
        function onSaveAsRequested(form) {
            if (window.presetSaveWindow) {
                window.presetSaveWindow.close();
            }
            const dialog = presetSaveComponent.createObject(window, {
                owner: window.presetFiles, form: form, ownerWindow: window
            });
            if (dialog) {
                window.presetSaveWindow = dialog;
                dialog.openSave();
            }
        }
        function onSaved(file, newFile) {
            window.presetBrowserModel.refresh();
        }
        function onErrorOccurred(message) {
            window.consoleModel.write(message);
        }
    }

    function requestOpen(file) { return presetOpenController.requestOpen(file); }
    Component.onCompleted: {
        if (initialPreset.toString().length) {
            preset.open(initialPreset);
        }
    }

    SettingsWindow {
        id: settingsDialog
        model: window.qualitySettingsModel
        audioModel: window.audioSettingsModel
        visualModel: window.visualSettingsModel
        ownerWindow: window
    }
    Connections {
        target: window.editMenuModel
        function onSettingsRequested() { settingsDialog.openSettings(); }
    }

    AboutWindow {
        id: aboutDialog
        model: window.aboutModel
        ownerWindow: window
    }

    ModulationWindow {
        id: matrixWindow
        model: window.modulationModel
        ownerWindow: window
        history: window.preset
        onFeedback: function(text, hints) { window.showFeedback(text, hints); }
    }

    PresetBrowserWindow {
        id: browserWindow
        model: window.presetBrowserModel
        ownerWindow: window
        onFeedback: function(text, hints) { window.showFeedback(text, hints); }
    }
    PresetReplacementDialog {
        id: discardDialog
        objectName: "presetDiscardDialog"
        controller: window.presetOpenController
        parent: browserWindow.visible && !controller.newPending && !controller.closePending
                ? browserWindow.contentItem : window.contentItem
    }
    PresetReplacementDialog {
        id: revertDialog
        objectName: "presetRevertDialog"
        controller: window.presetOpenController
        parent: window.contentItem
        reverting: true
    }
    Connections {
        target: window.presetOpenController
        function onConfirmationRequested(file, token) {
            const dialog = window.presetOpenController.revertPending ? revertDialog : discardDialog;
            dialog.openRequest(token);
        }
        function onCloseApproved(token) {
            Qt.callLater(function() {
                if (window && window.presetOpenController.isCloseApproved(token)) {
                    window.closingToken = token;
                    window.close();
                }
            });
        }
        function onStateChanged() {
            if (!window.presetOpenController.confirmationPending || window.presetOpenController.waitingForSave) {
                discardDialog.close();
                revertDialog.close();
            }
        }
        function onErrorOccurred(message) { window.consoleModel.write(message); }
    }
    Connections {
        target: window.presetBrowserModel
        function onStateChanged() {
            if (!window.presetBrowserModel.opened && discardDialog.parent === browserWindow.contentItem
                    && discardDialog.scope) {
                discardDialog.scope.owner.cancel(discardDialog.scope.token);
            }
        }
    }
    PresetOpenDialog {
        id: openDialog
        model: window.visualSettingsModel
        ownerWindow: window
        controller: window.presetOpenController
        files: window.presetFiles
        fileMenuModel: window.fileMenuModel
        currentFolder: nativePresetDir
        onFileAccepted: function(file) { window.requestOpen(file); }
    }
    Shortcut {
        sequence: StandardKey.New
        enabled: window.fileCommandsAvailable
        onActivated: window.presetOpenController.requestNew()
    }

    Shortcut {
        sequence: StandardKey.Save
        enabled: window.fileCommandsAvailable && window.preset.modified
        onActivated: window.presetFiles.requestSave()
    }
    Shortcut {
        sequence: StandardKey.SaveAs
        enabled: window.fileCommandsAvailable
        onActivated: window.presetFiles.requestSaveAs()
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: preset.canUndo
        onActivated: preset.undo()
    }
    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: preset.canRedo
        onActivated: preset.redo()
    }

    Binding { target: window.playbackModel; property: "waveformViewport"; value: waveformSurfaceCanvas.viewportModel }
    Binding { target: window.playbackModel; property: "spectrumViewport"; value: spectrogramCanvas.viewportModel }
    Binding { target: window.playbackModel; property: "envelopeViewport"; value: envelopeCanvas.viewportModel }

    Connections {
        target: window.transportMenuModel
        function onBrowserRequested() { browserWindow.openBrowser(); }
    }

    Connections {
        target: window.morphModel
        function onNavigationProgressRequested(position) { window.playbackModel.setProgress(position, false); }
    }

    WorkspaceShortcutInput {
        id: workspaceShortcuts
        onSpectrumDomainToggleRequested: {
            const owner = window.spectrumDomainModel;
            owner.selectMagnitude(!owner.magnitude);
        }
        onSpectrumModeRequested: function(mode) { window.spectrumLayerControlsModel.commandMode(mode); }
        onEffectsRequested: layout.selectBottom(CycleLayoutItem.Effects)
        onWaveformRequested: layout.selectBottom(CycleLayoutItem.Waveform)
    }

    CycleLayoutItem {
        id: layout
        objectName: "cycleLayout"
        envelopeSurface: window.morphModel.primaryAxis !== 0
        Keys.priority: Keys.AfterItem
        Keys.onPressed: function(event) {
            const focused = window.activeFocusItem;
            const textInput = focused instanceof TextInput || focused instanceof TextEdit;
            if (!textInput && workspaceShortcuts.handleKey(event.key, event.modifiers)) {
                event.accepted = true;
            } else if (!textInput && window.morphModel.handlePolicyKey(event.key, event.modifiers)) {
                event.accepted = true;
            } else if (!textInput && window.morphModel.handleNavigationKey(event.key, event.modifiers,
                    waveformSurfaceCanvas.viewportModel.zoomRect.width)) {
                event.accepted = true;
            } else if (window.transportMenuModel.handleKey(event.key, event.modifiers)) {
                event.accepted = true;
            }
        }
        model: nativeLayoutDocumentModel
        anchors.fill: parent

        WorkspaceChrome {
            anchors.fill: parent
            model: layout
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        MenuBar {
            id: cycleMenuBar
            objectName: "cycleMenuBar"
            x: layout.menuBounds.x
            y: layout.menuBounds.y
            width: layout.menuBounds.width
            height: layout.menuBounds.height
            palette.window: "#212121"
            palette.base: "#212121"
            palette.windowText: "#b3b3b3"
            palette.dark: "#444444"
            palette.mid: "#171717"
            palette.midlight: "#292929"
            palette.light: "#292929"
            palette.text: "#b3b3b3"
            palette.buttonText: "#b3b3b3"
            palette.highlight: "#171717"
            palette.highlightedText: "#dedbd4"
            delegate: MenuBarItem {
                implicitWidth: implicitContentWidth + leftPadding + rightPadding
                height: cycleMenuBar.height
                topPadding: 0
                bottomPadding: 0
                leftPadding: 5
                rightPadding: 5
            }
            FileMenu {
                model: window.fileMenuModel
                palette: cycleMenuBar.palette
                onFeedback: function(text, hints) { window.showFeedback(text, hints); }
            }
            EditMenu {
                model: window.editMenuModel
                palette: cycleMenuBar.palette
                onFeedback: function(text, hints) { window.showFeedback(text, hints); }
            }
            TransportMenu {
                model: window.transportMenuModel
                palette: cycleMenuBar.palette
                onFeedback: function(text, hints) { window.showFeedback(text, hints); }
            }
            ViewMenu {
                model: window.viewDisplayOptionsModel
                colourModel: window.viewMenuModel
                processedModel: window.waveformProcessedModel
                palette: cycleMenuBar.palette
                onFeedback: function(text, hints) { window.showFeedback(text, hints); }
            }
            AudioMenu {
                palette: cycleMenuBar.palette
                model: window.audioMenuModel
                onModulationRequested: matrixWindow.openMatrix()
                onFeedback: function(text, hints) { window.showFeedback(text, hints); }
            }
            HelpMenu {
                model: window.aboutModel
                palette: cycleMenuBar.palette
                onAboutRequested: aboutDialog.openAbout()
                onFeedback: function(text, hints) { window.showFeedback(text, hints); }
            }
            background: Rectangle { color: "#202020" }
        }
        CollapsedRail {
            model: layout
            onPresetsRequested: browserWindow.openBrowser()
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        ConsoleReadout {
            objectName: "cycleConsole"
            x: layout.consoleBounds.x
            y: layout.consoleBounds.y
            width: layout.consoleBounds.width
            height: layout.consoleBounds.height
            model: window.consoleModel
        }
        MorphPanel {
            x: layout.morphBounds.x
            y: layout.morphBounds.y
            width: layout.morphBounds.width
            height: layout.morphBounds.height
            model: window.morphModel
            modulation: window.modulationModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        OscillatorControls {
            x: layout.oscillatorBounds.x
            y: layout.oscillatorBounds.y
            width: layout.oscillatorBounds.width
            height: layout.oscillatorBounds.height
            model: window.oscillatorModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        PresetToolbar {
            x: layout.generalControlsBounds.x
            y: layout.generalControlsBounds.y
            width: layout.generalControlsBounds.width
            height: layout.generalControlsBounds.height
            saveEnabled: !window.presetFiles.saving
            navigationEnabled: !window.presetBrowserModel.scanning && window.presetBrowserModel.count > 0
            onSaveRequested: window.presetFiles.requestSave()
            onBrowserRequested: browserWindow.openBrowser()
            onPreviousRequested: window.presetBrowserModel.previous()
            onNextRequested: window.presetBrowserModel.next()
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        ToolToolbar {
            x: layout.generalControlsBounds.x
            y: layout.generalControlsBounds.y
            width: layout.generalControlsBounds.width
            height: layout.generalControlsBounds.height
            model: window.guidePointEditorModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        TransportToolbar {
            x: layout.generalControlsBounds.x
            y: layout.generalControlsBounds.y
            width: layout.generalControlsBounds.width
            height: layout.generalControlsBounds.height
            playing: window.playbackModel.playing
            transportEnabled: window.playbackModel.available
            onPlayRequested: window.playbackModel.togglePlayback()
            onRewindRequested: window.playbackModel.rewind()
            onEndRequested: window.playbackModel.toEnd()
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        PlaybackPanel {
            x: layout.playbackBounds.x
            y: layout.playbackBounds.y
            width: layout.playbackBounds.width
            height: layout.playbackBounds.height
            model: window.playbackModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        VertexPropertiesPanel {
            x: layout.propsBounds.x
            y: layout.propsBounds.y
            width: layout.propsBounds.width
            height: layout.propsBounds.height
            model: window.vertexPropertiesModel
            guideModel: window.vertexGuideModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        KeyboardStrip {
            x: layout.keyboardBounds.x
            y: layout.keyboardBounds.y
            width: layout.keyboardBounds.width
            height: layout.keyboardBounds.height
            model: window.keyboardModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        UnisonRow {
            x: layout.unisonBounds.x
            y: layout.unisonBounds.y
            width: layout.unisonBounds.width
            height: layout.unisonBounds.height
            model: window.unisonModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        EqualizerRow {
            x: layout.equalizerBounds.x
            y: layout.equalizerBounds.y
            width: layout.equalizerBounds.width
            height: layout.equalizerBounds.height
            model: window.equalizerModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        EffectRow {
            objectName: "originalReverbPanel"
            title: "REVERB"
            controlPrefix: "reverb"
            x: layout.reverbBounds.x
            y: layout.reverbBounds.y
            width: layout.reverbBounds.width
            height: layout.reverbBounds.height
            model: window.reverbModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        DelayRow {
            x: layout.delayBounds.x
            y: layout.delayBounds.y
            width: layout.delayBounds.width
            height: layout.delayBounds.height
            model: window.delayModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        IrModellerControls {
            id: irControls
            visualSettingsModel: window.visualSettingsModel
            ownerWindow: window
            x: layout.irModellerControlsBounds.x
            y: layout.irModellerControlsBounds.y
            width: layout.irModellerControlsBounds.width
            height: layout.irModellerControlsBounds.height
            model: window.irModellerModel
            meshChooserModel: window.irModellerMeshChooserModel
            viewport: irCanvas.viewportModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        Binding {
            target: window.graphicProducts
            property: "preparationWidth"
            value: layout.graphicPreparationWidth
        }
        OscillatorLayerControls {
            x: layout.spectrumControlsBounds.x
            y: layout.spectrumControlsBounds.y
            width: layout.spectrumControlsBounds.width
            height: layout.spectrumControlsBounds.height
            spectral: true
            model: window.spectrumLayerControlsModel
            parameters: window.spectrumLayerParametersModel
            selectorModel: window.spectrumLayerSelectorModel
            meshChooserModel: window.spectrumMeshChooserModel
            domainModel: window.spectrumDomainModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        SpectrogramCanvas {
            id: spectrogramCanvas
            x: layout.spectrogramBounds.x
            y: layout.spectrogramBounds.y
            width: layout.spectrogramBounds.width
            height: layout.spectrogramBounds.height
            model: window.spectrogramModel
            overlayModel: window.spectrogramOverlayModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        Component {
            id: waveformRaggedSurface
            ColumnSurfaceItem {
                objectName: "waveformRaggedSurface"
                source: window.waveformSurfaceModel.fallbackSource
                viewport: waveformSurfaceCanvas.viewportModel
            }
        }
        OscillatorLayerControls {
            x: layout.waveformSurfaceControlsBounds.x
            y: layout.waveformSurfaceControlsBounds.y
            width: layout.waveformSurfaceControlsBounds.width
            height: layout.waveformSurfaceControlsBounds.height
            model: window.timeLayerControlsModel
            parameters: window.timeLayerParametersModel
            selectorModel: window.timeLayerSelectorModel
            meshChooserModel: window.timeMeshChooserModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        WaveformSurfaceCanvas {
            id: waveformSurfaceCanvas
            x: layout.waveformSurfaceBounds.x
            y: layout.waveformSurfaceBounds.y
            width: layout.waveformSurfaceBounds.width
            height: layout.waveformSurfaceBounds.height
            model: window.waveformSurfaceModel
            overlayModel: window.waveformSurfaceOverlayModel
            fallback: model.ragged ? waveformRaggedSurface : null
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        Spectrum2DCanvas {
            id: spectrum2DCanvas
            x: layout.spectrum2DBounds.x
            y: layout.spectrum2DBounds.y
            width: layout.spectrum2DBounds.width
            height: layout.spectrum2DBounds.height
            model: window.spectrum2DModel
            overlayModel: window.spectrumOverlayModel
            onPointerPositionChanged: function(x, y, inside) {
                window.spectrum2DModel.updatePointer(spectrum2DCanvas.viewportModel, x, y, inside);
            }
            onPointerHintsChanged: function(hints) {
                window.consoleModel.setMouseUsage(hints.left, hints.right, hints.scroll, hints.middle);
            }
            onPointerEntered: function(hints) {
                window.consoleModel.setKeys(hints.keys);
                window.consoleModel.setMouseUsage(hints.left, hints.right, hints.scroll, hints.middle);
            }
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        TabbedSelectorItem {
            objectName: "originalTopTabs"
            x: layout.topTabBounds.x
            y: layout.topTabBounds.y
            width: layout.topTabBounds.width
            height: layout.topTabBounds.height
            visible: width > 0 && height > 0
            tabs: [qsTr("Spectrum"), qsTr("Guide Curves")]
            legibleText: true
            selectedTab: layout.topSelection
            onTabActivated: function(index) { layout.selectTop(index); }
        }
        GuideControls {
            x: layout.guideControlsBounds.x
            y: layout.guideControlsBounds.y
            width: layout.guideControlsBounds.width
            height: layout.guideControlsBounds.height
            model: window.guideCurveModel
            selectorModel: window.guideLayerSelectorModel
            meshChooserModel: window.guideMeshChooserModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        GuideCanvas {
            id: guideCanvas
            x: layout.guideBounds.x
            y: layout.guideBounds.y
            width: layout.guideBounds.width
            height: layout.guideBounds.height
            model: window.guideCurveModel
            editor: window.guidePointEditorModel
            authoringKeys: window.guidePointEditorModel.valid ? window.guidePointEditorModel.authoringKeys : ""
            middleZoomAvailable: window.authoringMiddleAvailable && window.guidePointEditorModel.valid
            pointEditingAvailable: window.guidePointEditorModel.valid
                && (window.guidePointEditorModel.tool === 0 || window.guidePointEditorModel.tool === 1)
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        EnvelopeControls {
            id: envelopeControls
            x: layout.envelopeControlsBounds.x
            y: layout.envelopeControlsBounds.y
            width: layout.envelopeControlsBounds.width
            height: layout.envelopeControlsBounds.height
            model: window.envelopeModel
            markerModel: window.envelopePointSelectionModel
            meshChooserModel: window.envelopeMeshChooserModel
            selectorModel: window.envelopeLayerSelectorModel
            viewport: envelopeCanvas.viewportModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        EnvelopeCanvas {
            id: envelopeCanvas
            objectName: "originalEnvelopeCanvas"
            visible: !layout.envelopeSurface
            playbackPosition: window.playbackModel.envelopePosition
            x: layout.envelopeBounds.x
            y: layout.envelopeBounds.y
            width: layout.envelopeBounds.width
            height: layout.envelopeBounds.height
            namePrefix: "envelope"
            source: window.envelopeCurveModel.source
            editor: window.envelopePointSelectionModel
            depthSource: window.envelopeDepthLineModel
            leftEditingAvailable: window.envelopePointSelectionModel.leftEditingAvailable
            rightEditingAvailable: window.envelopePointSelectionModel.rightEditingAvailable
            middleZoomAvailable: window.authoringMiddleAvailable && window.envelopePointSelectionModel.valid
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        EnvelopeSurfaceCanvas {
            id: envelopeSurfaceCanvas
            x: layout.envelopeBounds.x
            y: layout.envelopeBounds.y
            width: layout.envelopeBounds.width
            height: layout.envelopeBounds.height
            visible: layout.envelopeSurface
            model: window.envelopeSurfaceModel
            overlayModel: window.envelopeSurfaceOverlayModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        IrModellerAuthoredCanvas {
            id: irCanvas
            x: layout.irModellerBounds.x
            y: layout.irModellerBounds.y
            width: layout.irModellerBounds.width
            height: layout.irModellerBounds.height
            source: window.irModellerCurveModel.source
            editor: window.irModellerPointEditorModel
            graphicSource: window.irModellerCurveModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        WaveshaperControls {
            id: waveshaperControls
            x: layout.waveshaperControlsBounds.x
            y: layout.waveshaperControlsBounds.y
            width: layout.waveshaperControlsBounds.width
            height: layout.waveshaperControlsBounds.height
            model: window.waveshaperModel
            meshChooserModel: window.waveshaperMeshChooserModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        WaveshaperAuthoredCanvas {
            id: waveshaperCanvas
            x: layout.waveshaperBounds.x
            y: layout.waveshaperBounds.y
            width: layout.waveshaperBounds.width
            height: layout.waveshaperBounds.height
            source: window.waveshaperCurveModel.source
            editor: window.waveshaperPointEditorModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
        Time2DCanvas {
            id: timeCanvas
            x: layout.waveformBounds.x
            y: layout.waveformBounds.y
            width: layout.waveformBounds.width
            height: layout.waveformBounds.height
            source: window.model.source
            editor: window.timePointEditorModel
            authoringKeys: window.timePointEditorModel.valid ? window.timePointEditorModel.authoringKeys : ""
            middleZoomAvailable: window.authoringMiddleAvailable && window.timePointEditorModel.valid
            leftEditingAvailable: window.timePointEditorModel.leftEditingAvailable
            rightEditingAvailable: window.timePointEditorModel.rightEditingAvailable
            depthSource: window.timeDepthLineModel
            processedSource: window.waveformProcessedModel
            onFeedback: function(text, hints) { window.showFeedback(text, hints); }
        }
    }
}
