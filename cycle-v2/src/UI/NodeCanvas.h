#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>
#include <memory>
#include <optional>

#include <App/Settings.h>

#include "Graph/GraphEditTypes.h"
#include "Graph/GraphCommandDispatcher.h"
#include "Graph/GraphDocument.h"
#include "Graph/NodeGraph.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentMenu.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentTarget.h"
#include "Nodes/Trimesh/Editor/TrimeshWidget.h"
#include "Runtime/GraphPresentationModel.h"
#include "Runtime/PresentationRefreshPolicy.h"
#include "UI/CanvasPerformanceMetrics.h"
#include "UI/WaveformColourStyles.h"
#include "UI/ExplanationEditor.h"
#include "UI/NodeCanvasAutomationController.h"
#include "UI/NodeCanvasAuthoring.h"
#include "UI/NodeCanvasEditorCoordinator.h"
#include "UI/NodeCanvasGuideEditorCoordinator.h"
#include "UI/NodeCanvasPresentation.h"
#include "UI/NodeCanvasQueryModel.h"
#include "UI/NodeCableRenderer.h"
#include "UI/NodeCanvasGlRenderer.h"
#include "UI/NodeCanvasHitRouter.h"
#include "UI/InlinePresetBrowser.h"
#include "UI/NodeCanvasInteraction.h"
#include "UI/NodeCanvasScene.h"
#include "UI/NodeCanvasViewport.h"
#include "UI/NodeEditorHost.h"
#include "UI/NodePalette.h"
#include "UI/NodePreviewRenderer.h"
#include "UI/NodePreviewResources.h"
#include "UI/RenderInvalidationAccumulator.h"
#include "UI/WorkspaceDockInteractionController.h"

namespace CycleV2 {

enum class TransformMode;
class SignalProbeDetailPanel;
struct SpyFrameRequest;
struct SpyFrameResult;

struct ComparisonSpyOption {
    String id;
    String label;
    bool spectral {};
};

class NodeCanvas :
        public Component
    ,   private OpenGLRenderer
    ,   private Timer
    ,   private NodeEditorPresentation
    ,   private NodeEditorResources
    ,   private CurveExpandedEditorDelegate
    ,   private RenderInvalidationTarget {
public:
    explicit NodeCanvas(GraphDocument* sharedDocument = nullptr);
    const GraphPresentationSnapshot* performanceWaveformSource() const;
    const String& playbackCursorNodeId() { return editorCoordinator.host().nodeId(); }
    void setPlaybackCursors(const PlaybackCursorFrame& frame) {
        editorCoordinator.host().setPlaybackCursors(frame);
    }
    ~NodeCanvas() override;

    bool saveGraphToFile(const File& file);
    bool setExplanation(const ExplanationTarget& target, const String& text);
    var inspectExplanation(const ExplanationTarget& target) const;
    bool openExplanationEditor(const ExplanationTarget& target);
    bool setGroupInformationCard(const String& groupId, std::optional<Point<float>> offset);
    bool setGroupInformationCardVisible(const String& groupId, bool visible);
    const Node* explanationNodeAt(Point<float> position) const;
    const NodeGroup* explanationGroupAt(Point<float> position) const;
    bool loadGraphFromFile(const File& file);
    void presetLoadWorkspaceStageCompleted(
            CanvasPerformanceMetrics::PresetLoadWorkspaceStage stage);
    bool capturePresetPreviewForAutomation(
            PresetPreviewView view,
            PresetPreviewImage& image,
            String& errorMessage) const;
    bool savePresetPreviewForAutomation(
            PresetPreviewImage image,
            const File& destination,
            String& errorMessage);
    String movieExportSnapshot() const { return document.toJson(); }
    bool isGraphDirty() const { return document.isDirty(); }
    const File& graphFile() const { return document.file(); }
    WaveformColourStyles::Style waveformColourStyle() const;
    void setWaveformColourStyle(WaveformColourStyles::Style style);
    ScalarSurfaceTimeStyle timeSurfaceStyle() const;
    void setTimeSurfaceStyle(ScalarSurfaceTimeStyle style);
    std::optional<ScalarSurfaceTimeStyle> bipolarSpectralSurfaceStyle() const;
    void setBipolarSpectralSurfaceStyle(std::optional<ScalarSurfaceTimeStyle> style);
    void setGraphDocumentStateChangedCallback(std::function<void()> callback);
    void configurePresetSidebar(
            std::vector<File> directories,
            InlinePresetBrowser::OpenCallback openCallback,
            InlinePresetBrowser::ActionCallback browseCallback,
            InlinePresetBrowser::ActionCallback createCallback,
            LibraryFavorites* favorites = nullptr);
    void configureReferenceSidebar(ReferenceAssetBrowser& browser);
    void showReferenceAssets();
    void showReferenceEditor(Component& editor);
    void closeReferenceEditor();
    void refreshPresetSidebarFavorites();
    void refreshPresetSidebarIndex();
    void refreshPresetSidebarRecord(const juce::File& file);
    void applyPackChanges(const std::vector<PresetPackChange>& changes);
    void setCurrentPresetTags(juce::StringArray tags);
    void configurePatternSidebar(
            InlinePresetBrowser::PatternSelectCallback select,
            InlinePresetBrowser::PatternEditCallback edit,
            InlinePresetBrowser::PatternCreateCallback create,
            InlinePresetBrowser::PatternRenameCallback rename,
            InlinePresetBrowser::PatternDeleteCallback remove);
    void setPatternSidebarRecords(
            std::vector<PatternRecord> records, const String& selectedId);
    var exportAutomationState() const;
    String exportGraphJson() const;
    bool openNodeEditorForAutomation(const String& nodeId);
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
    uint64_t documentRevisionForAutomation() const { return document.revision(); }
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
    var importImpulseResponseForAutomation(const var& command, const File& file, String& error);
    var inspectPointerTargetsForAutomation() const;
    std::vector<std::pair<String, Rectangle<float>>>
            presetSidebarPointerTargetsForAutomation() const;
    std::vector<std::pair<String, Rectangle<float>>> palettePointerTargetsForAutomation() const;
    var inspectOpenGLDiagnosticsForAutomation() const;
    var inspectPerformanceMetricsForAutomation() const;
    void resetPerformanceMetricsForAutomation();
    void requestOpenGLFrameForAutomation();
    void recreateOpenGLContextForAutomation();
    var captureAudioForAutomation(size_t frameCount) const;
    float voiceDurationSeconds() const;
    bool copyAudioPlan(GraphExecutionPlan& plan, uint64_t& revision) const;
    uint64_t audioPlanRevision() const { return presentation.audioPlanRevision(); }
    int previewMidiNote() const { return presentation.previewMidiNote(); }
    bool hasTrimeshEditorOpen() const;
    std::vector<ComparisonSpyOption> comparisonSpyOptions() const;
    std::vector<ComparisonSpyOption> unprobedTrimeshOutputs() const;
    const std::vector<String>& comparisonSpyPins() const {
        return document.presentation().comparisonSpyPins;
    }
    bool pinComparisonSpy(const String& probeId);
    bool setSpyView(const String& probeId, PresetPreviewView view);
    bool unpinComparisonSpy(const String& probeId);
    String createAndPinTrimeshOutputSpy(const String& nodeId);
    std::vector<std::optional<GraphPreviewResult::SignalProbePreview>>
            captureComparisonSpies(int midiNote);
    void setComparisonRefreshCallback(std::function<void()> callback) {
        comparisonRefreshCallback = std::move(callback);
    }
    void setComparisonRenderCallbacks(
            std::function<void(float)> renderCallback,
            std::function<void()> closingCallback);
    void clearComparisonRenderCallbacks();
    void requestComparisonRendering();
    const std::optional<PresetMidiSequence>& presetSequence() const {
        return document.presentation().sequence;
    }
    std::vector<int> mappedMidiControllers() const;
    bool setPresetSequence(PresetMidiSequence sequence);
    const String& presetPatternId() const {
        return document.presentation().patternId;
    }
    bool setPresetPatternId(const String& id);
    ProbeRefreshMode probeRefreshMode() const override { return probeCanvasState.refreshMode; }
    void setProbeRefreshMode(ProbeRefreshMode mode);
    bool setPreviewMidiNote(int midiNote);
    bool setPreviewModWheelValue(int value);
    void beginPreviewModWheelGesture();
    bool updatePreviewModWheelGesture(int value);
    void endPreviewModWheelGesture(int finalValue);
    bool setPreviewControllerValue(int controller, int value);
    bool setAuditionControllerValue(int controller, int value);
    SpyFrameResult renderSpyFrame(const SpyFrameRequest& request, String& error);
    int previewControllerValue(int controller) const { return presentation.previewControllerValue(controller); }
    var inspectPreviewControllersForAutomation() const;
    void beginPreviewControllerGesture(int controller);
    bool updatePreviewControllerGesture(int controller, int value);
    void endPreviewControllerGesture(int controller, int finalValue);
    Rectangle<int> performanceKeyboardDockBounds() const;
    Rectangle<float> expandedEditorBoundsForOverlay() const;
    void setOverlayOcclusionChangedCallback(std::function<void()> callback);
    void setPreviewPlaybackToggleCallback(std::function<void()> callback) {
        previewPlaybackToggle = std::move(callback);
    }
    void setRealtimeOutputMeterLevels(std::optional<OutputMeterLevels> measured);
    std::optional<OutputMeterLevels> realtimeOutputMeterLevels() const {
        return liveOutputMeterLevels;
    }

    void paint(Graphics& g) override;
    void resized() override;
    void visibilityChanged() override;
    void focusLost(FocusChangeType cause) override;
    void mouseDown(const MouseEvent& event) override;
    void mouseMove(const MouseEvent& event) override;
    void mouseExit(const MouseEvent& event) override;
    void mouseDrag(const MouseEvent& event) override;
    void mouseUp(const MouseEvent& event) override;
    void mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& wheel) override;
    void mouseMagnify(const MouseEvent& event, float scaleFactor) override;
    void modifierKeysChanged(const ModifierKeys& modifiers) override;
    bool keyPressed(const KeyPress& key) override;

private:
    void synchronizeSurfaceStyles();
    enum class HoverRepaint {
        None,
        Status,
        Canvas
    };

    OpenGLContext openGLContext;
    PresetExplanationButton presetInformation;
    Component::SafePointer<ExplanationEditor> explanationEditor;
    ExplanationTarget explanationEditorTarget;
    uint64_t explanationEditorRevision {};
    mutable GroupInformationCardPresentation informationCards;
    String focusedInformationGroup;
    struct InformationCardDrag {
        String groupId;
        Point<float> startPointer;
        Point<float> startOffset;
        Point<float> offset;
        uint64_t documentRevision {};
    };
    std::optional<InformationCardDrag> informationCardDrag;
    NodeCanvasRenderer renderer;
    mutable NodeCanvasViewport viewport;
    uint64_t fittedViewportRevision {};
    mutable NodeCanvasScene sceneBuilder;
    Settings settings;
    std::unique_ptr<GraphDocument> ownedDocument;
    GraphDocument& document;
    mutable bool mappedControllerCacheValid {};
    mutable uint64_t mappedControllerRevision {};
    mutable std::vector<int> mappedControllerCache;
    GraphCommandDispatcher commands;
    const NodeGraph& graph;
    GraphPresentationModel presentation;
    NodeCanvasQueryModel queries;
    CanvasPerformanceMetrics performanceMetrics;
    NodeEditorCommandService editorCommands;
    NodeCanvasAuthoring authoring;
    NodeCanvasInteraction interaction;
    String& selectedNodeId;
    std::vector<String>& selectedNodeIds;
    String& expandedNodeId;
    String& editStatusMessage;
    int& selectedEdgeIndex;
    int& spliceTargetEdgeIndex;
    NodeCanvasEditorCoordinator editorCoordinator;
    NodeCanvasGuideEditorCoordinator guideEditorCoordinator;
    NodeCanvasPresentation canvasPresentation;
    NodeCanvasAutomationController automation;
    RenderInvalidationAccumulator renderInvalidation;
    NodePalette palette;
    NodeCanvasHitRouter hitRouter;
    int hoveredEdgeIndex { -1 };
    Point<float> lastMousePosition;
    Rectangle<int> lastPopupMenuTargetScreenArea;
    MouseCursor addToSelectionCursor;
    String resolvedHoverText;
    String controlHoverText;
    String hoveredQuickCreatePortId;
    bool pointerInsideCanvas {};
    bool canvasOpenGlAttached {};
    uint64_t openGlContextCreateCount {};
    uint64_t openGlContextCloseCount {};
    bool compiledStateRefreshPending {};
    PresentationRefreshScope compiledStateRefreshScope {
            PresentationRefreshScope::Downstream };
    SignalProbeCanvasState probeCanvasState;
    struct ProbeCardGesture {
        std::vector<std::pair<String, Point<float>>> startPositions;
        Point<float> appliedNodeOffset;
        bool nodeTransactionStarted {};
    };
    std::optional<ProbeCardGesture> probeCardGesture;
    std::vector<std::pair<String, Point<float>>> nodeDragSpyStarts;
    GuideCurveShelfState guideShelfState;
    SignalProbeDetailState probeDetailState;
    std::unique_ptr<SignalProbeDetailPanel> probeDetailPanel;
    OutputMeterBallistics outputMeterBallistics;
    std::optional<OutputMeterLevels> liveOutputMeterLevels;
    std::unique_ptr<WorkspaceDockInteractionController> dockInteraction;
    std::unique_ptr<InlinePresetBrowser> presetSidebar;
    Component::SafePointer<Component> referenceEditor;
    UnisonPreviewContext globalUnisonPreviewContext;
    std::function<void()> graphDocumentStateChangedCallback;
    uint32 compiledStateRefreshDueMs {};
    std::function<void()> overlayOcclusionChanged;
    std::function<void()> previewPlaybackToggle;
    std::function<void()> comparisonRefreshCallback;
    std::function<void(float)> comparisonRenderCallback;
    std::function<void()> comparisonGlClosingCallback;
    juce::CriticalSection comparisonRenderLock;
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;
    void timerCallback() override;
    HoverRepaint updateHoverAt(
            juce::Point<float> position,
            ModifierKeys modifiers);
    static HoverRepaint hoverRepaintFor(bool canvasChanged, bool statusChanged);

    void setCanvasOpenGlAttached(bool shouldAttach);
    NodeCanvasPresentationFrame presentationFrame() const;
    void requestCanvasRepaint();
    void requestCanvasStatusRepaint();
    void requestHoverRepaint(HoverRepaint repaint);
    void updatePresetSidebarVisibility();
    void notifyOverlayOcclusionChanged();
    void updateProbeDetailPanel();
    std::optional<NodeAudioResourceSummary> audioResourceSummary(
            const String& nodeId) const override;
    uint32_t availableRenderInvalidations() const override;
    void flushRenderInvalidations(uint32_t categories) override;

    Point<float> viewportCentreWorld() const;
    void refreshCompiledState();
    void refreshCompiledStateAsync(
            PresentationRefreshScope scope = PresentationRefreshScope::Downstream,
            const GraphChangeSet* changeOverride = nullptr,
            std::shared_ptr<const NodeGraph> snapshot = {});
    void openProbeDetail(const String& probeId);
    void requestDeleteGuideCurve(const String& guideId);
    bool deleteGuideCurve(const String& guideId);
    void refreshProbeDetail();
    void finishPreviewControllerRefresh();
    enum class PreviewMorphEditScope {
        KeyScale,
        Controller
    };
    GraphEditResult editPreviewMorph(
            int midiNote,
            PreviewMorphEditScope scope,
            int controller = 1,
            int controllerValue = 0);
    bool applyAuthoringResult(const NodeCanvasAuthoringResult& result);
    void refreshAfterAutomationEdit();
    void refreshComparisonAfterCommit();
    void refreshComparisonAfterLocalCommit(const String& nodeId);
    bool finishExplanationEdit(const GraphEditResult& result);
    void updateInformationCards() const;
    std::optional<GroupInformationCardPreview> informationCardPreview() const;
    bool informationCardMouseDown(const MouseEvent& event);
    bool informationCardMouseDrag(const MouseEvent& event);
    bool informationCardMouseUp();
    bool informationCardKey(const KeyPress& key);
    NodeCanvasAutomationPresentation automationPresentationState() const;
    void scheduleCompiledStateRefresh(
            PresentationRefreshScope scope = PresentationRefreshScope::Downstream);
    void flushScheduledCompiledStateRefresh();
    void resetDocumentPresentation();
    void fitDocumentInViewport();
    File snapshotFile() const;
    bool saveSnapshot();
    bool loadSnapshot();
    bool undo();
    bool redo();
    bool spliceSelectedNodeIntoEdgeAt(Point<float> screenPosition);
    bool clearSelection();
    bool handleDockNavigationKey(const KeyPress& key);
    void clearDockEphemeralState();
    bool cycleOperationPortLayout(const String& nodeId);
    bool cycleSinglePortLayout(const String& nodeId);
    bool cycleOutputSide(const String& nodeId);
    Rectangle<float> canvasContentBounds() const;
    Rectangle<float> probeDetailBounds() const;
    Rectangle<float> canvasUtilityBounds() const;
    Rectangle<float> editorContentBounds() const;
    WorkspaceDockLayout workspaceDockLayout() const;
    void showNodeCreationMenu(Point<float> canvasPosition);
    void showEdgeMenu(int edgeIndex, Point<float> canvasPosition);
    void showNodeGroupMenu(const String& groupId, Point<float> canvasPosition);
    void promptRenameNodeGroup(const String& groupId);
    void showSelectionGroupMenu(Point<float> canvasPosition);
    bool groupSelectedNodes();
    bool setNodeGroupCollapsed(const String& groupId, bool collapsed);
    bool ungroupNodes(const String& groupId);
    bool removeSpyCard(const String& probeId);
    void openGuideEditor(const String& guideId);
    void closeGuideEditor();
    void rebindGuideEditor();
    bool setGuideHeatmap(
            const String& guideId,
            GuideHeatmapAssetPtr asset,
            uint64_t expectedRevision);
    bool clearGuideHeatmap(const String& guideId, uint64_t expectedRevision);

    void closeNodeEditor() override;
    void repaintNodeEditor(bool openGl) override;
    void selectEditedNode(const String& nodeId) override;
    void setNodeEditorStatus(const String& message) override;
    bool beginNodeEditorGesture(
            const String& nodeId,
            GraphCommandDispatcher& commands,
            const GraphDocument& document,
            bool downstreamFeedback = true) override;
    void finishNodeEditorGesture(
            const String& nodeId,
            GraphCommandDispatcher& commands,
            const GraphDocument& document,
            const String& localField = {}) override;
    void cancelNodeEditorGesture(
            const String& nodeId,
            GraphCommandDispatcher& commands) override;
    void scheduleNodeEditorRefresh() override;
    void settleNodeEditorPreviewWork() override;
    void flushNodeEditorRefresh() override;
    void refreshNodeEditorPresentation() override;
    void notifyGraphDocumentStateChanged();
    Point<float> nodeEditorCreationPosition() const override;
    void rebindNodeEditor() override;
    void rebindNodeEditorTransient() override;
    void recordNodeEditorMovement(
            const String& nodeId,
            const String& field,
            uint64_t effectiveFingerprint,
            std::optional<UpdateProduct> localProduct) override;
    void commitNodeEditorLocalState(
            const String& nodeId,
            const String& field,
            uint64_t effectiveFingerprint,
            uint64_t documentRevision) override;

    CurveEditorWidget* curveEditorWidget(const Node& node) override;
    void syncCurveGuideContext(CurveEditorWidget& widget, const Node& node) override;
    TrimeshWidget* trimeshWidget(const Node& node) override;
    TrimeshWidget* findTrimeshWidget(const String& nodeId) override;
    TrimeshRenderProfile trimeshRenderProfile(const Node& node) const override;
    std::array<String, 6> trimeshGuideLabels(const Node& node) override;
    std::array<String, 6> envelopeGuideLabels(
            const Node& node,
            int cubeIndex) override;
    void paintNodePreview(
            Graphics& graphics,
            const Node& node,
            Rectangle<float> bounds) override;
    UnisonPreviewContext unisonPreviewContext() const override;

    void closeCurveEditor() override;
    void repaintCurveEditorOpenGL() override;
    bool publishCurveState(
            NodeModelStatePtr model,
            const std::vector<NodeParameter>& controls) override;
    bool setNodeParameterText(
            const String& parameterId,
            const String& label,
            const String& value) override;
    void beginCurveTransaction() override;
    void commitCurveTransaction() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NodeCanvas)
};

}
