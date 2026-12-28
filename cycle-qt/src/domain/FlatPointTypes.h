#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <UI/Presentation/PointOverlayPresentation.h>
#include <UI/Presentation/PencilPathPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "JuceHeader.h"

class VertexFrame;

namespace CycleQt {

struct FlatPointSpec {
    int group;
    juce::Range<float> phaseLimits { 0.f, 1.f };
    juce::Range<float> amplitudeLimits { 0.f, 1.f };
    double pointerPadding {};
};

struct FlatPointFrames {
    const std::vector<VertexFrame>& xy;
    const std::vector<VertexFrame>& horizontal;
    const std::vector<VertexFrame>& all;
    const std::vector<VertexFrame>& selected;
};

struct FlatPointProduct {
    std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
    std::shared_ptr<const PointOverlayPresentation::Selection> selection;
    std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay;
    std::shared_ptr<const PencilPathPresentation::State> pencilPath;
    std::uint64_t geometryRevision {};
    std::uint64_t selectionRevision {};
    std::uint64_t gestureToken {};
    bool valid {};
    bool editing {};
    bool visible {};
    bool nearCurve {};
    bool leftEditingAvailable {};
    bool rightEditingAvailable {};
    int tool {};
    int pointSizeScale { 1 };
    float interceptScale { 1.f };
    float outlineWidth { 1.f };
    SelectionCursorPresentation::Kind cursorKind { SelectionCursorPresentation::Kind::Cross };
};

}
