#pragma once

#include <JuceHeader.h>

#include <memory>
#include <vector>

#include "Graph/NodeGraph.h"
#include "Runtime/PlaybackCursor.h"
#include "Nodes/Curve/Panel/CurvePanelAdapterTypes.h"
#include "Nodes/Trimesh/Model/TrimeshNodeModel.h"

class EnvelopeMesh;
class GuideCurveProvider;
class Mesh;
class Panel;
class SingletonRepo;
class VertCube;
class Vertex;

namespace CycleV2 {

class TrimeshPanelEnvironment;
struct ImpulseResponseAnalysis;

class CurvePanel {
public:
    virtual ~CurvePanel() = default;

    virtual Panel& hostedPanel() = 0;
    virtual void initWithHost(Component* hostComponent) = 0;
    virtual void setPlaybackCursors(const PlaybackCursorFrame&) {}
    virtual void clearInteractionState() = 0;
    virtual void setControlValues(
            bool enabled, float first, float second, float third, int menuId) = 0;
    virtual void refreshRasterizer() = 0;
    virtual void updateZoomBounds(bool resetView) = 0;
    virtual var automationState() const = 0;
    virtual std::vector<CurvePanelGridLine> verticalMajorGridLines() const { return {}; }
    virtual std::vector<TrimeshVertexParameter> selectedVertexParameters() const = 0;
    virtual std::vector<TrimeshCubePreviewVertex> morphPreviewVertices() const { return {}; }
    virtual bool setSelectedVertexParameter(const String& parameterId, float normalizedValue) = 0;
};

class FlatCurvePanelContract : public CurvePanel {
public:
    virtual Vertex* selectedFlatVertexForModel() = 0;
    virtual void restoreFlatSelection(Vertex* vertex) = 0;
    virtual void setImpulseResponseAnalysis(
            std::shared_ptr<const ImpulseResponseAnalysis>) {}
};

class ImpulseResponseCurvePanelContract {
public:
    virtual ~ImpulseResponseCurvePanelContract() = default;
    virtual void zoomToAttack() = 0;
    virtual void resetZoom() = 0;
};

class GuideCurvePanelPresentation {
public:
    virtual ~GuideCurvePanelPresentation() = default;
    virtual void setHeatmapPresentation(Image image, std::vector<float> output) = 0;
};

class EnvelopeCurvePanelContract : public CurvePanel {
public:
    virtual VertCube* selectedEnvelopeCubeForModel() = 0;
    virtual int selectedEnvelopeCubeIndex() = 0;
    virtual EnvelopeVertexPosition envelopeVertexPosition() = 0;
    virtual void selectEnvelopeVertex(int index) = 0;
    virtual void setEnvelopeGuideProvider(GuideCurveProvider* provider) = 0;
    virtual void restoreEnvelopeSelection(VertCube* cube) = 0;
    virtual void setEnvelopeBipolar(bool bipolar) = 0;
    virtual void setEnvelopeLogarithmic(bool logarithmic) = 0;
    virtual void setEnvelopeReleaseEnabled(bool enabled) = 0;
    virtual void setEnvelopeAxisLinks(bool redLinked, bool blueLinked) = 0;
    virtual void setEnvelopeDimensions(int count, bool yellowLinked) = 0;
    virtual void fitEnvelopeVerticalRange() = 0;
    virtual void resetEnvelopeVerticalRange() = 0;
    virtual bool hasSingleSelectedEnvelopeVertex() = 0;
    virtual bool selectedEnvelopeMarkerState(bool loopMarker) const = 0;
    virtual void toggleSelectedEnvelopeMarker(bool loopMarker) = 0;
};

std::unique_ptr<FlatCurvePanelContract> createFlatCurvePanel(
        NodeKind kind,
        SingletonRepo* repo,
        Mesh& mesh);
std::unique_ptr<FlatCurvePanelContract> createGuideCurvePanel(
        SingletonRepo* repo,
        Mesh& mesh);
std::unique_ptr<EnvelopeCurvePanelContract> createEnvelopeCurvePanel(
        SingletonRepo* repo,
        TrimeshPanelEnvironment& environment,
        EnvelopeMesh& mesh);

}
