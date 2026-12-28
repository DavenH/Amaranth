#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "JuceHeader.h"

#include "../Curve/Mesh/Vertex2.h"
#include "../Curve/Mesh/VertexValueEdit.h"
#include "../Curve/Mesh/PointListMutation.h"

namespace PointListInteraction {

struct Modifiers {
    bool command {};
    bool shift {};
    bool alt {};
};

enum class SelectorAction { Idle, Select, Create, Reshape, BoxSelect, DragCorner, SelectConnected, MiddleZoom, ClearSelection };

struct SelectorFacts {
    bool left {};
    bool right {};
    bool middle {};
    Modifiers modifiers;
    bool selectWithRight {};
    bool shiftLeftBoxSelection {};
    bool highlightedCorner {};
    bool withinReshape {};
    bool vertexHit {};
    bool inSelection {};
};

SelectorAction selectorAction(const SelectorFacts& facts);
bool selectionButton(bool left, bool right, bool selectWithRight);
bool selectsDraggedCurrent(bool creating, bool selectorEligible, bool selectionButtonDown);
bool resetsSelectionBeforeMembership(PointListMutation::Kind kind, bool forward);

enum class SelectionDisposition { None, Keep, Replace, Add, Remove };

struct Selection {
    SelectionDisposition disposition { SelectionDisposition::None };
    Vertex* vertex {};
};

Selection selection(const std::vector<Vertex*>& selected, Vertex* current, Vertex* fallback, bool shift);
bool applySelection(std::vector<Vertex*>& selected, const Selection& selection);

enum class Phase { Movement, Release, History };

struct PhaseFacts {
    bool candidateChanged {};
    bool firstMove {};
    bool loweredDetail {};
    bool realtime {};
    bool globalEligible {};
    bool refreshEligible {};
    bool historyApplied {};
};

struct Effects {
    bool prepareLocal {};
    bool reduceDetail {};
    bool restoreDetail {};
    bool globalRefresh {};
};

// Effects are requests; the host retains its existing coalescing/dispatch order.
Effects effects(Phase phase, const PhaseFacts& facts);

struct Grid {
    int minorX {};
    int minorY {};
};

struct Drag {
    Vertex2 diff;
    bool lowersDetail {};
};

Drag drag(const Vertex2& previous, const Vertex2& current, Modifiers modifiers, std::size_t selectedCount);
Vertex2 snap(Vertex2 position, Grid grid);

struct MotionFacts {
    Vertex2 diff;
    Vertex2 start;
    Vertex2 pointer;
    const Vertex2* origin {};
    Grid grid;
    Modifiers modifiers;
    bool snap {};
    std::size_t selectedCount {};
    juce::Range<float> xLimits { 0.f, 1.f };
    juce::Range<float> yLimits { 0.f, 1.f };
};

struct Motion {
    Vertex2 before;
    Vertex2 candidate;
    Vertex2 clamped;
    Vertex2 limitedDiff;
    bool candidateChanged {};
};

// Quiet proposals: no writes, history, preparation or foreign callbacks.
Motion motion(const Vertex2& before, const MotionFacts& facts);
using Translation = std::array<VertexValueDelta, 2>;
std::optional<Translation> translation(const Vertex& vertex, int xDimension, int yDimension,
        const Vertex2& diff, juce::Range<float> xLimits, juce::Range<float> yLimits);

}
