#pragma once

#include <JuceHeader.h>

#include <map>
#include <memory>

#include "UI/SignalProbeCanvas.h"
#include "UI/WorkspaceDock.h"
#include "Graph/NodeGraph.h"
#include "Nodes/Curve/Editor/CurveEditorWidget.h"

namespace CycleV2 {

struct GuideCurveShelfState {
    float offset {};
    String hoveredNodeId;
    String selectedGuideId;
    String hoveredGuideId;
};

class GuideCurveShelf {
public:
    static Colour colourForGuide(const GuideCurveResource& guide);
    static String guideAt(Point<float> position, const NodeGraph& graph,
            Rectangle<float> workspace, const GuideCurveShelfState& state);

    void paint(
            Graphics& graphics,
            const NodeGraph& graph,
            Rectangle<float> workspace,
            const GuideCurveShelfState& state,
            const WorkspaceDockFocus& focus) const;
    bool needsOpenGLPreviewRender() const;
    int visiblePreviewCount(const NodeGraph& graph) const;
    bool renderOpenGL(
            const NodeGraph& graph,
            Rectangle<float> workspace,
            Rectangle<float> captureWorkspace,
            const GuideCurveShelfState& state,
            float scaleFactor);
    void resetDocumentPreviews();

private:
    struct Preview {
        std::unique_ptr<CurveEditorWidget> widget;
        NodeModelStatePtr model;
        bool enabled {};
        float noise {};
        float dcOffset {};
        float phase {};
        String heatmapAssetId;
        int capturedWidth {};
        bool needsOpenGLRender {};
        bool visible {};
    };

    Preview& previewFor(const GuideCurveResource& guide, const NodeGraph& graph) const;

    mutable std::map<String, Preview> previews;
};

}
