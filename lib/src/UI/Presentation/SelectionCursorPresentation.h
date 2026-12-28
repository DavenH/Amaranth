#pragma once

#include <optional>

#include "JuceHeader.h"

namespace SelectionCursorPresentation {

enum class Kind { Cross, BoxAdd, BoxSubtract, HResize, VResize, Move, DraggingHand, Pencil, PencilEdit, Hidden, NotApplicable };

struct Facts {
    int highlightedEdge { -1 };
    bool boxing {};
    bool shift {};
    bool command {};
    bool withinReshape {};
    bool pencil {};
    bool rightButtonDown {};
    bool surface {};
    bool axe {};
};

struct Sprite {
    juce::Rectangle<int> atlas;
    juce::Point<int> hotspot;
};

// C1 retains its other-tool policy between handle and selector resolution.
std::optional<Kind> handle(int highlightedEdge);
Kind selector(const Facts& facts);
Kind pencil(bool rightButtonDown);
std::optional<Kind> authoringTool(bool surface, bool pencil, bool axe, bool rightButtonDown);
Kind resolve(const Facts& facts);
std::optional<Sprite> sprite(Kind kind);

}
