#pragma once

#include <JuceHeader.h>

#include <memory>
#include <vector>

#include "Graph/NodeGraph.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Curve/Panel/CurvePanelAdapterTypes.h"
#include "Nodes/Trimesh/Model/TrimeshNodeModel.h"

namespace CycleV2 {

struct PlaybackCursorFrame;

class CurvePanelControllerDelegate {
public:
    virtual ~CurvePanelControllerDelegate() = default;
    virtual void repaintCurvePanelController() = 0;
    virtual void beginCurvePanelControllerEdit() = 0;
    virtual void curvePanelControllerEdited() = 0;
    virtual void commitCurvePanelControllerEdit() = 0;
    virtual bool cancelCurvePanelControllerEdit() { return false; }
    virtual void setCurvePanelCursor(const MouseCursor& cursor) = 0;
};

class CurvePanelController {
public:
    virtual ~CurvePanelController() = default;

    virtual void syncFromNode(const Node& node) = 0;
    virtual void restoreFromNode(const Node& node) { syncFromNode(node); }
    virtual void syncGuideContext(const NodeGraph&, const Node&) {}
    virtual bool syncFromGuideResource(
            const GuideCurveResource&,
            const GuideHeatmapAssetPtr&) { return false; }
    virtual Component* panelHostComponent() = 0;
    virtual Component* panelHostComponentIfCreated() = 0;
    virtual void setDelegate(CurvePanelControllerDelegate* delegate) = 0;
    virtual void setControlValues(
            bool enabled, float first, float second, float third, int menuId) = 0;
    virtual void render(
            Rectangle<float> bounds,
            Rectangle<float> clipBounds,
            float scaleFactor,
            uint64_t presentationRevision = 0) = 0;
    virtual bool renderPreview(
            Rectangle<float> bounds,
            float scaleFactor,
            uint64_t presentationRevision) = 0;
    virtual bool paintExpandedSnapshot(Graphics& graphics, Rectangle<float> bounds) const = 0;
    virtual bool paintPreviewSnapshot(Graphics& graphics, Rectangle<float> bounds) const = 0;
    virtual bool hasVisiblePreviewSnapshot() const = 0;
    virtual uint64_t previewSnapshotRevision() const = 0;
    virtual void resetDocumentPresentation() = 0;
    virtual void setEditGestureActive(bool) {}
    virtual void setPlaybackCursors(const PlaybackCursorFrame&) {}
    virtual bool setPreviewMorphPosition(std::optional<MorphPosition>) { return false; }
    virtual bool setEditorMorphPosition(int, float) { return false; }
    virtual bool restoreEditorMorphGesture() { return false; }
    virtual Rectangle<float> panelContentBounds(Rectangle<float> bounds) const { return bounds; }
    virtual void releaseSharedGlResources() = 0;
    virtual int vertexCountForAutomation() const = 0;
    virtual var automationState() const = 0;
    virtual std::vector<CurvePanelGridLine> verticalMajorGridLines() const = 0;
    virtual std::vector<CurvePreviewVertex> previewVertices() = 0;
    virtual std::optional<FlatCurveVertex> pointPreview() { return std::nullopt; }
    virtual String serializedMeshState() = 0;
    virtual NodeModelStatePtr modelPublication() = 0;
    virtual NodeModelStatePtr prepareModelPublication(uint64_t currentRevision) = 0;
    virtual uint64_t modelRevision() const = 0;
    virtual uint64_t contentRevision() const = 0;
    virtual std::vector<TrimeshVertexParameter> selectedVertexParameters() const = 0;
    virtual std::vector<TrimeshCubePreviewVertex> morphPreviewVertices() const { return {}; }
    virtual std::optional<MorphPosition> effectiveMorphPosition() const { return std::nullopt; }
    virtual bool setSelectedVertexParameter(const String& parameterId, float value) = 0;
};

class EnvelopeCurvePanelController {
public:
    virtual ~EnvelopeCurvePanelController() = default;
    virtual int selectedGuideCubeIndex() = 0;
    virtual EnvelopeVertexPosition envelopeVertexPosition() = 0;
    virtual void selectEnvelopeVertex(int index) = 0;
    virtual float morphValueAtY(float y) = 0;
    virtual void setBipolar(bool bipolar) = 0;
    virtual void setLogarithmic(bool logarithmic) = 0;
    virtual void setAxisLinks(bool redLinked, bool blueLinked) = 0;
    virtual void setDimensions(int count, bool yellowLinked) = 0;
    virtual Component* morphSurfaceComponent() = 0;
    virtual void prepareMorphSurface(int axis, const MorphPosition& morph) = 0;
    virtual void renderMorphSurface(Rectangle<float> bounds, float scaleFactor) = 0;
    virtual void fitVerticalRange() = 0;
    virtual void resetVerticalRange() = 0;
    virtual bool hasSingleSelectedVertex() = 0;
    virtual bool selectedMarkerState(bool loopMarker) const = 0;
    virtual void toggleSelectedMarker(bool loopMarker) = 0;
};

class ImpulseResponseCurvePanelController {
public:
    virtual ~ImpulseResponseCurvePanelController() = default;
    virtual void setAudioResource(const AudioSampleResource* resource) = 0;
    virtual void zoomToAttack() = 0;
    virtual void resetZoom() = 0;
};

std::unique_ptr<CurvePanelController> createCurvePanelController(NodeKind kind);
std::unique_ptr<CurvePanelController> createGuideCurvePanelController();

}
