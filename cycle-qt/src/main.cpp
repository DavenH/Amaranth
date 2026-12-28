#include <utility>

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QResource>
#include <QTimer>
#include <QtQml>

#include <App/CycleAudioPlayback.h>
#include <App/CycleEngineBootstrap.h>

#include "JuceHeader.h"
#include "ConsoleModel.h"
#include "CycleLayoutItem.h"
#include "LayoutDocumentModel.h"
#include "PresetFileModel.h"
#include "FileMenuModel.h"
#include "EditMenuModel.h"
#include "AboutModel.h"
#include "AudioSettingsModel.h"
#include "JuceEventPump.h"
#include "QualitySettingsModel.h"
#include "VisualSettingsModel.h"
#include "AudioMenuModel.h"
#include "TimeSurfaceColourMenuModel.h"
#include "ViewDisplayOptionsModel.h"
#include "presentation/PresetToolbarItem.h"
#include "presentation/ToolToolbarItem.h"
#include "presentation/TransportToolbarItem.h"
#include "presentation/PlaybackItem.h"
#include "presentation/EnvelopePlaybackItem.h"
#include "presentation/PulloutBoxItem.h"
#include "presentation/PresetFileChooserItem.h"
#include "presentation/TextButtonItem.h"
#include "presentation/FileBrowserUpItem.h"
#include "presentation/CornerResizeItem.h"
#include "presentation/FileBrowserRowItem.h"
#include "presentation/TextEditorFrameItem.h"
#include "DelayPanelModel.h"
#include "EqualizerPanelModel.h"
#include "EnvelopeCurveModel.h"
#include "EnvelopeSurfaceModel.h"
#include "EnvelopeSurfaceOverlayModel.h"
#include "EnvelopePointSelectionModel.h"
#include "EnvelopeDepthLineModel.h"
#include "EnvelopePanelModel.h"
#include "GuideCurveModel.h"
#include "GuidePointEditorModel.h"
#include "WaveshaperPointEditorModel.h"
#include "VertexPropertiesModel.h"
#include "VertexGuideModel.h"
#include "TimePointEditorModel.h"
#include "TimeDepthLineModel.h"
#include "SurfaceOverlayModel.h"
#include "presentation/SurfaceOverlayItem.h"
#include "presentation/CurveGuideTagItem.h"
#include "presentation/DepthLineItem.h"
#include "presentation/TimePointInputItem.h"
#include "presentation/SurfacePointInputItem.h"
#include "presentation/EnvelopeSurfacePointInputItem.h"
#include "presentation/EnvelopePointInputItem.h"
#include "presentation/SpectrumPointInputItem.h"
#include "presentation/PointOverlayItem.h"
#include "presentation/SelectionOverlayItem.h"
#include "presentation/GuidePointInputItem.h"
#include "presentation/WaveshaperPointInputItem.h"
#include "presentation/GuideBackgroundItem.h"
#include "presentation/GuideControlsItem.h"
#include "presentation/VertexPropertiesItem.h"
#include "SpectrogramModel.h"
#include "GraphicProductsModel.h"
#include "Spectrum2DModel.h"
#include "SpectrumOverlayModel.h"
#include "SpectrumDomainModel.h"
#include "OscillatorLayerControlsModel.h"
#include "SourceLayerParametersModel.h"
#include "SourceMeshChooserModel.h"
#include "GuideMeshChooserModel.h"
#include "EnvelopeMeshChooserModel.h"
#include "WaveshaperMeshChooserModel.h"
#include "IrModellerMeshChooserModel.h"
#include "presentation/MeshSelectorItem.h"
#include "presentation/MeshSaveItem.h"
#include "presentation/PopupMenuBackgroundItem.h"
#include "presentation/PopupMenuRowItem.h"
#include "LayerSelectorModel.h"
#include "presentation/OscillatorLayerControlsItem.h"
#include "presentation/IndexedComboItem.h"
#include "presentation/SettingsChoiceInput.h"
#include "presentation/TickBoxItem.h"
#include "presentation/SelectorItem.h"
#include "presentation/SpectrumDomainItem.h"
#include "WaveformSurfaceModel.h"
#include "WaveformProcessedModel.h"
#include "presentation/WaveformProcessedItem.h"
#include "presentation/ScalarSurfaceItem.h"
#include "presentation/Spectrum2DItem.h"
#include "presentation/ColumnSurfaceItem.h"
#include "presentation/EnvelopeControlsItem.h"
#include "KeyboardPanelModel.h"
#include "PlaybackModel.h"
#include "TransportMenuModel.h"
#include "WorkspaceShortcutInput.h"
#include "ModulationPanelModel.h"
#include "MorphPanelModel.h"
#include "OscillatorPanelModel.h"
#include "PresetViewModel.h"
#include "PresetBrowserModel.h"
#include "PresetOpenController.h"
#include "presentation/PresetBrowserFrameItem.h"
#include "presentation/PresetBrowserHeaderItem.h"
#include "presentation/PresetBrowserRowItem.h"
#include "presentation/TabbedSelectorItem.h"
#include "ReverbPanelModel.h"
#include "UnisonPanelModel.h"
#include "WaveformItem.h"
#include "WaveformViewportModel.h"
#include "NumericCurveSource.h"
#include "IrModellerPanelModel.h"
#include "IrModellerCurveModel.h"
#include "IrModellerPointEditorModel.h"
#include "presentation/IrModellerControlsItem.h"
#include "presentation/IrModellerGraphicItem.h"
#include "presentation/IrModellerPointInputItem.h"
#include "presentation/WorkspaceChromeItem.h"
#include "presentation/WorkspaceSplitterItem.h"
#include "WaveshaperCurveModel.h"
#include "WaveshaperPanelModel.h"
#include "presentation/WaveshaperControlsItem.h"
#include "presentation/WaveformBackgroundItem.h"
#include "presentation/ViewportScrollbarItem.h"
#include "presentation/ConsoleItem.h"
#include "presentation/CubeDisplayItem.h"
#include "presentation/EffectRowItem.h"
#include "presentation/EqualizerRowItem.h"
#include "presentation/HSliderItem.h"
#include "presentation/ModulationBackdropItem.h"
#include "presentation/ModulationCellItem.h"
#include "presentation/MorphPanelItem.h"
#include "presentation/MorphSliderItem.h"
#include "presentation/IconButtonItem.h"
#include "presentation/KnobItem.h"
#include "presentation/QtControlPointerItem.h"
#include "presentation/KeyboardItem.h"
#include "presentation/KeyboardScrollItem.h"
#include "presentation/TwoStateButtonItem.h"
#include "presentation/UnisonRowItem.h"

namespace {

void captureWindow(QQuickWindow* window, const QString& path) {
    const QImage image = window->grabWindow();
    const QFileInfo destination(path);
    if (image.isNull() || !QDir().mkpath(destination.absolutePath())
            || !image.save(destination.absoluteFilePath())) {
        qCritical() << "Could not capture native Cycle window to" << path;
        QCoreApplication::exit(2);
        return;
    }
    qInfo() << "Captured" << destination.absoluteFilePath() << image.size()
            << "at device scale" << window->devicePixelRatio();
    QCoreApplication::quit();
}

}

int main(int argc, char** argv) {
    // JUCE owns audio callbacks and effect timers; Qt owns the frontend event loop.
    juce::ScopedJuceInitialiser_GUI juceEvents;
    QGuiApplication application(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Cycle Native"));
    Q_INIT_RESOURCE(cycle_native_qml);
    Q_INIT_RESOURCE(column_surface_shaders);
    Q_INIT_RESOURCE(scalar_surface_shaders);
    qmlRegisterUncreatableType<CycleQt::ColumnSurfaceSource>("Cycle.Native", 1, 0, "ColumnSurfaceSource",
            QStringLiteral("Surface sources publish owning numeric products from the shared engine."));
    qmlRegisterType<CycleQt::ColumnSurfaceItem>("Cycle.Native", 1, 0, "ColumnSurfaceItem");
    qmlRegisterUncreatableType<CycleQt::Spectrum2DSource>("Cycle.Native", 1, 0, "Spectrum2DSource",
            QStringLiteral("Spectrum sources publish prepared numeric columns."));
    qmlRegisterType<CycleQt::Spectrum2DItem>("Cycle.Native", 1, 0, "Spectrum2DItem");
    qmlRegisterType<CycleQt::SpectrumDomainItem>("Cycle.Native", 1, 0, "SpectrumDomainItem");
    qmlRegisterType<CycleQt::OscillatorLayerControlsItem>("Cycle.Native", 1, 0, "OscillatorLayerControlsItem");
    qmlRegisterType<CycleQt::IndexedComboItem>("Cycle.Native", 1, 0, "IndexedComboItem");
    qmlRegisterType<CycleQt::SettingsChoiceInput>("Cycle.Native", 1, 0, "SettingsChoiceInput");
    qmlRegisterType<CycleQt::TickBoxItem>("Cycle.Native", 1, 0, "TickBoxItem");
    qmlRegisterType<CycleQt::SelectorItem>("Cycle.Native", 1, 0, "SelectorItem");
    qmlRegisterType<CycleQt::MeshSelectorItem>("Cycle.Native", 1, 0, "MeshSelectorItem");
    qmlRegisterType<CycleQt::MeshSaveItem>("Cycle.Native", 1, 0, "MeshSaveItem");
    qmlRegisterType<CycleQt::PopupMenuBackgroundItem>("Cycle.Native", 1, 0, "PopupMenuBackgroundItem");
    qmlRegisterType<CycleQt::PopupMenuRowItem>("Cycle.Native", 1, 0, "PopupMenuRowItem");
    qmlRegisterUncreatableType<CycleQt::ScalarSurfaceSource>("Cycle.Native", 1, 0, "ScalarSurfaceSource",
            QStringLiteral("Scalar surfaces publish owning height products."));
    qmlRegisterType<CycleQt::ScalarSurfaceItem>("Cycle.Native", 1, 0, "ScalarSurfaceItem");
    qmlRegisterUncreatableType<CycleQt::WaveformProcessedSource>("Cycle.Native", 1, 0, "WaveformProcessedSource",
            QStringLiteral("Processed waveforms publish owning selected Time cross-sections."));
    qmlRegisterType<CycleQt::WaveformProcessedItem>("Cycle.Native", 1, 0, "WaveformProcessedItem");
    qmlRegisterUncreatableType<CycleQt::GraphicProductsModel>("Cycle.Native", 1, 0, "GraphicProductsModel",
            QStringLiteral("Graphic products belong to the shared instrument."));
    qmlRegisterUncreatableType<CycleQt::NumericCurveSource>("Cycle.Native", 1, 0, "NumericCurveSource",
            QStringLiteral("Curve sources publish owning numeric products from the shared engine."));
    qmlRegisterUncreatableType<CycleQt::WaveshaperCurveModel>("Cycle.Native", 1, 0, "WaveshaperCurveModel",
            QStringLiteral("Transfer-curve models borrow the shared engine."));
    qmlRegisterUncreatableType<CycleQt::WaveshaperPanelModel>("Cycle.Native", 1, 0, "WaveshaperPanelModel",
            QStringLiteral("Waveshaper controls borrow the shared engine and history."));
    qmlRegisterUncreatableType<CycleQt::EnvelopeCurveModel>("Cycle.Native", 1, 0, "EnvelopeCurveModel",
            QStringLiteral("Envelope curves borrow the application's authored graphical services."));
    qmlRegisterType<CycleQt::EnvelopeControlsItem>("Cycle.Native", 1, 0, "EnvelopeControlsItem");
    qmlRegisterType<CycleQt::WaveshaperControlsItem>("Cycle.Native", 1, 0, "WaveshaperControlsItem");
    qmlRegisterUncreatableType<CycleQt::IrModellerPanelModel>("Cycle.Native", 1, 0, "IrModellerPanelModel",
            QStringLiteral("IR controls borrow the application's engine and history."));
    qmlRegisterUncreatableType<CycleQt::IrModellerCurveModel>("Cycle.Native", 1, 0, "IrModellerCurveModel",
            QStringLiteral("IR curves borrow the application's prepared products."));
    qmlRegisterUncreatableType<CycleQt::IrModellerPointEditorModel>("Cycle.Native", 1, 0, "IrModellerPointEditorModel",
            QStringLiteral("IR points borrow the application's authored editor."));
    qmlRegisterType<CycleQt::IrModellerControlsItem>("Cycle.Native", 1, 0, "IrModellerControlsItem");
    qmlRegisterType<CycleQt::IrModellerGraphicItem>("Cycle.Native", 1, 0, "IrModellerGraphicItem");
    qmlRegisterType<CycleQt::IrModellerPointInputItem>("Cycle.Native", 1, 0, "IrModellerPointInputItem");
    qmlRegisterType<CycleQt::PresetBrowserFrameItem>("Cycle.Native", 1, 0, "PresetBrowserFrameItem");
    qmlRegisterType<CycleQt::PresetBrowserHeaderItem>("Cycle.Native", 1, 0, "PresetBrowserHeaderItem");
    qmlRegisterType<CycleQt::PresetBrowserRowItem>("Cycle.Native", 1, 0, "PresetBrowserRowItem");
    qmlRegisterType<CycleQt::TabbedSelectorItem>("Cycle.Native", 1, 0, "TabbedSelectorItem");
    qmlRegisterType<CycleQt::WorkspaceChromeItem>("Cycle.Native", 1, 0, "WorkspaceChromeItem");
    qmlRegisterType<CycleQt::WorkspaceSplitterItem>("Cycle.Native", 1, 0, "WorkspaceSplitterItem");
    qmlRegisterUncreatableType<CycleQt::PresetViewModel>("Cycle.Native", 1, 0, "PresetViewModel",
            QStringLiteral("Preset models borrow the application's shared session."));
    qmlRegisterUncreatableType<CycleQt::ConsoleModel>("Cycle.Native", 1, 0, "ConsoleModel",
            QStringLiteral("Console models borrow the application's shared session."));
    qmlRegisterType<CycleQt::ConsoleItem>("Cycle.Native", 1, 0, "ConsoleItem");
    qmlRegisterUncreatableType<CycleQt::ModulationPanelModel>("Cycle.Native", 1, 0, "ModulationPanelModel",
            QStringLiteral("Modulation models borrow the application's shared engine and session."));
    qmlRegisterType<CycleQt::ModulationBackdropItem>("Cycle.Native", 1, 0, "ModulationBackdropItem");
    qmlRegisterType<CycleQt::ModulationCellItem>("Cycle.Native", 1, 0, "ModulationCellItem");
    qmlRegisterType<CycleQt::WaveformItem>("Cycle.Native", 1, 0, "WaveformItem");
    qmlRegisterType<CycleQt::WaveformViewportModel>("Cycle.Native", 1, 0, "WaveformViewportModel");
    qmlRegisterType<CycleQt::WaveformBackgroundItem>("Cycle.Native", 1, 0, "WaveformBackgroundItem");
    qmlRegisterType<CycleQt::GuideBackgroundItem>("Cycle.Native", 1, 0, "GuideBackgroundItem");
    qmlRegisterUncreatableType<CycleQt::PointOverlaySource>("Cycle.Native", 1, 0, "PointOverlaySource", "Owned by the editor");
    qmlRegisterType<CycleQt::DepthLineItem>("Cycle.Native", 1, 0, "DepthLineItem");
    qmlRegisterType<CycleQt::SurfaceOverlayItem>("Cycle.Native", 1, 0, "SurfaceOverlayItem");
    qmlRegisterType<CycleQt::CurveGuideTagItem>("Cycle.Native", 1, 0, "CurveGuideTagItem");
    qmlRegisterUncreatableType<CycleQt::SurfaceOverlaySource>("Cycle.Native", 1, 0, "SurfaceOverlaySource", "Owned by the surface");
    qmlRegisterUncreatableType<CycleQt::DepthLineSource>("Cycle.Native", 1, 0, "DepthLineSource", "Owned by the authored Time producer");
    qmlRegisterType<CycleQt::TimePointInputItem>("Cycle.Native", 1, 0, "TimePointInputItem");
    qmlRegisterType<CycleQt::SurfacePointInputItem>("Cycle.Native", 1, 0, "SurfacePointInputItem");
    qmlRegisterType<CycleQt::EnvelopeSurfacePointInputItem>("Cycle.Native", 1, 0, "EnvelopeSurfacePointInputItem");
    qmlRegisterType<CycleQt::EnvelopePointInputItem>("Cycle.Native", 1, 0, "EnvelopePointInputItem");
    qmlRegisterType<CycleQt::SpectrumPointInputItem>("Cycle.Native", 1, 0, "SpectrumPointInputItem");
    qmlRegisterUncreatableType<CycleQt::SpectrumOverlayModel>("Cycle.Native", 1, 0, "SpectrumOverlayModel",
            QStringLiteral("Spectrum selection belongs to the session."));
    qmlRegisterUncreatableType<CycleQt::EnvelopePointSelectionModel>("Cycle.Native", 1, 0, "EnvelopePointSelectionModel",
            QStringLiteral("Envelope selection belongs to the session."));
    qmlRegisterUncreatableType<CycleQt::TimePointEditorModel>("Cycle.Native", 1, 0, "TimePointEditorModel", "Owned by the session");
    qmlRegisterUncreatableType<CycleQt::GuidePointEditorModel>("Cycle.Native", 1, 0, "GuidePointEditorModel", "Owned by the session");
    qmlRegisterUncreatableType<CycleQt::WaveshaperPointEditorModel>("Cycle.Native", 1, 0, "WaveshaperPointEditorModel",
            "Owned by the session");
    qmlRegisterType<CycleQt::PointOverlayItem>("Cycle.Native", 1, 0, "PointOverlayItem");
    qmlRegisterType<CycleQt::SelectionOverlayItem>("Cycle.Native", 1, 0, "SelectionOverlayItem");
    qmlRegisterType<CycleQt::GuidePointInputItem>("Cycle.Native", 1, 0, "GuidePointInputItem");
    qmlRegisterType<CycleQt::WaveshaperPointInputItem>("Cycle.Native", 1, 0, "WaveshaperPointInputItem");
    qmlRegisterType<CycleQt::GuideControlsItem>("Cycle.Native", 1, 0, "GuideControlsItem");
    qmlRegisterType<CycleQt::VertexPropertiesItem>("Cycle.Native", 1, 0, "VertexPropertiesItem");
    qmlRegisterType<CycleQt::ViewportScrollbarItem>("Cycle.Native", 1, 0, "ViewportScrollbarItem");
    qmlRegisterType<CycleQt::CycleLayoutItem>("Cycle.Native", 1, 0, "CycleLayoutItem");
    qmlRegisterUncreatableType<CycleQt::LayoutDocumentModel>("Cycle.Native", 1, 0, "LayoutDocumentModel",
            QStringLiteral("Layout documents belong to the instrument."));
    qmlRegisterType<CycleQt::PresetToolbarItem>("Cycle.Native", 1, 0, "PresetToolbarItem");
    qmlRegisterType<CycleQt::ToolToolbarItem>("Cycle.Native", 1, 0, "ToolToolbarItem");
    qmlRegisterType<CycleQt::TransportToolbarItem>("Cycle.Native", 1, 0, "TransportToolbarItem");
    qmlRegisterType<CycleQt::PlaybackItem>("Cycle.Native", 1, 0, "PlaybackItem");
    qmlRegisterType<CycleQt::EnvelopePlaybackItem>("Cycle.Native", 1, 0, "EnvelopePlaybackItem");
    qmlRegisterType<CycleQt::PulloutBoxItem>("Cycle.Native", 1, 0, "PulloutBoxItem");
    qmlRegisterType<CycleQt::PresetFileChooserItem>("Cycle.Native", 1, 0, "PresetFileChooserItem");
    qmlRegisterType<CycleQt::TextButtonItem>("Cycle.Native", 1, 0, "TextButtonItem");
    qmlRegisterType<CycleQt::FileBrowserUpItem>("Cycle.Native", 1, 0, "FileBrowserUpItem");
    qmlRegisterType<CycleQt::CornerResizeItem>("Cycle.Native", 1, 0, "CornerResizeItem");
    qmlRegisterType<CycleQt::FileBrowserRowItem>("Cycle.Native", 1, 0, "FileBrowserRowItem");
    qmlRegisterType<CycleQt::TextEditorFrameItem>("Cycle.Native", 1, 0, "TextEditorFrameItem");
    qmlRegisterType<CycleQt::MorphPanelItem>("Cycle.Native", 1, 0, "MorphPanelItem");
    qmlRegisterType<CycleQt::MorphSliderItem>("Cycle.Native", 1, 0, "MorphSliderItem");
    qmlRegisterType<CycleQt::CubeDisplayItem>("Cycle.Native", 1, 0, "CubeDisplayItem");
    qmlRegisterType<CycleQt::HSliderItem>("Cycle.Native", 1, 0, "HSliderItem");
    qmlRegisterType<CycleQt::IconButtonItem>("Cycle.Native", 1, 0, "IconButtonItem");
    qmlRegisterType<CycleQt::KnobItem>("Cycle.Native", 1, 0, "KnobItem");
    qmlRegisterType<CycleQt::QtControlPointerItem>("Cycle.Native", 1, 0, "QtControlPointerItem");
    qmlRegisterType<CycleQt::WorkspaceShortcutInput>("Cycle.Native", 1, 0, "WorkspaceShortcutInput");
    qmlRegisterType<CycleQt::EffectRowItem>("Cycle.Native", 1, 0, "EffectRowItem");
    qmlRegisterType<CycleQt::EqualizerRowItem>("Cycle.Native", 1, 0, "EqualizerRowItem");
    qmlRegisterType<CycleQt::UnisonRowItem>("Cycle.Native", 1, 0, "UnisonRowItem");
    qmlRegisterType<CycleQt::KeyboardItem>("Cycle.Native", 1, 0, "KeyboardItem");
    qmlRegisterType<CycleQt::KeyboardScrollItem>("Cycle.Native", 1, 0, "KeyboardScrollItem");
    qmlRegisterUncreatableType<CycleQt::KeyboardPanelModel>("Cycle.Native", 1, 0, "KeyboardPanelModel",
            QStringLiteral("Keyboard models borrow the application's MIDI owner."));
    qmlRegisterUncreatableType<CycleQt::PlaybackModel>("Cycle.Native", 1, 0, "PlaybackModel",
            QStringLiteral("Playback models borrow the instrument transport services."));
    qmlRegisterUncreatableType<CycleQt::TransportMenuModel>("Cycle.Native", 1, 0, "TransportMenuModel",
            QStringLiteral("Transport menus route commands to the application's existing owners."));
    qmlRegisterUncreatableType<CycleQt::FileMenuModel>("Cycle.Native", 1, 0, "FileMenuModel",
            QStringLiteral("File menus route commands to the application's existing file owners."));
    qmlRegisterUncreatableType<CycleQt::EditMenuModel>("Cycle.Native", 1, 0, "EditMenuModel",
            QStringLiteral("Edit menus route commands to the application's existing history owner."));
    qmlRegisterUncreatableType<CycleQt::AudioMenuModel>("Cycle.Native", 1, 0, "AudioMenuModel",
            QStringLiteral("Audio menus project the preset's original audio options."));
    qmlRegisterUncreatableType<CycleQt::QualitySettingsModel>("Cycle.Native", 1, 0, "QualitySettingsModel",
            QStringLiteral("Quality settings use the original preset quality owner."));
    qmlRegisterUncreatableType<CycleQt::TimeSurfaceColourMenuModel>("Cycle.Native", 1, 0, "TimeSurfaceColourMenuModel",
            QStringLiteral("Colour menus project the preset's original surface styles."));
    qmlRegisterUncreatableType<CycleQt::ViewDisplayOptionsModel>("Cycle.Native", 1, 0, "ViewDisplayOptionsModel",
            QStringLiteral("Display menus use the original global settings owner."));
    qmlRegisterType<CycleQt::TwoStateButtonItem>("Cycle.Native", 1, 0, "TwoStateButtonItem");

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Cycle v1 with its native Qt Quick frontend."));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("preset"), QStringLiteral("Cycle .cyc file to open."),
                                 QStringLiteral("[preset]"));
    parser.addOption({ QStringLiteral("capture"), QStringLiteral("Capture the window after one second and exit."),
                       QStringLiteral("path") });
    parser.addOption({ QStringLiteral("quit-after"), QStringLiteral("Exit after a bounded number of milliseconds."),
                       QStringLiteral("ms") });
    parser.process(application);

    bool validDuration = true;
    const int quitAfter = parser.isSet(QStringLiteral("quit-after"))
            ? parser.value(QStringLiteral("quit-after")).toInt(&validDuration) : 0;
    if (parser.positionalArguments().size() > 1
            || (parser.isSet(QStringLiteral("quit-after")) && (!validDuration || quitAfter <= 0))
            || (parser.isSet(QStringLiteral("capture")) && quitAfter > 0 && quitAfter <= 1000)) {
        qCritical() << "Supply at most one preset and a positive --quit-after; allow more than 1000 ms for capture.";
        return 2;
    }

    const QDir presets(QStringLiteral(CYCLE_PRESET_DIR));
    const QString preset = parser.positionalArguments().isEmpty()
            ? presets.filePath(QStringLiteral("SimpleBass.cyc")) : parser.positionalArguments().first();
    CycleEngineBootstrap instrument;
    instrument.initialiseCold(1);
    instrument.constructVisualDsp();
    instrument.constructGraphicRasterizers();
    instrument.initialiseGraphicServices();
    CycleQt::PresetSession session(instrument);
    CycleQt::LayoutDocumentModel layoutDocument(instrument.layoutDocument());
    CycleQt::PresetFileModel presetFiles(instrument, session);
    CycleQt::GraphicProductsModel products(instrument, session);
    CycleQt::PresetOpenController presetOpen(session,
            [files = QPointer<CycleQt::PresetFileModel>(&presetFiles)](const auto& context, auto completion) {
        return files && files->requestSave(context, std::move(completion));
    });
    CycleQt::PresetBrowserModel presetBrowser(instrument, presetOpen);
    CycleQt::FileMenuModel fileMenu(session, presetOpen, presetFiles);
    CycleQt::ConsoleModel console(instrument, session);
    CycleQt::Waveform2DModel authoredTime(instrument, session, products);
    CycleQt::TimePointEditorModel timePoints(session, authoredTime, products);
    CycleQt::TimeDepthLineModel timeDepth(instrument, session, authoredTime, products);
    CycleQt::SurfaceOverlayModel waveformOverlay(instrument, session, authoredTime, products);
    CycleQt::PresetViewModel model(session, authoredTime);
    CycleQt::EditMenuModel editMenu(model);
    CycleQt::AudioMenuModel audioMenu(instrument, session);
    CycleQt::AboutModel about(instrument);
    CycleQt::JuceEventPump jucePump;
    CycleQt::AudioSettingsModel audioSettings(instrument);
    CycleQt::QualitySettingsModel qualitySettings(instrument, session);
    CycleQt::VisualSettingsModel visualSettings(instrument);
    CycleQt::TimeSurfaceColourMenuModel viewMenu(instrument, session);
    CycleQt::ViewDisplayOptionsModel viewDisplayOptions(instrument, session);
    CycleQt::ModulationPanelModel modulation(instrument, session);
    CycleQt::MorphPanelModel morph(instrument, session);
    CycleQt::OscillatorPanelModel oscillator(instrument, session);
    CycleQt::DelayPanelModel delay(instrument, session);
    CycleQt::ReverbPanelModel reverb(instrument, session);
    CycleQt::EqualizerPanelModel equalizer(instrument, session);
    CycleQt::UnisonPanelModel unison(instrument, session);
    CycleQt::KeyboardPanelModel keyboard(instrument);
    CycleQt::PlaybackModel playback(instrument, session, keyboard, products);
    CycleQt::TransportMenuModel transportMenu(playback, presetBrowser);
    CycleQt::EnvelopeCurveModel envelope(instrument, session, products);
    CycleQt::EnvelopeSurfaceModel envelopeSurface(instrument, session, products);
    CycleQt::EnvelopeSurfaceOverlayModel envelopeSurfaceOverlay(instrument, session, envelopeSurface, products);
    CycleQt::EnvelopePointSelectionModel envelopePoints(session, envelope);
    CycleQt::EnvelopeDepthLineModel envelopeDepth(instrument.repository(), session, envelope);
    CycleQt::EnvelopePanelModel envelopeControls(instrument, session);
    CycleQt::GuideCurveModel guide(instrument, session, products);
    CycleQt::GuidePointEditorModel guidePoints(session, guide);
    CycleQt::VertexPropertiesModel vertexProperties(session);
    CycleQt::VertexGuideModel vertexGuides(session);
    CycleQt::SpectrogramModel spectrogram(instrument, session, products);
    CycleQt::Spectrum2DModel spectrum(instrument, session, products);
    CycleQt::SpectrumOverlayModel spectrumOverlay(instrument, session, spectrum, products);
    CycleQt::SurfaceOverlayModel spectrogramOverlay(instrument, session, spectrum, products);
    CycleQt::SpectrumDomainModel spectrumDomain(instrument, session);
    CycleQt::OscillatorLayerControlsModel timeLayers(instrument, session, CycleQt::OscillatorLayerControlsModel::Domain::Time);
    CycleQt::OscillatorLayerControlsModel spectrumLayers(instrument, session, CycleQt::OscillatorLayerControlsModel::Domain::Spectrum);
    CycleQt::SourceLayerParametersModel timeParameters(instrument, session, CycleQt::SourceLayerParametersModel::Domain::Time);
    CycleQt::SourceLayerParametersModel spectrumParameters(instrument, session, CycleQt::SourceLayerParametersModel::Domain::Spectrum);
    CycleQt::SourceMeshChooserModel timeChooser(instrument, session, CycleQt::SourceMeshChooserModel::Domain::Time);
    CycleQt::SourceMeshChooserModel spectrumChooser(instrument, session, CycleQt::SourceMeshChooserModel::Domain::Spectrum);
    CycleQt::GuideMeshChooserModel guideChooser(instrument, session);
    CycleQt::EnvelopeMeshChooserModel envelopeChooser(instrument, session);
    CycleQt::WaveshaperMeshChooserModel waveshaperChooser(instrument, session);
    CycleQt::IrModellerMeshChooserModel irModellerChooser(instrument, session);
    CycleQt::LayerSelectorModel timeSelector(instrument, session, CycleQt::LayerSelectorModel::Domain::Time);
    CycleQt::LayerSelectorModel spectrumSelector(instrument, session, CycleQt::LayerSelectorModel::Domain::Spectrum);
    CycleQt::LayerSelectorModel envelopeSelector(instrument, session, envelopeControls);
    CycleQt::LayerSelectorModel guideSelector(instrument, session, guide);
    CycleQt::WaveformSurfaceModel waveformSurface(instrument, session, products);
    CycleQt::WaveformProcessedModel waveformProcessed(instrument, session, products);
    CycleQt::WaveshaperPanelModel waveshaper(instrument, session);
    CycleQt::WaveshaperCurveModel waveshaperCurve(instrument, session);
    CycleQt::WaveshaperPointEditorModel waveshaperPoints(session, waveshaperCurve);
    CycleQt::IrModellerPanelModel irModeller(instrument, session);
    CycleQt::IrModellerCurveModel irModellerCurve(instrument, session);
    irModellerCurve.bindProducts(products);
    CycleQt::IrModellerPointEditorModel irModellerPoints(instrument, session, irModellerCurve);
    irModellerPoints.bindProducts(products);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("nativePresetOpenController"), &presetOpen);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeFileMenuModel"), &fileMenu);
    engine.rootContext()->setContextProperty(QStringLiteral("nativePresetBrowserModel"), &presetBrowser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeConsoleModel"), &console);
    engine.rootContext()->setContextProperty(QStringLiteral("nativePresetModel"), &model);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEditMenuModel"), &editMenu);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeAudioMenuModel"), &audioMenu);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeAboutModel"), &about);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeAudioSettingsModel"), &audioSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeQualitySettingsModel"), &qualitySettings);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeVisualSettingsModel"), &visualSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeViewMenuModel"), &viewMenu);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeViewDisplayOptionsModel"), &viewDisplayOptions);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeLayoutDocumentModel"), &layoutDocument);
    engine.rootContext()->setContextProperty(QStringLiteral("nativePresetFileModel"), &presetFiles);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeModulationModel"), &modulation);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeMorphModel"), &morph);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeOscillatorModel"), &oscillator);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeDelayModel"), &delay);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeReverbModel"), &reverb);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEqualizerModel"), &equalizer);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeUnisonModel"), &unison);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeKeyboardModel"), &keyboard);
    engine.rootContext()->setContextProperty(QStringLiteral("nativePlaybackModel"), &playback);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTransportMenuModel"), &transportMenu);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeCurveModel"), &envelope);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeSurfaceModel"), &envelopeSurface);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeSurfaceOverlayModel"), &envelopeSurfaceOverlay);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopePointSelectionModel"), &envelopePoints);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeDepthLineModel"), &envelopeDepth);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeModel"), &envelopeControls);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeGuideCurveModel"), &guide);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeGuidePointEditorModel"), &guidePoints);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveshaperPointEditorModel"), &waveshaperPoints);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeVertexPropertiesModel"), &vertexProperties);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeVertexGuideModel"), &vertexGuides);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTimePointEditorModel"), &timePoints);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTimeDepthLineModel"), &timeDepth);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveformSurfaceOverlayModel"), &waveformOverlay);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrogramOverlayModel"), &spectrogramOverlay);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrogramModel"), &spectrogram);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeGraphicProducts"), &products);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrum2DModel"), &spectrum);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrumOverlayModel"), &spectrumOverlay);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrumDomainModel"), &spectrumDomain);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTimeLayerControlsModel"), &timeLayers);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrumLayerControlsModel"), &spectrumLayers);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTimeLayerParametersModel"), &timeParameters);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrumLayerParametersModel"), &spectrumParameters);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTimeMeshChooserModel"), &timeChooser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrumMeshChooserModel"), &spectrumChooser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeGuideMeshChooserModel"), &guideChooser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeMeshChooserModel"), &envelopeChooser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveshaperMeshChooserModel"), &waveshaperChooser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeTimeLayerSelectorModel"), &timeSelector);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeSpectrumLayerSelectorModel"), &spectrumSelector);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeEnvelopeLayerSelectorModel"), &envelopeSelector);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeGuideLayerSelectorModel"), &guideSelector);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveformSurfaceModel"), &waveformSurface);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveformProcessedModel"), &waveformProcessed);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveshaperModel"), &waveshaper);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeWaveshaperCurveModel"), &waveshaperCurve);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeIrModellerModel"), &irModeller);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeIrModellerMeshChooserModel"), &irModellerChooser);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeIrModellerCurveModel"), &irModellerCurve);
    engine.rootContext()->setContextProperty(QStringLiteral("nativeIrModellerPointEditorModel"), &irModellerPoints);
    engine.rootContext()->setContextProperty(QStringLiteral("nativePresetDir"),
                                            QUrl::fromLocalFile(presets.absolutePath() + QLatin1Char('/')));
    engine.rootContext()->setContextProperty(QStringLiteral("initialPreset"),
                                            QUrl::fromLocalFile(QFileInfo(preset).absoluteFilePath()));
    engine.load(QUrl(QStringLiteral("qrc:/cycle-native/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Could not load the native Cycle QML scene.";
        return 1;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (window == nullptr) {
        qCritical() << "Native Cycle scene has no window.";
        return 1;
    }

    QObject::connect(&application, &QCoreApplication::aboutToQuit, &application, [&] {
        jucePump.stop();
        audioSettings.retire();
        keyboard.cancelPointers();
        instrument.quiesce();
    });
    bool outputRequested = false;
    const auto startAcceptedOutput = [&] {
        if (outputRequested || presetFiles.currentFile().isEmpty()) {
            return;
        }
        outputRequested = true;
        audioSettings.observeManager();
        const auto output = instrument.audioPlayback().startOutput();
        if (output.running) {
            qInfo() << "Audio output started";
        } else {
            console.write(juce::String("Audio output: ") + output.error, IConsole::CriticalPriority);
            qWarning().noquote() << QString::fromUtf8(output.error.toRawUTF8());
        }
    };
    const auto audioStart = QObject::connect(&presetFiles, &CycleQt::PresetFileModel::stateChanged,
                                            &application, startAcceptedOutput);
    startAcceptedOutput();

    if (parser.isSet(QStringLiteral("capture"))) {
        const QString path = parser.value(QStringLiteral("capture"));
        QTimer::singleShot(1000, window, [window, path]() { captureWindow(window, path); });
    }
    if (quitAfter > 0) {
        QTimer::singleShot(quitAfter, &application, &QCoreApplication::quit);
    }
    const int result = application.exec();
    QObject::disconnect(audioStart);
    return result;
}
