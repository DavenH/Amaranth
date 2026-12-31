#pragma once

#include <JuceHeader.h>

#include <vector>

#include "UI/WorkspaceDock.h"

namespace CycleV2 {

struct WorkspaceDockKeyboardModel {
    std::vector<juce::String> guideIds;
};

class WorkspaceDockKeyboardDelegate {
public:
    virtual ~WorkspaceDockKeyboardDelegate() = default;

    virtual juce::String createGuideFromKeyboard() = 0;
    virtual void selectGuideFromKeyboard(const juce::String& guideId, bool openEditor) = 0;
    virtual void removeGuideFromKeyboard(const juce::String& guideId) = 0;
    virtual void repaintDockFromKeyboard() = 0;
};

class WorkspaceDockKeyboardNavigation {
public:
    static std::vector<WorkspaceDockFocus> focusOrder(
            const WorkspaceDockKeyboardModel& model);
    static bool moveFocus(
            const juce::KeyPress& key,
            const WorkspaceDockKeyboardModel& model,
            WorkspaceDockFocus& focus);
    static bool keyPressed(
            const juce::KeyPress& key,
            const WorkspaceDockKeyboardModel& model,
            const GuideStripLayout& layout,
            WorkspaceDockFocus& focus,
            float& guideOffset,
            WorkspaceDockKeyboardDelegate& delegate);
    static juce::String targetName(WorkspaceDockFocusTarget target);

private:
    static bool moveWithinTiles(
            const std::vector<juce::String>& ids,
            int direction,
            WorkspaceDockFocusTarget target,
            WorkspaceDockFocus& focus);
    static void revealFocus(
            const WorkspaceDockKeyboardModel& model,
            const GuideStripLayout& layout,
            const WorkspaceDockFocus& focus,
            float& guideOffset);
    static bool activate(
        WorkspaceDockFocus& focus,
            WorkspaceDockKeyboardDelegate& delegate);
    static bool remove(
            WorkspaceDockFocus& focus,
            WorkspaceDockKeyboardDelegate& delegate);
};

}
