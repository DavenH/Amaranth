#include "Nodes/Trimesh/Editor/TrimeshLayout.h"

#include "Nodes/Trimesh/Rendering/TrimeshSidePanelRenderer.h"
#include "UI/Editors/MorphSpaceLayout.h"
#include "UI/Editors/MeshEditorLayout.h"

namespace CycleV2 {

using namespace juce;
using Kind = TrimeshExpandedHitRegionKind;

Rectangle<float> TrimeshLayout::contentBounds(Rectangle<float> panel) {
    return MeshEditorLayout::contentBounds(panel);
}

Rectangle<float> TrimeshLayout::outputBounds(Rectangle<float> content) {
    const float width = content.getWidth() < 930.f ? 94.f : 126.f;
    return { content.getRight() - 76.f - width, content.getY() - MeshEditorLayout::headerHeight - 6.f, width, 38.f };
}

TrimeshLayout::TrimeshLayout(Rectangle<float> content, int dimensions) :
        MorphControlLayout (MeshEditorLayout(content, dimensions).controls(), dimensions, MorphDimensions::Plane::YellowRed)
    ,   output             (outputBounds(content))
    ,   count              (dimensions) {
    const MeshEditorLayout body(content, count);
    curve = body.curve();
    surface = body.surface();
    ruler = surface.removeFromTop(20.f);
}

String TrimeshLayout::vertexParameterId(int slot) {
    static const String ids[] { "vertex.time", "vertex.red", "vertex.blue",
            "vertex.phase", "vertex.amp", "vertex.curve", "guide.time" };
    return ids[slot];
}

std::vector<TrimeshExpandedHitRegion> TrimeshLayout::targets(const String& outputParameter) const {
    std::vector<TrimeshExpandedHitRegion> regions;
    if (outputParameter.isNotEmpty()) {
        regions.push_back({ Kind::OutputScale, output, outputParameter, {} });
    }
    if (count > 0) {
        const MorphSpaceLayout space(diagram(), MorphDimensions::trimesh(count));
        regions.push_back({ Kind::MorphSpace, count == 3 ? diagram().withTrimmedTop(20.f) : space.inputBounds(), {}, {} });
        regions.push_back({ Kind::Playhead, ruler, "primary", {} });
    }
    const String axes[] { "yellow", "red", "blue" };
    for (int i = 0; i < count; ++i) {
        regions.push_back({ Kind::MorphControl, rail(i).expanded(4.f, 10.f), axes[i], {} });
        if (count > 1) {
            regions.push_back({ Kind::PrimaryAxis, axisButton(i).expanded(3.f), {}, axes[i] });
        }
        regions.push_back({ Kind::LinkToggle, link(i), {}, axes[i] });
    }
    regions.push_back({ Kind::VertexStep, vertexStep(-1), "previous", {} });
    regions.push_back({ Kind::VertexStep, vertexStep(1), "next", {} });
    for (int i = 0; i < propertyCount; ++i) {
        const String id = vertexParameterId(i);
        const auto bounds = vertexRow(i);
        if (id != "guide.time") {
            regions.push_back({ Kind::VertexParameter, vertexRail(bounds).expanded(5.f, 8.f), id, {} });
        }
        if (TrimeshSidePanelRenderer::showsGuideControlsForParameter(id)) {
            regions.push_back({ Kind::VertexGuideGain,
                    TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(bounds).expanded(3.f, 2.f),
                    "guideGain." + id.fromLastOccurrenceOf(".", false, false), {} });
            regions.push_back({ Kind::VertexGuideAttachment,
                    TrimeshSidePanelRenderer::vertexParameterGuideBounds(bounds).expanded(3.f, 0.f), id, {} });
        }
    }
    return regions;
}

}
