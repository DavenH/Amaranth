#pragma once

#include "Graph/NodeGraph.h"
#include "Nodes/Trimesh/Editor/TrimeshWidget.h"
#include "UI/Editors/MorphSpaceLayout.h"

#include <JuceHeader.h>

#include <memory>
#include <vector>

namespace CycleV2 {

class MorphKeyboardShortcutHelp;
class PropertyHoverTracker;

class TrimeshControlsDelegate {
public:
    virtual ~TrimeshControlsDelegate() = default;
    virtual void setTrimeshPrimaryAxis(const juce::String& axis) = 0;
    virtual void toggleTrimeshLinkAxis(const juce::String& axis) = 0;
    virtual float trimeshMorphControlValue(const juce::String& id) const = 0;
    virtual void beginTrimeshMorphControlEdit(const juce::String& id, float value) = 0;
    virtual void updateTrimeshMorphControlEdit(float value) = 0;
    virtual void beginTrimeshMorphPairControlEdit(
            const std::array<juce::String, 2>& ids, juce::Point<float> values) {}
    virtual void updateTrimeshMorphPairControlEdit(juce::Point<float> values) {}
    virtual void endTrimeshMorphControlEdit() = 0;
    virtual void beginTrimeshOutputScaleControlEdit(const juce::String& id, float value) = 0;
    virtual void updateTrimeshOutputScaleControlEdit(float value) = 0;
    virtual void endTrimeshOutputScaleControlEdit() = 0;
    virtual void beginTrimeshVertexControlEdit(const juce::String& id, float value) = 0;
    virtual void updateTrimeshVertexControlEdit(float value) = 0;
    virtual void endTrimeshVertexControlEdit() = 0;
    virtual void showTrimeshVertexGuideMenu(
            const juce::String& id,
            juce::Rectangle<int> screenArea) = 0;
    virtual void selectTrimeshVertex(int index) = 0;
};

class TrimeshControlsComponent : public juce::Component, public juce::TooltipClient {
public:
    explicit TrimeshControlsComponent(TrimeshWidget& widget);
    ~TrimeshControlsComponent() override;

    void setDelegate(TrimeshControlsDelegate* nextDelegate);
    void setNode(const Node& nextNode);
    void setContentBounds(juce::Rectangle<float> nextContentBounds);
    void refreshHitRegions();
    void refreshSelectionState();
    int getControlRegionCount() const { return static_cast<int>(controlRegions.size()); }
    int getMorphSliderCount() const;
    int getOutputScaleSliderCount() const;
    int getPrimaryAxisButtonCount() const;
    int getLinkToggleButtonCount() const;
    int getVertexParameterSliderCount() const;
    int getVertexGuideGainKnobCount() const;
    int getVertexGuideAttachmentButtonCount() const;
    juce::String focusedMorphAxis() const;

    juce::MouseCursor cursorFor(juce::Point<float> position);
    void beginPointerInteraction(
            juce::Point<float> position,
            juce::Rectangle<int> screenArea);
    void continuePointerInteraction(juce::Point<float> position);
    void endPointerInteraction();

    juce::String getTooltip() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    class ControlTarget final : public juce::Component, public juce::TooltipClient {
    public:
        ControlTarget(TrimeshControlsComponent& owner, TrimeshExpandedHitRegion region);
        bool hitTest(int x, int y) override;
        juce::String getTooltip() override;
        void paint(juce::Graphics& graphics) override;
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;
        void focusGained(FocusChangeType cause) override;
        void focusLost(FocusChangeType) override;

    private:
        juce::Point<float> ownerPosition(juce::Point<float> position) const;
        TrimeshControlsComponent& owner;
        TrimeshExpandedHitRegion region;
    };

    enum class DragTarget {
        None,
        Morph,
        Playhead,
        MorphSpace,
        MorphFace,
        OutputScale,
        VertexParameter,
        VertexGuideGain
    };

    void adjustOutput(const juce::String& id, float value);
    void showPropertyFeedback(const juce::String& id);
    juce::String tooltipFor(const TrimeshExpandedHitRegion& region);
    void updateHitRegions();
    int countControlRegions(TrimeshExpandedHitRegionKind kind) const;
    const TrimeshExpandedHitRegion* findControlRegion(juce::Point<float> position) const;
    void beginControlDrag(
            const TrimeshExpandedHitRegion& region,
            juce::Point<float> position,
            juce::Rectangle<int> screenArea);
    void beginMorphFaceDrag(juce::Point<float> position);
    void beginMorphSpaceDrag(juce::Point<float> position);
    void dragReducedMorphSpace(juce::Point<float> position);
    bool isMorphSpaceAt(juce::Point<float> position) const;
    MorphSpaceLayout morphSpace() const;
    void dragControl(juce::Point<float> position);
    void endControlDrag();
    bool adjustGuideGainFromKeyboard(
            const TrimeshExpandedHitRegion& region,
            float amount);
    void rememberMorphFocus(const TrimeshExpandedHitRegion& region);
    bool selectMorphControl(const juce::String& axis);
    bool selectAdjacentMorphControl(int direction);
    bool setFocusedMorphTo(float value);
    bool adjustFocusedMorphBy(float amount);
    bool toggleFocusedMorphLink();
    void updateKeyboardShortcutHint();
    bool isControlEnabled(const TrimeshExpandedHitRegion& region) const;
    void updateControlEnabledStates();

    TrimeshWidget& widget;
    TrimeshControlsDelegate* delegate {};
    Node node;
    DragTarget dragTarget { DragTarget::None };
    juce::String keyboardMorphAxis;
    juce::String activeParameterId;
    int cubeFace { -1 };
    juce::Point<float> cubeDragOrigin;
    std::array<float, 3> cubeDragInitial {};
    float knobDragStartY {};
    float knobDragStartValue {};
    juce::Rectangle<float> contentBounds;
    juce::Rectangle<int> lastHitRegionContentBounds;
    std::unique_ptr<MorphKeyboardShortcutHelp> keyboardShortcutHelp;
    std::unique_ptr<PropertyHoverTracker> propertyHover;
    std::vector<TrimeshExpandedHitRegion> controlHitRegions;
    std::vector<std::unique_ptr<ControlTarget>> controlRegions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrimeshControlsComponent)
};

}
