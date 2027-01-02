#include <array>
#include <UI/HeadingFont.h>

#include "Nodes/Envelope/Rendering/EnvelopeMorphSurfacePreview.h"
#include "UI/Editors/MorphControlLayout.h"

#include "Graph/NodeParameterMap.h"
#include "Graph/MeshDimensionality.h"
#include "UI/Editors/MeshDimensionOptions.h"
#include "Nodes/Envelope/Editor/EnvelopeEditorComponent.h"
#include "Nodes/Envelope/Editor/EnvelopeAxisScaleSelector.h"
#include "Nodes/Curve/Editor/CurveEditorPrimitives.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/Editor/EnvelopeMorphControls.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Trimesh/Rendering/TrimeshSidePanelRenderer.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/EnvelopePurposeSelector.h"
#include "UI/EnvelopeToolbarMetrics.h"
#include "UI/EditorChromeLayout.h"
#include "UI/EffectEnableButton.h"
#include "UI/Editors/MorphKeyboardShortcutHelp.h"
#include "UI/Editors/MorphKeyboardShortcuts.h"
#include "UI/Editors/MeshEditorLayout.h"
#include "UI/Editors/MorphSpaceLayout.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/Editors/PropertyHoverTracker.h"
#include "UiIconData.h"

namespace CycleV2 {

namespace {

class EnvelopeActionButton final : public Button {
public:
    EnvelopeActionButton(
            const String& accessibleName,
            const String& tooltip,
            const char* svg) :
            Button (accessibleName)
        ,   icon   (createIcon(svg)) {
        setTitle(accessibleName);
        setDescription(tooltip);
        setTooltip(tooltip);
        setMouseCursor(MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus(true);
    }

    bool hasIcon() const { return icon != nullptr; }

    Rectangle<float> iconCanvasBounds() const {
        return getLocalBounds().toFloat().withSizeKeepingCentre(
                EnvelopeToolbarMetrics::actionIconCanvasSize,
                EnvelopeToolbarMetrics::actionIconCanvasSize);
    }

    void paintButton(Graphics& graphics, bool highlighted, bool down) override {
        const Rectangle<float> bounds = getLocalBounds().toFloat();
        paintPanelOverlayButton(graphics, bounds, highlighted, down,
                hasKeyboardFocus(false), getToggleState(), isEnabled());
        if (icon != nullptr) {
            const float opacity = isEnabled()
                    ? getToggleState() ? 1.f : highlighted ? 0.9f : 0.72f
                    : 0.25f;
            icon->drawWithin(
                    graphics,
                    iconCanvasBounds(),
                    RectanglePlacement::centred,
                    opacity);
        }
    }

private:
    static std::unique_ptr<Drawable> createIcon(const char* svg) {
        const std::unique_ptr<XmlElement> document = parseXML(String::fromUTF8(svg));
        jassert(document != nullptr);
        return document != nullptr ? Drawable::createFromSVG(*document) : nullptr;
    }

    std::unique_ptr<Drawable> icon;
};

}

struct EnvelopeEditorComponent::Impl {
    explicit Impl(Component& owner) :
            enabled     ("Envelope enabled",
                         "Toggles this Envelope layer",
                         "Enable or disable this Envelope layer")
        ,   yellowMorph (owner, "Yellow")
        ,   redMorph    (owner, "Red")
        ,   blueMorph   (owner, "Blue") {
        stylePropertyLabel(purposeLabel, "Purpose");
        purposeLabel.setFont(Amaranth::headingFont(14.f));
        purposeLabel.setJustificationType(Justification::centredRight);
        owner.addAndMakeVisible(purposeLabel);
        owner.addAndMakeVisible(mode);
        owner.addAndMakeVisible(axisScale);
        owner.addAndMakeVisible(loop);
        owner.addAndMakeVisible(sustain);
        loop.setAlwaysOnTop(true);
        sustain.setAlwaysOnTop(true);
        owner.addAndMakeVisible(fitVertical);
        owner.addAndMakeVisible(fullVertical);
        axisScale.setAlwaysOnTop(true);
        fitVertical.setAlwaysOnTop(true);
        fullVertical.setAlwaysOnTop(true);
        keyboardShortcutHelp = std::make_unique<MorphKeyboardShortcutHelp>(
                owner,
                "envelopeEditor.morph.shortcuts",
                true);
    }

    LabeledParameterSlider& morph(int axis) {
        return axis == 0 ? yellowMorph : axis == 1 ? redMorph : blueMorph;
    }

    bool& linked(int axis) {
        return axis == 0 ? yellowLinked : axis == 1 ? redLinked : blueLinked;
    }

    PropertySegmentedSelector dimensionSelector {
            meshDimensionOptions(MorphDimensions::Plane::RedBlue), Amaranth::headingFont(13.5f) };
    EffectEnableButton enabled;
    LabeledParameterSlider yellowMorph;
    LabeledParameterSlider redMorph;
    LabeledParameterSlider blueMorph;
    Label purposeLabel;
    EnvelopePurposeSelector mode;
    EnvelopeAxisScaleSelector axisScale;
    EnvelopeActionButton loop {
            "Set selected vertex as loop start",
            "Select one envelope vertex to set the loop start",
            UiIconData::envelopeLoop
    };
    EnvelopeActionButton sustain {
            "Set selected vertex as sustain point",
            "Select one envelope vertex to set the sustain point",
            UiIconData::envelopeSustain
    };
    EnvelopeActionButton fitVertical {
            "Fit envelope vertical range",
            "Fit the vertical zoom to the envelope",
            UiIconData::envelopeZoomFit
    };
    EnvelopeActionButton fullVertical {
            "Show full envelope vertical range",
            "Reset the vertical zoom to the full range",
            UiIconData::envelopeZoomFull
    };
    std::unique_ptr<MorphKeyboardShortcutHelp> keyboardShortcutHelp;
    EnvelopeMorphControls presentation;

    EnvelopePurpose appliedPurpose { EnvelopePurpose::Control };
    int viewAxis {};
    int hoveredLink { -1 };
    bool hasAppliedPurpose {};
    bool yellowLinked { true };
    bool redLinked { true };
    bool blueLinked { true };
    String linkNodeId;
    String keyboardMorphAxis;
    bool draggingMorph {};
    bool draggingRuler {};
    std::optional<MorphPosition> morphDragAuthored;
    MorphPosition morphDragEffective;
    int cubeFace { -1 };
    Point<float> cubeDragOrigin;
    std::array<float, 3> cubeDragInitial {};
    bool draggingParameter {};
    float guideGainDragStartY {};
    float guideGainDragStartValue {};
    String parameterId;
    String feedbackProperty;
    std::unique_ptr<PropertyHoverTracker> propertyHover;
};

EnvelopeEditorComponent::EnvelopeEditorComponent(CurveEditorWidget& target) :
        CurveExpandedEditorComponent(target)
    ,   impl(std::make_unique<Impl>(*this)) {
    impl->dimensionSelector.setComponentID("envelopeEditor.dimensions");
    impl->dimensionSelector.onChange = [this](const String& count) {
        if (!syncingControls) {
            setNodeParameterText("dimensionCount", "Dimensions", count);
        }
    };
    impl->dimensionSelector.setHoverMessageProvider([this](const String& target) {
        return meshDimensionTooltip(NodeParameterMap(node).intValue("dimensionCount", 0),
                target.getIntValue(), MorphDimensions::Plane::RedBlue);
    });
    addAndMakeVisible(impl->dimensionSelector);
    for (int axis = 0; axis < 3; ++axis) {
        bindMorphControl(axis);
    }
    impl->enabled.setComponentID("envelopeEditor.enabled");
    setHeaderAction(impl->enabled);
    bindDiscreteAction(impl->enabled, [] {});
    impl->mode.onChange = [this](EnvelopePurpose) {
        publishDiscreteControlChange();
    };

    bindDiscreteAction(impl->loop, [this] {
        widget.toggleSelectedEnvelopeMarker(true);
        syncInteractionControls();
    });
    bindDiscreteAction(impl->sustain, [this] {
        widget.toggleSelectedEnvelopeMarker(false);
        syncInteractionControls();
    });
    impl->axisScale.onChange = [this](bool) {
        publishDiscreteControlChange();
    };
    impl->fitVertical.onClick = [this] {
        widget.fitEnvelopeVerticalRange();
        requestRepaint();
    };
    impl->fullVertical.onClick = [this] {
        widget.resetEnvelopeVerticalRange();
        requestRepaint();
    };
    impl->propertyHover = std::make_unique<PropertyHoverTracker>(*this, [this](Point<float> position) {
        if (!impl->draggingParameter) {
            updatePropertyFeedback(position);
        }
    });
}

EnvelopeEditorComponent::~EnvelopeEditorComponent() {
    cancelMorphGesture();
}

void EnvelopeEditorComponent::bindMorphControl(int axis) {
    auto& slider = impl->morph(axis).slider;
    const String id = axis == 0 ? "yellow" : axis == 1 ? "red" : "blue";
    slider.setComponentID("envelopeEditor.morph." + id);
    // The shared rail paints the effective position. This slider owns input and the authored value.
    slider.setAlpha(0.f);
    slider.setKeyboardShortcutHandler([this](const KeyPress& key) { return keyPressed(key); });
    slider.setKeyboardTargetHandler([this, id] { rememberMorphFocus(id); });
    slider.onValueChange = [this, axis] {
        setLocalMorphValue(axis, (float) impl->morph(axis).slider.getValue());
        publishCurrentState();
    };
    slider.onDragStart = [this] {
        beginMorphGesture();
        beginTransaction();
    };
    slider.onDragEnd = [this] {
        impl->morphDragAuthored.reset();
        commitTransaction();
    };
}

void EnvelopeEditorComponent::beginMorphGesture() {
    impl->morphDragAuthored = MorphPosition { (float) impl->yellowMorph.slider.getValue(),
            (float) impl->redMorph.slider.getValue(), (float) impl->blueMorph.slider.getValue() };
    impl->morphDragEffective = displayedMorphPosition();
}

void EnvelopeEditorComponent::cancelMorphGesture() {
    if (!impl->morphDragAuthored.has_value()) {
        return;
    }
    widget.restoreEditorMorphGesture();
    const auto authored = *impl->morphDragAuthored;
    widget.setControlValues(true, authored.red, authored.blue, authored.time, 0);
    cancelControlTransaction();
    widget.setEditGestureActive(false);
    impl->morphDragAuthored.reset();
}

bool EnvelopeEditorComponent::setLocalMorphValue(int axis, float value) {
    const int dimension = MorphDimensions::axes[(size_t) axis];
    const float previous = displayedMorphPosition()[dimension].getTargetValue();
    auto& slider = impl->morph(axis).slider;
    const bool changed = previous != value || (float) slider.getValue() != value;
    slider.setValue(value, dontSendNotification);
    widget.setEditorMorphPosition(dimension, value);
    return changed;
}

String EnvelopeEditorComponent::getTooltip() {
    const Point<float> position = getLocalPoint(
            nullptr, Desktop::getMousePosition()).toFloat();
    if (!impl->loop.isEnabled()
            && impl->loop.getBounds().toFloat().contains(position)) {
        return impl->loop.getTooltip();
    }
    if (!impl->sustain.isEnabled()
            && impl->sustain.getBounds().toFloat().contains(position)) {
        return impl->sustain.getTooltip();
    }
    const auto controls = editorControlBounds();
    const MorphControlLayout layout(controls, impl->presentation.getDimensionCount());
    if (EnvelopeMorphSurfacePreview::rulerBounds(morphSurfaceBounds()).contains(position)) {
        return "Drag to move the slice along the selected morph axis.";
    }
    if (layout.vertexStep(-1).contains(position) || layout.vertexStep(1).contains(position)) {
        return "Select the previous or next point on this envelope.";
    }
    for (int axis = 0; axis < 3; ++axis) {
        if (impl->presentation.linkBounds(controls, axis).contains(position)) {
            return morphAxisLinkTooltip(axis == 0 ? "Yellow" : axis == 1 ? "Red" : "Blue", impl->linked(axis));
        }
    }
    for (const auto& parameter : widget.selectedVertexParameters()) {
        const auto row = impl->presentation.vertexParameterRowBounds(controls, parameter.id);
        if (row.contains(position)) {
            if (parameter.enabled && TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameter.id)
                    && TrimeshSidePanelRenderer::vertexParameterGuideBounds(row).contains(position)) {
                return "Choose a Guide curve for " + parameter.label + ".";
            }
            const bool gain = TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(row).contains(position)
                    && TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameter.id);
            return TrimeshSidePanelRenderer::propertyTooltip(widget.selectedVertexParameters(),
                    gain ? "guideGain." + parameter.id.fromLastOccurrenceOf(".", false, false) : parameter.id);
        }
    }
    return {};
}

bool EnvelopeEditorComponent::keyPressed(const KeyPress& key) {
    if (key.getKeyCode() == KeyPress::spaceKey) {
        return false;
    }
    return handleMorphKeyboardShortcut(key);
}

String EnvelopeEditorComponent::focusedMorphAxis() const {
    return impl->keyboardMorphAxis;
}

bool EnvelopeEditorComponent::handleMorphKeyboardShortcut(const KeyPress& key) {
    const String axis = morphAxisForKeyboardShortcut(key);
    if (axis.isNotEmpty()) {
        return selectMorphAxis(axis);
    }
    if (const auto direction = morphAxisNavigationForKeyboardShortcut(key)) {
        return selectAdjacentMorphAxis(*direction);
    }

    PrecisionSlider* slider = focusedMorphSlider();
    if (slider == nullptr) {
        return false;
    }
    if (const auto pole = morphPoleForKeyboardShortcut(key)) {
        slider->setValueFromKeyboard(*pole);
        return true;
    }
    if (const auto amount = morphStepForKeyboardShortcut(key)) {
        slider->setValueFromKeyboard(jlimit(
                0.0,
                1.0,
                slider->getValue() + *amount));
        return true;
    }
    if (isMorphLinkKeyboardShortcut(key)) {
        bool& linked = impl->linked(slider == &impl->yellowMorph.slider ? 0
                : slider == &impl->redMorph.slider ? 1 : 2);
        linked = !linked;
        widget.setEnvelopeDimensions(MeshDimensionality::dimensions(node).axisCount(), impl->yellowLinked);
        widget.setEnvelopeAxisLinks(impl->redLinked, impl->blueLinked);
        requestRepaint();
        return true;
    }
    return false;
}

void EnvelopeEditorComponent::rememberMorphFocus(const String& axis) {
    if (!selectableMorphAxis(axis)
            || axis == impl->keyboardMorphAxis) {
        return;
    }
    impl->keyboardMorphAxis = axis;
    updateKeyboardShortcutHint();
    repaint();
}

bool EnvelopeEditorComponent::selectMorphAxis(const String& axis) {
    if (!selectableMorphAxis(axis)) {
        return false;
    }
    rememberMorphFocus(axis);
    return true;
}

bool EnvelopeEditorComponent::selectableMorphAxis(const String& axis) const {
    const int dimension = MeshDimensionality::axisForPort(axis);
    return dimension >= 0 && MeshDimensionality::dimensions(node).active(dimension);
}

bool EnvelopeEditorComponent::selectAdjacentMorphAxis(int direction) {
    const std::array<String, 3> axes { "yellow", "red", "blue" };
    int current = -1;
    for (int index = 0; index < 3; ++index) {
        if (axes[(size_t) index] == impl->keyboardMorphAxis) {
            current = index;
        }
    }
    for (int index = current < 0 ? (direction < 0 ? 2 : 0) : current + direction;
            index >= 0 && index < 3; index += direction) {
        if (selectableMorphAxis(axes[(size_t) index])) {
            return selectMorphAxis(axes[(size_t) index]);
        }
    }
    return current >= 0;
}

PrecisionSlider* EnvelopeEditorComponent::focusedMorphSlider() const {
    if (!selectableMorphAxis(impl->keyboardMorphAxis)) {
        return nullptr;
    }
    if (impl->keyboardMorphAxis == "yellow") {
        return &impl->yellowMorph.slider;
    }
    if (impl->keyboardMorphAxis == "red") {
        return &impl->redMorph.slider;
    }
    if (impl->keyboardMorphAxis == "blue") {
        return &impl->blueMorph.slider;
    }
    return nullptr;
}

void EnvelopeEditorComponent::updateKeyboardShortcutHint() {
    const String axis = focusedMorphAxis();
    if (axis.isEmpty()) {
        impl->keyboardShortcutHelp->hide();
        return;
    }

    const MorphControlLayout layout(editorControlBounds(), impl->presentation.getDimensionCount());
    impl->keyboardShortcutHelp->setAnchorBounds(layout.shortcutAnchor());
}

Rectangle<float> EnvelopeEditorComponent::editorControlBounds() const {
    const auto body = contentBounds();
    return MeshEditorLayout(body, MeshDimensionality::dimensions(node).axisCount()).controls();
}

void EnvelopeEditorComponent::excludePanelRenderRegions(Graphics& graphics) const {
    CurveExpandedEditorComponent::excludePanelRenderRegions(graphics);
    if (MeshDimensionality::dimensions(node).axisCount() > 0) {
        graphics.excludeClipRegion(morphSurfaceBounds().toNearestInt());
    }
}

Rectangle<float> EnvelopeEditorComponent::morphSurfaceBounds() const {
    const auto body = contentBounds();
    return MeshEditorLayout(body, MeshDimensionality::dimensions(node).axisCount()).surface();
}

Rectangle<float> EnvelopeEditorComponent::editorPanelBounds() const {
    const auto body = contentBounds();
    return MeshEditorLayout(body, MeshDimensionality::dimensions(node).axisCount()).curve();
}

MorphPosition EnvelopeEditorComponent::displayedMorphPosition() const {
    const MorphPosition local { (float) impl->yellowMorph.slider.getValue(),
            (float) impl->redMorph.slider.getValue(), (float) impl->blueMorph.slider.getValue() };
    return widget.effectiveMorphPosition().value_or(local);
}

void EnvelopeEditorComponent::paintEditor(Graphics& graphics) {
    const auto controls = editorControlBounds();
    const auto dimensions = MeshDimensionality::dimensions(node);
    const int selectedAxis = MorphDimensions::axes[(size_t) impl->viewAxis];
    const int surfaceAxis = dimensions.active(selectedAxis) ? selectedAxis : dimensions.primaryAxis();
    const MorphPosition effective = displayedMorphPosition();
    widget.prepareEnvelopeMorphSurface(surfaceAxis, effective);
    const MorphControlLayout layout(controls, dimensions.axisCount());
    const auto axes = impl->presentation.axes(effective, impl->viewAxis,
            impl->yellowLinked, impl->redLinked, impl->blueLinked);
    const auto guides = delegate != nullptr
            ? delegate->envelopeGuideLabels(widget.selectedEnvelopeGuideCubeIndex())
            : std::array<String, 6> {};
    const auto selection = widget.envelopeVertexPosition();
    TrimeshSidePanelRenderer::drawSidePanel(graphics, layout, axes, widget.morphPreviewVertices(),
            widget.selectedVertexParameters(), guides,
            impl->draggingParameter ? impl->parameterId : impl->feedbackProperty,
            selection.index, selection.count);
    for (int i = 0; i < 3; ++i) {
        const auto link = layout.link(i);
        if (!link.isEmpty()) {
            const auto& axis = axes[(size_t) i];
            paintMorphRailLink(graphics, link, axis.colour,
                    axis.linked, impl->hoveredLink == i, false);
        }
    }
    const String focusedAxis = focusedMorphAxis();
    if (focusedAxis.isNotEmpty()) {
        const int axis = focusedAxis == "yellow" ? 0 : focusedAxis == "red" ? 1 : 2;
        graphics.setColour(Colour(0xff8793a1).withAlpha(0.42f));
        graphics.drawRoundedRectangle(layout.keyboardFocus(axis), 5.f, 1.f);
        paintKeyboardFocusIndicator(graphics, layout.shortcutAnchor());
    }

    if (impl->mode.purpose() == EnvelopePurpose::Pitch) {
        auto pitchLabels = editorPanelBounds().removeFromRight(48.f);
        graphics.setColour(Colours::white.withAlpha(0.72f));
        graphics.setFont(11.f);
        graphics.drawText("+ pitch", pitchLabels.removeFromTop(18.f), Justification::centredRight);
        const auto neutral = pitchLabels.withY(pitchLabels.getCentreY() - 9.f).withHeight(18.f);
        graphics.drawText("neutral", neutral, Justification::centredRight);
        graphics.drawText(String::fromUTF8("− pitch"), pitchLabels.removeFromBottom(18.f), Justification::centredRight);
    }
}

void EnvelopeEditorComponent::renderOpenGL(float scaleFactor) {
    CurveExpandedEditorComponent::renderOpenGL(scaleFactor);
    if (MeshDimensionality::dimensions(node).axisCount() > 0) {
        widget.renderEnvelopeMorphSurface(morphSurfaceBounds().translated((float) getX(), (float) getY()), scaleFactor);
    }
}

void EnvelopeEditorComponent::layoutEditor() {
    if (auto* surface = widget.envelopeMorphSurfaceComponent()) {
        if (surface->getParentComponent() != this) {
            addAndMakeVisible(surface);
        }
        surface->setBounds(morphSurfaceBounds().toNearestInt());
        surface->setVisible(MeshDimensionality::dimensions(node).axisCount() > 0);
    }
    const auto controls = editorControlBounds();
    const auto header = MeshEditorLayout::headerLayout(getLocalBounds().toFloat());
    const MorphControlLayout layout(controls, MeshDimensionality::dimensions(node).axisCount());
    impl->dimensionSelector.setBounds(layout.dimensionsButton().toNearestInt());
    impl->dimensionSelector.toFront(false);
    const int centre = roundToInt(header.header.getCentreY());
    const int left = getWidth() < 950 ? 112 : 222;
    impl->purposeLabel.setBounds(left, centre - 12, 56, 24);
    impl->mode.setBounds(impl->purposeLabel.getRight() + 12, centre - 12,
            roundToInt(EnvelopeToolbarMetrics::purposeSelectorWidth),
            roundToInt(EnvelopeToolbarMetrics::purposeSelectorHeight));

    const auto dimensions = MeshDimensionality::dimensions(node);
    for (int axis = 0; axis < 3; ++axis) {
        auto& control = impl->morph(axis);
        const bool active = dimensions.active(MorphDimensions::axes[(size_t) axis]);
        control.label.setVisible(false);
        control.slider.setVisible(active);
        control.slider.setBounds(impl->presentation.morphSliderBounds(controls, axis).toNearestInt());
    }

    auto markerGroup = impl->presentation.markerGroupBounds(panelBoundsForAutomation()).toNearestInt();
    const int actionWidth = roundToInt(EnvelopeToolbarMetrics::controlWidth);
    impl->loop.setBounds(markerGroup.removeFromLeft(actionWidth));
    impl->sustain.setBounds(markerGroup.removeFromRight(actionWidth));
    impl->axisScale.setBounds(
            impl->presentation.axisScaleBounds(panelBoundsForAutomation()).toNearestInt());

    auto rangeGroup = impl->presentation.rangeGroupBounds(panelBoundsForAutomation()).toNearestInt();
    impl->fitVertical.setBounds(rangeGroup.removeFromLeft(actionWidth));
    impl->fullVertical.setBounds(rangeGroup.removeFromRight(actionWidth));
    updateKeyboardShortcutHint();
}

void EnvelopeEditorComponent::syncEditorFromNode() {
    const EnvelopePurpose purpose = envelopePurposeFor(node);
    const NodeParameterMap parameters(node);
    impl->enabled.setToggleState(
            parameters.boolValue("enabled", true),
            dontSendNotification);
    const auto dimensions = MeshDimensionality::dimensions(node);
    if (!dimensions.active(MorphDimensions::axes[(size_t) impl->viewAxis])) {
        impl->viewAxis = dimensions.axisCount() == 2 ? 1 : 0;
    }
    if (!impl->keyboardMorphAxis.isEmpty() && !selectableMorphAxis(impl->keyboardMorphAxis)) {
        impl->keyboardMorphAxis.clear();
        impl->keyboardShortcutHelp->hide();
    }
    impl->presentation.setDimensionCount(parameters.intValue("dimensionCount", 0));
    impl->dimensionSelector.setSelectedValue(parameters.stringValue("dimensionCount", "0"));
    if (!impl->morphDragAuthored.has_value()) {
        impl->yellowMorph.slider.setValue(parameters.floatValue("yellow", 0.f), dontSendNotification);
        impl->redMorph.slider.setValue(parameters.floatValue("red", 0.5f), dontSendNotification);
        impl->blueMorph.slider.setValue(parameters.floatValue("blue", 0.5f), dontSendNotification);
    }
    impl->mode.setPurpose(purpose);
    if (impl->linkNodeId != node.id) {
        impl->linkNodeId = node.id;
        impl->keyboardMorphAxis.clear();
        impl->yellowLinked = true;
        impl->redLinked = true;
        impl->blueLinked = true;
    }
    updateKeyboardShortcutHint();
    const bool logarithmic = parameters.boolValue("logarithmic", false);
    impl->axisScale.setLogarithmic(logarithmic, dontSendNotification);
    widget.setEnvelopeDimensions(MeshDimensionality::dimensions(node).axisCount(), impl->yellowLinked);
    widget.setEnvelopeAxisLinks(impl->redLinked, impl->blueLinked);
    widget.setEnvelopeLogarithmic(logarithmic);
    syncInteractionControls();
}

void EnvelopeEditorComponent::applyEditorStateToWidget() {
    widget.setControlValues(
            true,
            static_cast<float>(impl->redMorph.slider.getValue()),
            static_cast<float>(impl->blueMorph.slider.getValue()),
            static_cast<float>(impl->yellowMorph.slider.getValue()),
            0);
    widget.setEnvelopeDimensions(MeshDimensionality::dimensions(node).axisCount(), impl->yellowLinked);
    widget.setEnvelopeAxisLinks(impl->redLinked, impl->blueLinked);
    const EnvelopePurpose purpose = impl->mode.purpose();
    const bool enteringPitch = purpose == EnvelopePurpose::Pitch
            && (!impl->hasAppliedPurpose || impl->appliedPurpose != EnvelopePurpose::Pitch);
    widget.setEnvelopeBipolar(purpose == EnvelopePurpose::Pitch);
    widget.setEnvelopeLogarithmic(
            envelopePurposeAllowsLogarithmic(purpose)
                    && impl->axisScale.isLogarithmic());
    impl->axisScale.setEnabled(envelopePurposeAllowsLogarithmic(purpose));
    impl->axisScale.setVisible(purpose == EnvelopePurpose::Volume);
    if (enteringPitch) {
        widget.fitEnvelopeVerticalRange();
    }
    impl->appliedPurpose = purpose;
    impl->hasAppliedPurpose = true;
}

bool EnvelopeEditorComponent::editorInteractionIsSessionOnly(Point<float> position) const {
    const auto controls = editorControlBounds();
    const MorphControlLayout layout(controls, impl->presentation.getDimensionCount());
    if (layout.vertexStep(-1).contains(position) || layout.vertexStep(1).contains(position)) {
        return true;
    }
    for (int axis = 0; axis < 3; ++axis) {
        if (impl->presentation.axisBounds(controls, axis).contains(position)
                || (impl->presentation.linkBounds(controls, axis).contains(position))) {
            return true;
        }
    }
    const auto parameters = widget.selectedVertexParameters();
    for (int index = 0; index < (int) parameters.size(); ++index) {
        if (!parameters[(size_t) index].enabled
                || !TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameters[(size_t) index].id)) {
            continue;
        }
        const auto row = impl->presentation.vertexParameterRowBounds(controls, parameters[(size_t) index].id);
        if (TrimeshSidePanelRenderer::vertexParameterGuideBounds(row).contains(position)) {
            return true;
        }
    }
    return false;
}

std::vector<NodeParameter> EnvelopeEditorComponent::editorControls() const {
    std::vector<NodeParameter> result;
    const EnvelopePurpose purpose = impl->mode.purpose();
    addEditorParameter(result, node, "dimensionCount", "Curve morphing",
            retainedEditorParameter(node, "dimensionCount", "0"));
    addEditorParameter(
            result,
            node,
            "enabled",
            "Enabled",
            impl->enabled.getToggleState() ? "1" : "0");
    addEditorParameter(
            result,
            node,
            "purpose",
            "Purpose",
            envelopePurposeToString(purpose));
    addEditorParameter(
            result,
            node,
            "logarithmic",
            "Logarithmic",
            envelopePurposeAllowsLogarithmic(purpose)
                    && impl->axisScale.isLogarithmic() ? "1" : "0");
    addEditorParameter(
            result,
            node,
            "declick",
            "Declick",
            retainedEditorParameter(node, "declick", "0"));
    addEditorParameter(result, node, "yellow", "Yellow Morph", String(impl->yellowMorph.slider.getValue()));
    addEditorParameter(result, node, "red", "Red Morph", String(impl->redMorph.slider.getValue()));
    addEditorParameter(result, node, "blue", "Blue Morph", String(impl->blueMorph.slider.getValue()));
    addEditorParameter(result, node, "level", "Level", retainedEditorParameter(node, "level", "1"));
    return result;
}

void EnvelopeEditorComponent::appendEditorAutomation(DynamicObject& state) const {
    const auto controls = editorControlBounds();
    const MorphControlLayout layout(controls, impl->presentation.getDimensionCount());
    const auto selection = widget.envelopeVertexPosition();
    state.setProperty("vertexIndex", selection.index);
    state.setProperty("vertexCount", selection.count);
    state.setProperty("previousVertexBounds", editorBoundsToVar(layout.vertexStep(-1)));
    state.setProperty("nextVertexBounds", editorBoundsToVar(layout.vertexStep(1)));
    state.setProperty("morphRulerBounds", editorBoundsToVar(EnvelopeMorphSurfacePreview::rulerBounds(morphSurfaceBounds())));
    const Rectangle<float> redFocus = impl->presentation.keyboardFocusBounds(controls, 1);
    const Rectangle<float> blueFocus = impl->presentation.keyboardFocusBounds(controls, 2);
    state.setProperty("dimensionCount", impl->presentation.getDimensionCount());
    state.setProperty("morphSurfaceBounds", editorBoundsToVar(morphSurfaceBounds()));
    state.setProperty("yellowMorph", impl->yellowMorph.slider.getValue());
    state.setProperty("redMorph", impl->redMorph.slider.getValue());
    state.setProperty("enabled", impl->enabled.getToggleState());
    state.setProperty("blueMorph", impl->blueMorph.slider.getValue());
    const MorphPosition displayed = displayedMorphPosition();
    state.setProperty("displayYellowMorph", (float) displayed.time);
    state.setProperty("displayRedMorph", (float) displayed.red);
    state.setProperty("displayBlueMorph", (float) displayed.blue);
    const MorphSpaceLayout space(impl->presentation.planeBounds(controls), MeshDimensionality::dimensions(node));
    const auto cursor = space.project(displayed.red, displayed.blue, displayed.time);
    auto* cursorState = new DynamicObject();
    cursorState->setProperty("x", cursor.x);
    cursorState->setProperty("y", cursor.y);
    state.setProperty("morphCursor", cursorState);
    Array<var> primaryAxes;
    for (int axis = 0; axis < 3; ++axis) {
        const auto bounds = impl->presentation.axisBounds(controls, axis);
        if (!bounds.isEmpty()) {
            auto* button = new DynamicObject();
            button->setProperty("id", axis == 0 ? "yellow" : axis == 1 ? "red" : "blue");
            button->setProperty("bounds", editorBoundsToVar(bounds));
            button->setProperty("selected", impl->viewAxis == axis);
            primaryAxes.add(button);
        }
    }
    state.setProperty("primaryAxisButtons", primaryAxes);
    if (const auto effective = widget.effectiveMorphPosition()) {
        state.setProperty("effectiveYellowMorph", (float) effective->time);
        state.setProperty("effectiveRedMorph", (float) effective->red);
        state.setProperty("effectiveBlueMorph", (float) effective->blue);
    }
    state.setProperty("yellowLinked", impl->yellowLinked);
    state.setProperty("redLinked", impl->redLinked);
    state.setProperty("blueLinked", impl->blueLinked);
    state.setProperty("focusedMorphAxis", focusedMorphAxis());
    state.setProperty(
            "redMorphKeyboardIconBounds",
            editorBoundsToVar(keyboardFocusIndicatorBounds(layout.shortcutAnchor())));
    state.setProperty(
            "blueMorphKeyboardIconBounds",
            editorBoundsToVar(keyboardFocusIndicatorBounds(layout.shortcutAnchor())));
    state.setProperty(
            "redMorphKeyboardFocusBounds",
            editorBoundsToVar(redFocus));
    state.setProperty(
            "blueMorphKeyboardFocusBounds",
            editorBoundsToVar(blueFocus));
    state.setProperty("viewAxis", impl->viewAxis);
    state.setProperty("modeLabel", "Purpose");
    state.setProperty("mode", envelopePurposeLabel(impl->mode.purpose()));
    state.setProperty("purpose", envelopePurposeLabel(impl->mode.purpose()));
    state.setProperty(
            "polarity",
            impl->mode.purpose() == EnvelopePurpose::Pitch
                    ? "bipolar"
                    : "unipolar");
    state.setProperty("logarithmic", impl->axisScale.isLogarithmic());
    state.setProperty(
            "morphGroupLabelBounds",
            editorBoundsToVar(impl->presentation.morphGroupLabelBounds(controls)));
    state.setProperty(
            "morphPlaneGroupLabelBounds",
            editorBoundsToVar(impl->presentation.planeGroupLabelBounds(controls)));
    state.setProperty(
            "morphPlaneBounds",
            editorBoundsToVar(impl->presentation.planeBounds(controls)));
    state.setProperty(
            "axisGroupLabelBounds",
            editorBoundsToVar(impl->presentation.axisGroupLabelBounds(controls)));
    const int firstAxis = impl->presentation.getDimensionCount() == 2 ? 1 : 0;
    const auto link = layout.link(firstAxis);
    state.setProperty("linkGroupLabelBounds", editorBoundsToVar(
            TrimeshSidePanelRenderer::morphColumnHeaderBounds(link, layout.row(firstAxis))));
    state.setProperty("yellowLinkBounds", editorBoundsToVar(impl->presentation.linkBounds(controls, 0)));
    state.setProperty("morphInputBounds", editorBoundsToVar(impl->presentation.morphInputBounds(controls)));
    state.setProperty(
            "redLinkBounds",
            editorBoundsToVar(impl->presentation.linkBounds(controls, 1)));
    state.setProperty(
            "blueLinkBounds",
            editorBoundsToVar(impl->presentation.linkBounds(controls, 2)));
    state.setProperty(
            "modeBounds",
            editorBoundsToVar(impl->mode.getBounds().toFloat()));
    state.setProperty(
            "purposeBounds",
            editorBoundsToVar(impl->mode.getBounds().toFloat()));
    state.setProperty(
            "purposeLabelBounds",
            editorBoundsToVar(impl->purposeLabel.getBounds().toFloat()));
    Array<var> modeOptions;
    for (const EnvelopePurpose purpose : kEnvelopePurposes) {
        auto* option = new DynamicObject();
        option->setProperty("id", envelopePurposeToString(purpose));
        option->setProperty("label", envelopePurposeLabel(purpose));
        option->setProperty("selected", impl->mode.purpose() == purpose);
        option->setProperty("hovered", impl->mode.isOptionHovered(purpose));
        option->setProperty(
                "bounds",
                editorBoundsToVar(impl->mode.optionBounds(purpose)
                        .translated(
                                static_cast<float>(impl->mode.getX()),
                                static_cast<float>(impl->mode.getY()))));
        option->setProperty(
                "labelBounds",
                editorBoundsToVar(impl->mode.optionLabelBounds(purpose)
                        .translated(
                                static_cast<float>(impl->mode.getX()),
                                static_cast<float>(impl->mode.getY()))));
        modeOptions.add(option);
    }
    state.setProperty("modeOptions", modeOptions);
    state.setProperty(
            "blueMorphBounds",
            editorBoundsToVar(impl->blueMorph.slider.getBounds().toFloat()));
    state.setProperty(
            "actionIconsVector",
            impl->loop.hasIcon()
                    && impl->sustain.hasIcon()
                    && impl->fitVertical.hasIcon()
                    && impl->fullVertical.hasIcon());
    state.setProperty(
            "markerGroupBounds",
            editorBoundsToVar(impl->presentation.markerGroupBounds(panelBoundsForAutomation())));
    state.setProperty("loopBounds", editorBoundsToVar(impl->loop.getBounds().toFloat()));
    state.setProperty("sustainBounds", editorBoundsToVar(impl->sustain.getBounds().toFloat()));
    const auto actionIconBounds = [](const EnvelopeActionButton& button) {
        return button.iconCanvasBounds().translated(
                static_cast<float>(button.getX()),
                static_cast<float>(button.getY()));
    };
    state.setProperty(
            "loopIconBounds",
            editorBoundsToVar(actionIconBounds(impl->loop)));
    state.setProperty(
            "sustainIconBounds",
            editorBoundsToVar(actionIconBounds(impl->sustain)));
    state.setProperty("loopEnabled", impl->loop.isEnabled());
    state.setProperty("sustainEnabled", impl->sustain.isEnabled());
    state.setProperty("loopSelected", impl->loop.getToggleState());
    state.setProperty("sustainSelected", impl->sustain.getToggleState());
    state.setProperty("loopTooltip", impl->loop.getTooltip());
    state.setProperty("sustainTooltip", impl->sustain.getTooltip());
    state.setProperty("axisScaleVisible", impl->axisScale.isVisible());
    state.setProperty(
            "axisScaleBounds",
            editorBoundsToVar(impl->axisScale.getBounds().toFloat()));
    state.setProperty(
            "linearAxisScaleBounds",
            editorBoundsToVar(impl->axisScale.optionBounds(false)
                    .translated(
                            static_cast<float>(impl->axisScale.getX()),
                            static_cast<float>(impl->axisScale.getY()))));
    state.setProperty(
            "logarithmicAxisScaleBounds",
            editorBoundsToVar(impl->axisScale.optionBounds(true)
                    .translated(
                            static_cast<float>(impl->axisScale.getX()),
                            static_cast<float>(impl->axisScale.getY()))));
    Array<var> axisScaleOptions;
    for (bool logarithmic : { false, true }) {
        auto* option = new DynamicObject();
        option->setProperty("label", logarithmic ? "Logarithmic" : "Linear");
        option->setProperty("selected", impl->axisScale.isLogarithmic() == logarithmic);
        option->setProperty(
                "bounds",
                editorBoundsToVar(impl->axisScale.optionBounds(logarithmic)
                        .translated(
                                static_cast<float>(impl->axisScale.getX()),
                                static_cast<float>(impl->axisScale.getY()))));
        option->setProperty(
                "diagramBounds",
                editorBoundsToVar(impl->axisScale.optionDiagramBounds(logarithmic)
                        .translated(
                                static_cast<float>(impl->axisScale.getX()),
                                static_cast<float>(impl->axisScale.getY()))));
        axisScaleOptions.add(option);
    }
    state.setProperty("axisScaleOptions", axisScaleOptions);
    state.setProperty(
            "rangeGroupBounds",
            editorBoundsToVar(impl->presentation.rangeGroupBounds(panelBoundsForAutomation())));
    state.setProperty(
            "fitVerticalBounds",
            editorBoundsToVar(impl->fitVertical.getBounds().toFloat()));
    state.setProperty(
            "fitVerticalIconBounds",
            editorBoundsToVar(actionIconBounds(impl->fitVertical)));
    state.setProperty(
            "fullVerticalBounds",
            editorBoundsToVar(impl->fullVertical.getBounds().toFloat()));
    state.setProperty(
            "fullVerticalIconBounds",
            editorBoundsToVar(actionIconBounds(impl->fullVertical)));
    state.setProperty(
            "vertexParameterBounds",
            editorBoundsToVar(impl->presentation.vertexBounds(controls)));
    state.setProperty("guideControlsVisible", true);
    state.setProperty("selectedGuideCubeIndex", widget.selectedEnvelopeGuideCubeIndex());
    const auto guideLabels = delegate != nullptr
            ? delegate->envelopeGuideLabels(widget.selectedEnvelopeGuideCubeIndex())
            : std::array<String, 6> {};
    Array<var> encodedGuideLabels;
    for (const auto& label : guideLabels) {
        encodedGuideLabels.add(label);
    }
    state.setProperty("guideLabels", encodedGuideLabels);
    Array<var> parameterRails;
    const auto parameters = widget.selectedVertexParameters();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        const auto row = impl->presentation.vertexParameterRowBounds(
                controls, parameters[(size_t) index].id);
        auto* rail = new DynamicObject();
        rail->setProperty("id", parameters[static_cast<size_t>(index)].id);
        rail->setProperty("enabled", parameters[(size_t) index].enabled);
        rail->setProperty("bounds", editorBoundsToVar(
                MorphControlLayout::vertexRail(row)));
        const bool guides = TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameters[(size_t) index].id);
        rail->setProperty("guideBounds", editorBoundsToVar(guides
                ? TrimeshSidePanelRenderer::vertexParameterGuideBounds(row) : Rectangle<float>()));
        rail->setProperty("guideGainBounds", editorBoundsToVar(guides
                ? TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(row) : Rectangle<float>()));
        parameterRails.add(rail);
    }
    state.setProperty("vertexParameterRails", parameterRails);
    state.setProperty("propertyFeedback", impl->draggingParameter ? impl->parameterId : impl->feedbackProperty);
}

bool EnvelopeEditorComponent::editorMouseMove(Point<float> position) {
    const auto controls = editorControlBounds();
    if (EnvelopeMorphSurfacePreview::rulerBounds(morphSurfaceBounds()).contains(position)) {
        setMouseCursor(MouseCursor::UpDownResizeCursor);
        return true;
    }
    const MorphControlLayout layout(controls, impl->presentation.getDimensionCount());
    const bool cube = impl->presentation.getDimensionCount() == 3;
    const MorphSpaceLayout space(impl->presentation.planeBounds(controls), MorphDimensions(3));
    bool interactive = cube ? space.cubeFaceAt(position) >= 0
            : impl->presentation.morphInputBounds(controls).contains(position);
    for (int axis = 0; axis < 3; ++axis) {
        interactive = interactive || impl->presentation.axisBounds(controls, axis).contains(position);
    }

    interactive = updatePropertyFeedback(position) || interactive
            || layout.vertexStep(-1).contains(position) || layout.vertexStep(1).contains(position);
    setMouseCursor(interactive ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    return interactive;
}

bool EnvelopeEditorComponent::updatePropertyFeedback(Point<float> position) {
    const auto controls = editorControlBounds();
    int hoveredLink = -1;
    for (int axis = 0; axis < 3; ++axis) {
        if (impl->presentation.linkBounds(controls, axis).contains(position)) {
            hoveredLink = axis;
        }
    }
    if (impl->hoveredLink != hoveredLink) {
        impl->hoveredLink = hoveredLink;
        requestRepaint();
    }
    bool interactive = hoveredLink >= 0;
    String feedback;
    const auto parameters = widget.selectedVertexParameters();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        const auto& parameter = parameters[(size_t) index];
        if (!parameter.enabled) {
            continue;
        }
        const bool guides = TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameter.id);
        const auto row = impl->presentation.vertexParameterRowBounds(controls, parameter.id);
        const auto rail = MorphControlLayout::vertexRail(row);
        if (row.contains(position)) {
            feedback = guides && TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(row).contains(position)
                    ? "guideGain." + parameter.id.fromLastOccurrenceOf(".", false, false) : parameter.id;
        }

        interactive = interactive
                || (!parameters[(size_t) index].guideOnly
                        && rail.expanded(5.f, 8.f).contains(position))
                || (guides && (TrimeshSidePanelRenderer::vertexParameterGuideBounds(row).contains(position)
                        || TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(row).contains(position)));
    }
    if (impl->feedbackProperty != feedback) {
        impl->feedbackProperty = feedback;
        requestRepaint();
    }
    return interactive;
}

bool EnvelopeEditorComponent::editorMouseDown(Point<float> position) {
    impl->draggingMorph = false;
    impl->draggingRuler = false;
    impl->cubeFace = -1;
    impl->draggingParameter = false;
    impl->parameterId.clear();
    const auto controls = editorControlBounds();

    const MorphControlLayout layout(controls, impl->presentation.getDimensionCount());
    for (int direction : { -1, 1 }) {
        if (layout.vertexStep(direction).contains(position)) {
            const auto selection = widget.envelopeVertexPosition();
            widget.selectEnvelopeVertex(selection.index + direction);
            syncInteractionControls();
            requestRepaint();
            return true;
        }
    }
    impl->draggingRuler = EnvelopeMorphSurfacePreview::rulerBounds(morphSurfaceBounds()).contains(position);
    if (impl->draggingRuler) {
        beginMorphGesture();
        impl->draggingMorph = true;
        return dragMorph(position);
    }
    if (handleAxisMouseDown(position, controls)) {
        return true;
    }
    if (handleVertexParameterMouseDown(position, controls)) {
        return true;
    }
    if (impl->presentation.getDimensionCount() == 3) {
        const MorphSpaceLayout space(impl->presentation.planeBounds(controls), MorphDimensions(3));
        impl->cubeFace = space.cubeFaceAt(position);
        if (impl->cubeFace >= 0) {
            beginMorphGesture();
            impl->draggingMorph = true;
            impl->cubeDragOrigin = position;
            for (int axis = 0; axis < 3; ++axis) {
                impl->cubeDragInitial[(size_t) axis] =
                        impl->morphDragEffective[MorphDimensions::axes[(size_t) axis]].getTargetValue();
            }
            return true;
        }
        return false;
    }
    const auto plane = impl->presentation.morphInputBounds(controls);
    if (plane.contains(position)) {
        beginMorphGesture();
        impl->draggingMorph = true;
        return editorMouseDrag(position);
    }
    return false;
}

bool EnvelopeEditorComponent::handleAxisMouseDown(
        Point<float> position,
        Rectangle<float> controls) {
    for (int axis = 0; axis < 3; ++axis) {
        if (impl->presentation.axisBounds(controls, axis).contains(position)) {
            rememberMorphFocus(axis == 0 ? "yellow" : axis == 1 ? "red" : "blue");
            impl->viewAxis = axis;
            requestRepaint();
            return true;
        }
        if (impl->presentation.linkBounds(controls, axis).contains(position)) {
            rememberMorphFocus(axis == 0 ? "yellow" : axis == 1 ? "red" : "blue");
            bool& linked = impl->linked(axis);
            linked = !linked;
            widget.setEnvelopeDimensions(MeshDimensionality::dimensions(node).axisCount(), impl->yellowLinked);
            widget.setEnvelopeAxisLinks(impl->redLinked, impl->blueLinked);
            requestRepaint();
            return true;
        }
    }
    return false;
}

bool EnvelopeEditorComponent::handleVertexParameterMouseDown(
        Point<float> position,
        Rectangle<float> controls) {
    const auto parameters = widget.selectedVertexParameters();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        const auto row = impl->presentation.vertexParameterRowBounds(controls, parameters[(size_t) index].id);
        const auto& parameter = parameters[(size_t) index];
        if (!parameter.enabled) {
            continue;
        }
        const bool guides = TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameter.id);
        const String field = parameter.id.fromLastOccurrenceOf(".", false, false);
        const auto guideBox = TrimeshSidePanelRenderer::vertexParameterGuideBounds(row);
        if (guides && guideBox.contains(position)) {
            if (delegate != nullptr && widget.selectedEnvelopeGuideCubeIndex() >= 0) {
                delegate->showEnvelopeGuideAttachmentMenu(
                        field,
                        localAreaToGlobal(guideBox.toNearestInt()));
            }
            return true;
        }
        const auto gainBox = TrimeshSidePanelRenderer::vertexParameterGuideGainBounds(row);
        if (guides && gainBox.contains(position) && widget.selectedEnvelopeGuideCubeIndex() >= 0) {
            impl->parameterId = "guideGain." + field;
            impl->draggingParameter = true;
            impl->guideGainDragStartY = position.y;
            impl->guideGainDragStartValue = parameter.guideGain;
            return true;
        }
        const auto rail = MorphControlLayout::vertexRail(row);
        if (!parameter.guideOnly && rail.expanded(5.f, 8.f).contains(position)) {
            impl->parameterId = parameter.id;
            impl->draggingParameter = true;
            const float value = jlimit(0.f, 1.f, (position.x - rail.getX()) / rail.getWidth());
            if (parameter.value != value
                    && widget.setSelectedVertexParameter(impl->parameterId, value)) {
                publishCurrentState();
            }
            return true;
        }
    }
    return false;
}

bool EnvelopeEditorComponent::editorMouseDrag(Point<float> position) {
    if (impl->draggingMorph) {
        return dragMorph(position);
    }
    if (!impl->draggingParameter) {
        return false;
    }
    return dragVertexParameter(position);
}

bool EnvelopeEditorComponent::dragMorph(Point<float> position) {
    if (impl->draggingRuler) {
        const float value = widget.envelopeMorphValueAtY(position.y - morphSurfaceBounds().getY());
        if (setLocalMorphValue(impl->viewAxis, value)) {
            publishCurrentState();
        }
        return true;
    }
    if (impl->cubeFace >= 0) {
        const MorphSpaceLayout space(impl->presentation.planeBounds(editorControlBounds()), MorphDimensions(3));
        const auto next = space.dragCubeFace(impl->cubeFace,
                position - impl->cubeDragOrigin, impl->cubeDragInitial);
        bool changed = false;
        for (const int axis : MorphSpaceLayout::cubeFaceAxes(impl->cubeFace)) {
            changed = setLocalMorphValue(axis, next[(size_t) axis]) || changed;
        }
        if (changed) {
            publishCurrentState();
        }
        return true;
    }
    const MorphSpaceLayout space(impl->presentation.planeBounds(editorControlBounds()),
            MeshDimensionality::dimensions(node));
    const auto coordinates = space.reducedCoordinates(position);
    const bool oneDimension = impl->presentation.getDimensionCount() == 1;
    bool changed = setLocalMorphValue(oneDimension ? 0 : 1, coordinates.x);
    if (!oneDimension) {
        changed = setLocalMorphValue(2, coordinates.y) || changed;
    }
    if (changed) {
        publishCurrentState();
    }
    return true;
}

bool EnvelopeEditorComponent::dragVertexParameter(Point<float> position) {
    const auto parameters = widget.selectedVertexParameters();
    const auto controls = editorControlBounds();
    for (int index = 0; index < static_cast<int>(parameters.size()); ++index) {
        const auto& parameter = parameters[(size_t) index];
        const String guideGainId = "guideGain."
                + parameter.id.fromLastOccurrenceOf(".", false, false);
        if (!parameter.enabled || (parameter.id != impl->parameterId && guideGainId != impl->parameterId)
                || (guideGainId == impl->parameterId
                        && !TrimeshSidePanelRenderer::showsGuideControlsForParameter(parameter.id))) {
            continue;
        }
        const auto row = impl->presentation.vertexParameterRowBounds(
                controls, parameters[(size_t) index].id);
        if (impl->parameterId == guideGainId) {
            const float value = jlimit(
                    0.f,
                    1.f,
                    impl->guideGainDragStartValue
                            + (impl->guideGainDragStartY - position.y) / 120.f);
            if (parameter.guideGain != value
                    && widget.setSelectedVertexParameter(impl->parameterId, value)) {
                publishCurrentState();
            }
            return true;
        }
        const auto rail = MorphControlLayout::vertexRail(row);
        const float value = jlimit(0.f, 1.f, (position.x - rail.getX()) / rail.getWidth());
        if (parameters[static_cast<size_t>(index)].value != value
                && widget.setSelectedVertexParameter(impl->parameterId, value)) {
            publishCurrentState();
        }
        return true;
    }
    return false;
}

void EnvelopeEditorComponent::editorMouseUp() {
    impl->morphDragAuthored.reset();
    impl->draggingMorph = false;
    impl->draggingRuler = false;
    impl->cubeFace = -1;
    impl->draggingParameter = false;
    impl->parameterId.clear();
}

void EnvelopeEditorComponent::syncInteractionControls() {
    const bool hasSelectedVertex = widget.hasSingleSelectedEnvelopeVertex();
    impl->loop.setEnabled(hasSelectedVertex);
    impl->sustain.setEnabled(hasSelectedVertex);
    impl->loop.setTooltip(hasSelectedVertex
            ? "Toggle selected vertex as loop start"
            : "Select one envelope vertex to set the loop start");
    impl->sustain.setTooltip(hasSelectedVertex
            ? "Toggle selected vertex as sustain point"
            : "Select one envelope vertex to set the sustain point");
    impl->loop.setToggleState(
            hasSelectedVertex && widget.selectedEnvelopeMarkerState(true),
            dontSendNotification);
    impl->sustain.setToggleState(
            hasSelectedVertex && widget.selectedEnvelopeMarkerState(false),
            dontSendNotification);
}

}
