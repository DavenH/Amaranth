#pragma once

#include <JuceHeader.h>
#include <optional>

#include "App/WorkspaceAudioEngine.h"
#include "UI/NodeCanvas.h"
#include "UI/ComparisonDock.h"
#include "UI/ReferenceAssetBrowser.h"
#include "UI/ReferenceTrayBar.h"
#include "UI/PerformanceKeyboard.h"
#include "UI/PresetStepper.h"
#include "Graph/PatternLibrary.h"
#include "Reference/ReferenceLibrary.h"

namespace CycleV2 {

using namespace juce;
class SpyMovieExportWindow;
class StandaloneAudioEngine;

class NodeWorkspace :
        public Component
    ,   private Timer
    ,   public juce::DragAndDropContainer {
public:
    explicit NodeWorkspace(StandaloneAudioEngine& audioEngine);
    NodeWorkspace(WorkspaceAudioEngine& audioEngine, GraphDocument& document);
    ~NodeWorkspace() override;

    bool saveGraphToFile(const File& file);
    bool loadGraphFromFile(const File& file);
    bool capturePresetPreviewForAutomation(
            PresetPreviewView view,
            PresetPreviewImage& image,
            String& errorMessage) const;
    bool savePresetPreviewForAutomation(
            PresetPreviewImage image,
            const File& destination,
            String& errorMessage);
    bool isGraphDirty() const { return canvas.isGraphDirty(); }
    const File& graphFile() const { return canvas.graphFile(); }
    ProbeRefreshMode probeRefreshMode() const { return canvas.probeRefreshMode(); }
    void setProbeRefreshMode(ProbeRefreshMode mode) { canvas.setProbeRefreshMode(mode); }
    void showSurfaceAppearance();
    void showMovieExport();
    bool selectSurfaceAppearanceStyle(const juce::String& section, const juce::String& styleId);
    bool isSurfaceAppearanceOpen() const;
    WaveformColourStyles::Style waveformColourStyle() const { return canvas.waveformColourStyle(); }
    void setWaveformColourStyle(WaveformColourStyles::Style style) {
        canvas.setWaveformColourStyle(style);
        comparisonDock.repaint();
    }
    ScalarSurfaceTimeStyle timeSurfaceStyle() const { return canvas.timeSurfaceStyle(); }
    void setTimeSurfaceStyle(ScalarSurfaceTimeStyle style) {
        canvas.setTimeSurfaceStyle(style);
    }
    std::optional<ScalarSurfaceTimeStyle> bipolarSpectralSurfaceStyle() const {
        return canvas.bipolarSpectralSurfaceStyle();
    }
    void setBipolarSpectralSurfaceStyle(std::optional<ScalarSurfaceTimeStyle> style) {
        canvas.setBipolarSpectralSurfaceStyle(style);
    }
    void setGraphDocumentStateChangedCallback(std::function<void()> callback) {
        canvas.setGraphDocumentStateChangedCallback(std::move(callback));
    }
    void configureBrowser(std::function<void(bool)> browseCallback);
    void configurePresets(std::vector<File> directories, std::function<void(const File&)> open, String hostName = {}) {
        presetStepper.configure(std::move(directories), std::move(open), std::move(hostName));
    }
    void attachBrowser(class PresetBrowserPage& page, bool samples);
    bool keyPressed(const KeyPress& key) override;
    void syncSavedPresetPack(const String& pack) { canvas.syncSavedPresetPack(pack); }
    void setCurrentPresetTitle(const String& title) { canvas.setCurrentPresetTitle(title); }
    void setCurrentPresetTags(StringArray tags);
    bool patternAuditionSelected() const { return keyboard.patternSelected(); }
    void selectAuditionMode(bool pattern) { keyboard.selectAuditionMode(pattern); }
    void configurePatternLibrary(File factoryDirectory, File userDirectory);
    var exportAutomationState() const;
    String exportGraphJson() const;
    NodeCanvas& getCanvas() { return canvas; }
    PerformanceKeyboardPanel& performanceKeyboardForAutomation() { return keyboard; }
    bool openNodeEditorForAutomation(const String& nodeId);
    bool pinComparisonSpyForAutomation(const String& probeId);
    bool openWaveReference(const String& referenceId);
    bool selectReferenceForAutomation(const String& referenceId) { return openWaveReference(referenceId); }
    bool importReferenceForAutomation(const File& file, String& error);
    var inspectReferencesForAutomation() const;
    var exportReferenceAnalysisForAutomation(bool includeGrid) const;
    bool openReferencePitchEditorForAutomation(const String& referenceId) {
        return comparisonDock.openPitchEditorForAutomation(referenceId);
    }
    void importWaveReference() { comparisonDock.importReference(); }
    bool canShowComparisonShelf() const { return true; }
    bool isComparisonShelfVisible() const { return comparisonDockVisible; }
    void toggleComparisonShelf();
    bool addNodeForAutomation(const String& kind, Point<float> position, String& nodeId);
    bool moveNodeForAutomation(const String& nodeId, Point<float> position);
    bool connectPortsForAutomation(
            const String& sourceNodeId,
            const String& sourcePortId,
            const String& destNodeId,
            const String& destPortId);
    bool deleteNodeForAutomation(const String& nodeId);
    bool deleteEdgeForAutomation(int edgeIndex);
    bool deleteGuideCurveForAutomation(const String& guideId);
    bool loadGuideHeatmapForAutomation(const String& guideId, const File& file);
    bool clearGuideHeatmapForAutomation(const String& guideId);
    bool undoForAutomation();
    bool redoForAutomation();
    GraphEditResult applyNodeEditsForAutomation(const NodeAuthoringEdits& edits);
    juce::var guideCurveCommandForAutomation(const juce::var& command);
    juce::var shapeCommandForAutomation(const juce::var& command);
    uint64_t documentRevisionForAutomation() const { return canvas.documentRevisionForAutomation(); }
    bool setPresetSequenceForAutomation(PresetMidiSequence sequence);
    bool setGuideParameterForAutomation(
            const String& guideId,
            const String& parameterId,
            const String& value);
    bool setNodeParameterForAutomation(
            const String& nodeId,
            const String& parameterId,
            const String& label,
            const String& value);
    bool setMorphSliderForAutomation(const String& nodeId, const String& axis, float value);
    bool setPrimaryAxisForAutomation(const String& nodeId, const String& axis);
    bool toggleLinkForAutomation(const String& nodeId, const String& axis);
    bool selectVertexForAutomation(const String& nodeId, int vertexIndex);
    bool setVertexParameterForAutomation(const String& nodeId, const String& parameterId, float value);
    bool getNodeParameterForAutomation(const String& nodeId, const String& parameterId, String& value) const;
    var inspectNodeControlsForAutomation(const String& nodeId) const;
    bool setExplanationForAutomation(const ExplanationTarget& target, const String& text);
    var inspectExplanationForAutomation(const ExplanationTarget& target) const;
    bool openExplanationEditorForAutomation(const ExplanationTarget& target);
    bool setGroupInformationCardForAutomation(const String& groupId, std::optional<Point<float>> offset);
    bool setGroupInformationCardVisibleForAutomation(const String& groupId, bool visible);
    var inspectPointerTargetsForAutomation() const;
    var inspectOpenGLDiagnosticsForAutomation() const;
    var inspectCanvasPerformanceForAutomation() const;
    void resetCanvasPerformanceForAutomation();
    var inspectAudioPerformanceForAutomation() const;
    void resetAudioPerformanceForAutomation();
    void requestCanvasOpenGLFrameForAutomation();
    void recreateCanvasOpenGLContextForAutomation();
    var captureAudioForAutomation(size_t frameCount) const;
    bool copyAudioPlanForAutomation(GraphExecutionPlan& plan, uint64_t& revision) const;
    var performanceStateForAutomation() const;
    bool setPreviewControllerForAutomation(int controller, int value, String& error);
    var inspectPreviewControllersForAutomation() const;
    bool performancePointerDownForAutomation(int noteNumber, float velocity);
    bool performancePointerDragForAutomation(int noteNumber, float velocity);
    bool performancePointerUpForAutomation();
    bool performanceSelectPreviewNoteForAutomation(int noteNumber);
    bool performanceSetModWheelForAutomation(int value);
    bool performanceBeginModWheelGestureForAutomation(int value);
    bool performanceUpdateModWheelGestureForAutomation(int value);
    bool performanceEndModWheelGestureForAutomation();
    bool togglePreviewPlayback();
    bool togglePreviewPlaybackForAutomation();
    bool enqueueMidiForAutomation(const juce::MidiMessage& message);
    WorkspaceAudioEngine::LiveCapture captureLiveAudioForAutomation(int durationMs);

    void resized() override;

private:
    NodeWorkspace(WorkspaceAudioEngine& engine, StandaloneAudioEngine* standalone, GraphDocument* document);
    std::optional<PresetMidiSequence> resolvedPresetSequence() const;
    void refreshAuditionPattern();
    void timerCallback() override;
    bool publishAudioPlan(
            const WorkspaceAudioEngine::Status& status,
            bool forcePublication);
    void layoutCanvasOverlays();
    void layoutPerformanceKeyboard();
    void setComparisonShelfVisible(bool visible);
    void revealComparisonShelf();
    void updateOutputMeter(const WorkspaceAudioEngine::Status& status);
    var outputMeterStateForAutomation() const;

    juce::Component::SafePointer<juce::DialogWindow> surfaceAppearanceWindow;
    std::unique_ptr<SpyMovieExportWindow> movieExportWindow;

    WorkspaceAudioEngine& audioEngine;
    StandaloneAudioEngine* standalone;
    NodeCanvas canvas;
    ReferenceLibrary referenceLibrary;
    ComparisonDock comparisonDock;
    ReferenceAssetBrowser referenceAssets;
    ReferenceTrayBar referenceTrayBar;
    int comparisonDockHeight { 254 };
    bool comparisonDockVisible {};
    MidiKeyboardState keyboardState;
    PerformanceKeyboardPanel keyboard;
    PresetStepper presetStepper;
    std::unique_ptr<PatternLibrary> patternLibrary;
    bool performanceOccludedByExpandedEditor {};
    uint64_t publishedPlanRevision {};
    uint64_t publishedDevicePreparationRevision {};
    uint64_t audioPlanCopyCount {};
    bool previousDeviceReady {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NodeWorkspace)
};

}
