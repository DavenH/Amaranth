#pragma once

#include <JuceHeader.h>

#include "UI/CanvasUtilityDock.h"

#include <vector>

namespace CycleV2 {

struct WorkspaceDockLayout {
    juce::Rectangle<float> workspace;
    juce::Rectangle<float> content;
    juce::Rectangle<float> nodeMenus;
    juce::Rectangle<float> guides;
};

struct GuideStripLayout {
    juce::Rectangle<float> heading;
    juce::Rectangle<float> visible;
    juce::Rectangle<float> add;
    float width {};
    float stride {};
    float maximumOffset {};

    juce::Rectangle<float> tile(int index, float offset) const;
    float reveal(int index, float offset) const;
};

enum class WorkspaceDockIcon {
    Add,
    ChevronLeft,
    ChevronRight
};

enum class WorkspaceDockFocusTarget {
    None,
    GuideAdd,
    GuideTile
};

struct WorkspaceDockFocus {
    WorkspaceDockFocusTarget target { WorkspaceDockFocusTarget::None };
    juce::String itemId;

    bool operator==(const WorkspaceDockFocus& other) const {
        return target == other.target && itemId == other.itemId;
    }

    bool operator!=(const WorkspaceDockFocus& other) const {
        return !(*this == other);
    }
};

class WorkspaceDock {
public:
    static constexpr float toolsHeight = 36.f;

    static WorkspaceDockLayout layout(juce::Rectangle<float> workspace);
    static GuideStripLayout guideStrip(juce::Rectangle<float> workspace, int count);
    static juce::Rectangle<float> editorAvailableBounds(const WorkspaceDockLayout& layout);
    static bool isOverlayComponentVisible(
            juce::Rectangle<float> componentBounds,
            juce::Rectangle<float> overlayBounds);
    static WorkspaceDockFocus advanceFocus(
            const std::vector<WorkspaceDockFocus>& order,
            const WorkspaceDockFocus& current,
            int direction);
    static juce::LookAndFeel& menuLookAndFeel();
    static void paintSectionLabel(
            juce::Graphics& graphics,
            juce::Rectangle<float> bounds,
            const juce::String& text);
    static void paintIcon(juce::Graphics& graphics, juce::Rectangle<float> bounds, WorkspaceDockIcon icon);
    static void paintIconButton(
            juce::Graphics& graphics,
            juce::Rectangle<float> bounds,
            WorkspaceDockIcon icon,
            bool focused);
    static void paintTileChrome(
            juce::Graphics& graphics,
            juce::Rectangle<float> tile,
            bool selected,
            bool hovered,
            bool focused);
};

}
