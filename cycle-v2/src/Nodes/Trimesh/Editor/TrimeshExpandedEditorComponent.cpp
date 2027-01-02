#include "Nodes/Trimesh/Editor/TrimeshExpandedEditorComponent.h"

#include <UI/HeadingFont.h>
#include <utility>

#include "Graph/MeshDimensionality.h"
#include "Graph/NodeParameterMap.h"
#include "UI/Editors/MeshDimensionOptions.h"
#include "Nodes/Trimesh/Model/TrimeshMorphValue.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/EditorChromeLayout.h"
#include "UI/Editors/PropertyControls.h"

namespace CycleV2 {

namespace {

const Colour kText { 0xffe2e8ef };
using SelectorStyle = PropertySegmentedSelector::Style;

EmbeddedEditorHeaderLayout headerLayoutFor(Rectangle<float> panel) {
    auto layout = embeddedEditorHeaderLayout(panel, true);
    const float y = panel.getY() + TrimeshLayout::headerHeight * 0.5f;
    layout.header.setHeight(TrimeshLayout::headerHeight);
    layout.title.setY(y - layout.title.getHeight() * 0.5f);
    layout.close.setY(y - layout.close.getHeight() * 0.5f);
    layout.enabled.setY(y - layout.enabled.getHeight() * 0.5f);
    return layout;
}

String layerTitle(const Node& node) {
    const auto id = node.id;
    for (const String prefix : { "time", "magnitude", "phase" }) {
        if (id.startsWithIgnoreCase(prefix + "Layer") && id.getTrailingIntValue() > 0) {
            return prefix.substring(0, 1).toUpperCase() + prefix.substring(1)
                    + " " + String(id.getTrailingIntValue());
        }
    }
    return node.subtitle.isNotEmpty() ? node.subtitle : id;
}

std::vector<PropertySegmentOption> signalTypeOptions() {
    return {
            { "Time", "time", "trimeshEditor.signalType.time",
                    "Emit a time-domain waveform" },
            { "Magnitude", "spectralMagnitude", "trimeshEditor.signalType.spectralMagnitude",
                    "Emit spectral magnitudes" },
            { "Phase", "spectralPhase", "trimeshEditor.signalType.spectralPhase",
                    "Emit spectral phase" }
    };
}

std::vector<PropertySegmentOption> polarityOptions() {
    return {
            { "Unipolar", "unipolar", "trimeshEditor.polarity.unipolar",
                    "Start at zero at the bottom of the curve" },
            { "Bipolar", "bipolar", "trimeshEditor.polarity.bipolar",
                    "Use the middle of the curve as the neutral point" }
    };
}

std::vector<PropertySegmentOption> magnitudeModeOptions() {
    return {
            { "Additive", "spectrum", "trimeshEditor.magnitudeMode.spectrum",
                    "Generate harmonics to add to the spectrum. In bipolar mode the midpoint adds nothing." },
            { "Filter", "filter", "trimeshEditor.magnitudeMode.filter",
                    "Attenuate existing harmonics. In bipolar mode the midpoint passes them unchanged "
                    "and higher values boost them." }
    };
}

std::vector<PropertySegmentOption> phaseModeOptions() {
    return {
            { "Absolute", "absolute", "trimeshEditor.phaseMode.absolute",
                    "Use the curve as a phase offset" },
            { "Velocity", "velocity", "trimeshEditor.phaseMode.velocity",
                    "Accumulate the curve as phase turns per second" }
    };
}

}

TrimeshExpandedEditorComponent::TrimeshExpandedEditorComponent(TrimeshWidget& targetWidget) :
        widget      (targetWidget)
    ,   controls    (targetWidget)
    ,   dimensionSelector(meshDimensionOptions(), Amaranth::headingFont(13.5f))
    ,   signalTypeSelector(signalTypeOptions(), Amaranth::headingFont(14.f))
    ,   polaritySelector(polarityOptions(), Amaranth::headingFont(14.f), SelectorStyle::Underlined)
    ,   magnitudeModeSelector(magnitudeModeOptions(), Amaranth::headingFont(14.f), SelectorStyle::Underlined)
    ,   phaseModeSelector(phaseModeOptions(), Amaranth::headingFont(14.f), SelectorStyle::Underlined) {
    setOpaque(false);
    setName("TrimeshExpandedEditor");
    setInterceptsMouseClicks(true, true);
    addAndMakeVisible(controls);
    dimensionSelector.setComponentID("trimeshEditor.dimensions");
    dimensionSelector.onChange = [this](const String& count) {
        if (delegate != nullptr) {
            delegate->setTrimeshDimensionCount(count.getIntValue());
        }
    };
    dimensionSelector.setHoverMessageProvider([this](const String& target) {
        return meshDimensionTooltip(NodeParameterMap(node).intValue("dimensionCount", 0), target.getIntValue());
    });
    addAndMakeVisible(dimensionSelector);
    enabled.setComponentID("trimeshEditor.enabled");
    enabled.onClick = [this] {
        if (delegate != nullptr) {
            delegate->setTrimeshEnabled(enabled.getToggleState());
        }
    };
    addAndMakeVisible(enabled);
    const auto bindChoice = [this](PropertySegmentedSelector& selector,
            String id, String label, String fallback) {
        selector.setComponentID("trimeshEditor." + id);
        selector.onChange = [this, &selector, id, label, fallback](const String& value) {
            if (delegate == nullptr || !delegate->setTrimeshSignalChoice(id, label, value)) {
                selector.setSelectedValue(NodeParameterMap(node).stringValue(id, fallback));
            }
            updateSignalControls();
        };
        addAndMakeVisible(selector);
    };
    bindChoice(signalTypeSelector, "signalType", "Signal Type", "time");
    bindChoice(polaritySelector, "polarity", "Polarity", "unipolar");
    bindChoice(magnitudeModeSelector, "magnitudeMode", "Magnitude Mode", "spectrum");
    bindChoice(phaseModeSelector, "phaseMode", "Phase Mode", "absolute");
    widget.setExpandedPanelHostDelegate(this);
}

TrimeshExpandedEditorComponent::~TrimeshExpandedEditorComponent() {
    cancelMorphControlEdit();
    widget.setMorphControlPreview(std::nullopt);
    widget.setMorphEditGestureActive(false);
    widget.clearExpandedPanelHostDelegate(this);
}

void TrimeshExpandedEditorComponent::setDelegate(TrimeshExpandedEditorDelegate* nextDelegate) {
    delegate = nextDelegate;
    controls.setDelegate(this);
}

Rectangle<float> TrimeshExpandedEditorComponent::morphDiagramBounds() const {
    return widget.morphDiagramBounds(contentBounds());
}

void TrimeshExpandedEditorComponent::setNode(const Node& nextNode) {
    node = nextNode;
    const NodeParameterMap parameters(node);
    dimensionSelector.setSelectedValue(parameters.stringValue("dimensionCount", "0"));
    enabled.setToggleState(parameters.boolValue("enabled", true), dontSendNotification);
    signalTypeSelector.setSelectedValue(parameters.stringValue("signalType", "time"));
    polaritySelector.setSelectedValue(parameters.stringValue("polarity", "unipolar"));
    magnitudeModeSelector.setSelectedValue(parameters.stringValue("magnitudeMode", "spectrum"));
    phaseModeSelector.setSelectedValue(parameters.stringValue("phaseMode", "absolute"));
    if (!widget.isMeshEditGestureActive()) {
        updatePanelHosts();
    }
    updateControlsHost();
    updateSignalControls();
    repaint();
}

void TrimeshExpandedEditorComponent::setGuideAttachmentLabels(std::array<String, 6> labels) {
    widget.setGuideAttachmentLabels(std::move(labels));
    repaint();
}

void TrimeshExpandedEditorComponent::setDisplayDomain(PortDomain domain) {
    setRenderProfile(TrimeshRenderProfile::fromDomain(domain));
}

void TrimeshExpandedEditorComponent::setRenderProfile(TrimeshRenderProfile profile) {
    const bool parameterChanged = renderProfile.getSliceStyle().isSpectral() != profile.getSliceStyle().isSpectral();
    renderProfile = profile;
    widget.setRenderProfile(profile);
    if (parameterChanged) {
        controls.refreshHitRegions();
    }
    updateSignalControls();
    repaint();
}

void TrimeshExpandedEditorComponent::renderOpenGL(float scaleFactor) {
    if (node.kind != NodeKind::TrilinearMesh) {
        return;
    }

    widget.setRenderProfile(renderProfile);
    widget.renderExpandedPanelsOpenGL(
            node,
            contentBounds().translated((float) getX(), (float) getY()),
            scaleFactor);
}

bool TrimeshExpandedEditorComponent::showsOutputScale() const {
    return controls.getOutputScaleSliderCount() == 1;
}

float TrimeshExpandedEditorComponent::spectralRangeValue() const {
    return NodeParameterMap(node).floatValue("range", 0.5f);
}

float TrimeshExpandedEditorComponent::outputScaleValue() const {
    return NodeParameterMap(node).floatValue(outputScaleParameterId(), 0.5f);
}

String TrimeshExpandedEditorComponent::outputScaleParameterId() const {
    return renderProfile.getSliceStyle().isSpectral() ? "range" : "gain";
}

void TrimeshExpandedEditorComponent::paint(Graphics& g) {
    Rectangle<float> panel = getLocalBounds().toFloat();
    const Rectangle<float> content = contentBounds();
    const Rectangle<int> gridHole = TrimeshWidget::expandedGridPanelContentBounds(content, NodeParameterMap(node).intValue("dimensionCount", 0)).toNearestInt();
    const Rectangle<int> waveHole = TrimeshWidget::expandedWavePanelContentBounds(content, NodeParameterMap(node).intValue("dimensionCount", 0)).toNearestInt();

    g.saveState();
    g.excludeClipRegion(gridHole);
    g.excludeClipRegion(waveHole);
    g.setColour(Colours::black.withAlpha(0.38f));
    g.fillRoundedRectangle(
            panel.translated(0.f, 10.f),
            CanvasChromeMetrics::panelCornerRadius);
    g.setColour(Colour(0xff141a21));
    g.fillRoundedRectangle(panel, CanvasChromeMetrics::panelCornerRadius);
    g.restoreState();

    const auto headerLayout = headerLayoutFor(panel);
    const Rectangle<float> header = headerLayout.header;
    g.setColour(Colour(0xff202833));
    g.fillRoundedRectangle(header, CanvasChromeMetrics::panelCornerRadius);
    g.fillRect(header.withTrimmedTop(
            header.getHeight() - CanvasChromeMetrics::panelCornerRadius));

    g.setColour(kText);
    auto title = headerLayout.title.withRight((float) signalTypeSelector.getX() - 8.f);
    if (title.getWidth() >= 185.f) {
        g.setFont(Amaranth::headingFont(17.f));
        g.drawText("Trimesh", title.removeFromLeft(66.f), Justification::centredLeft);
        const auto centre = title.removeFromLeft(18.f).getCentre();
        g.setColour(Colour(0xff9eafc2));
        g.drawLine(centre.x - 3, centre.y - 5, centre.x + 2, centre.y, 1.4f);
        g.drawLine(centre.x + 2, centre.y, centre.x - 3, centre.y + 5, 1.4f);
    }
    g.setColour(Colour(0xffd0ddeb));
    g.setFont(Amaranth::headingFont(15.5f));
    g.drawText(layerTitle(node), title, Justification::centredLeft);

    Rectangle<float> closeButton = closeButtonBounds();
    g.setColour(Colour(0xff0e1318));
    g.fillEllipse(closeButton);
    g.setColour(Colour(0xff354050));
    g.drawEllipse(closeButton, CanvasChromeMetrics::restingBorderWidth);
    g.setColour(kText);
    g.drawLine(closeButton.getX() + 7.f, closeButton.getY() + 7.f,
               closeButton.getRight() - 7.f, closeButton.getBottom() - 7.f, 1.4f);
    g.drawLine(closeButton.getRight() - 7.f, closeButton.getY() + 7.f,
               closeButton.getX() + 7.f, closeButton.getBottom() - 7.f, 1.4f);

    widget.setRenderProfile(renderProfile);
    if (polaritySelector.isVisible()) {
        const int divider = (magnitudeModeSelector.getRight() + polaritySelector.getX()) / 2;
        g.setColour(Colour(0xff435061));
        g.drawVerticalLine(divider, 15.f, 31.f);
    }

    widget.paintExpanded(g, node, content);

    panel = getLocalBounds().toFloat();
    g.setColour(Colour(0xffa7b0bd).withAlpha(0.62f));
    g.drawRoundedRectangle(
            panel.reduced(0.75f),
            CanvasChromeMetrics::panelCornerRadius,
            CanvasChromeMetrics::restingBorderWidth);
}

void TrimeshExpandedEditorComponent::resized() {
    enabled.setBounds(headerLayoutFor(getLocalBounds().toFloat()).enabled.toNearestInt());
    updateSignalControls();
    updatePanelHosts();
    updateControlsHost();
}

void TrimeshExpandedEditorComponent::mouseEnter(const MouseEvent& event) {
    updateCursor(event.position);
}

void TrimeshExpandedEditorComponent::mouseMove(const MouseEvent& event) {
    updateCursor(event.position);
}

void TrimeshExpandedEditorComponent::mouseDown(const MouseEvent& event) {
    const Point<float> position = event.position;
    if (closeButtonBounds().contains(position)) {
        if (delegate != nullptr) {
            delegate->closeTrimeshEditor();
        }
        return;
    }

    controls.beginPointerInteraction(
            position,
            Rectangle<int>(localPointToGlobal(position.roundToInt()), { 1, 1 }));
}

void TrimeshExpandedEditorComponent::mouseDrag(const MouseEvent& event) {
    controls.continuePointerInteraction(event.position);
}

void TrimeshExpandedEditorComponent::mouseUp(const MouseEvent&) {
    controls.endPointerInteraction();
}

bool TrimeshExpandedEditorComponent::keyPressed(const KeyPress& key) {
    if (key.getKeyCode() == KeyPress::spaceKey) {
        return false;
    }
    return controls.keyPressed(key);
}

String TrimeshExpandedEditorComponent::focusedMorphAxis() const {
    return controls.focusedMorphAxis();
}

void TrimeshExpandedEditorComponent::setTrimeshPrimaryAxis(const String& axis) {
    if (delegate != nullptr) {
        delegate->setTrimeshPrimaryAxisValue(axis);
    }
}

void TrimeshExpandedEditorComponent::toggleTrimeshLinkAxis(const String& axis) {
    if (delegate != nullptr) {
        delegate->toggleTrimeshLinkAxisValue(axis);
    }
}

float TrimeshExpandedEditorComponent::trimeshMorphControlValue(
        const String& id) const {
    return widget.editorMorphPosition()[MeshDimensionality::axisForPort(id)].getCurrentValue();
}

void TrimeshExpandedEditorComponent::beginTrimeshMorphControlEdit(
        const String& id,
        float value) {
    if (delegate == nullptr) {
        return;
    }
    activeMorphInitialValue = trimeshMorphControlValue(id);
    widget.setMorphEditGestureActive(true);
    setLocalMorphValue(id, value);
}

void TrimeshExpandedEditorComponent::updateTrimeshMorphControlEdit(float value) {
    if (activeMorphParameterId.isNotEmpty()) {
        setLocalMorphValue({}, value);
    }
}

void TrimeshExpandedEditorComponent::beginTrimeshMorphPairControlEdit(
        const std::array<String, 2>& ids, Point<float> values) {
    if (delegate == nullptr) {
        return;
    }
    widget.setMorphEditGestureActive(true);
    activeMorphPairIds = ids;
    activeMorphPairInitialValues = values;
    setLocalMorphPairValues(values);
}

void TrimeshExpandedEditorComponent::updateTrimeshMorphPairControlEdit(Point<float> values) {
    if (activeMorphPairIds[0].isNotEmpty()) {
        setLocalMorphPairValues(values);
    }
}

void TrimeshExpandedEditorComponent::setLocalMorphPairValues(Point<float> values) {
    activeMorphPairValues = values;
    MorphPosition morph = widget.editorMorphPosition();
    for (int index = 0; index < 2; ++index) {
        const auto& id = activeMorphPairIds[(size_t) index];
        const int axis = MeshDimensionality::axisForPort(id);
        morph[axis].setValueDirect(index == 0 ? values.x : values.y);
    }
    widget.setMorphControlPreview(morph);
    repaint();
}

void TrimeshExpandedEditorComponent::endTrimeshMorphControlEdit() {
    if (delegate != nullptr) {
        if (activeMorphPairIds[0].isNotEmpty()
                && activeMorphPairValues != activeMorphPairInitialValues) {
            finishMorphPairEdit();
        } else if (activeMorphParameterId.isNotEmpty()) {
            finishMorphEdit();
        }
    }
    widget.setMorphControlPreview(std::nullopt);
    widget.setMorphEditGestureActive(false);
    activeMorphParameterId = {};
    activeMorphPairIds = {};
    repaint();
}

void TrimeshExpandedEditorComponent::finishMorphEdit() {
    const float value = trimeshMorphControlValue(activeMorphParameterId);
    const bool applied = delegate->beginTrimeshMorphEdit(activeMorphParameterId, value);
    delegate->endTrimeshMorphEdit();
    if (!applied) {
        cancelMorphControlEdit();
        return;
    }
    if (NodeParameterMap(node).stringValue("primaryAxis", "yellow") != activeMorphParameterId) {
        setCommittedMorphValue(activeMorphParameterId, value);
        widget.syncExpandedFromNode(node);
    }
}

void TrimeshExpandedEditorComponent::cancelMorphControlEdit() {
    if (activeMorphParameterId.isNotEmpty()
            && NodeParameterMap(node).stringValue("primaryAxis", "yellow") != activeMorphParameterId) {
        widget.setEditorMorphPosition(
                MeshDimensionality::axisForPort(activeMorphParameterId), activeMorphInitialValue);
        widget.syncExpandedFromNode(node);
    }
}

void TrimeshExpandedEditorComponent::finishMorphPairEdit() {
    const bool applied = delegate->beginTrimeshMorphPairEdit(
            activeMorphPairIds, activeMorphPairValues);
    delegate->endTrimeshMorphEdit();
    if (!applied) {
        return;
    }
    setCommittedMorphValue(activeMorphPairIds[0], activeMorphPairValues.x);
    setCommittedMorphValue(activeMorphPairIds[1], activeMorphPairValues.y);
    widget.syncExpandedFromNode(node);
}

void TrimeshExpandedEditorComponent::setCommittedMorphValue(const String& id, float value) {
    for (auto& parameter : node.parameters) {
        if (parameter.id == id) {
            parameter.value = formatTrimeshMorphValue(value);
            widget.setEditorMorphPosition(
                    MeshDimensionality::axisForPort(id), parameter.value.getFloatValue());
            return;
        }
    }
}

void TrimeshExpandedEditorComponent::beginTrimeshOutputScaleControlEdit(
        const String& id,
        float value) {
    if (delegate != nullptr && delegate->beginTrimeshOutputScaleEdit(id, value)) {
        setLocalOutputScale(id, value);
    }
}

void TrimeshExpandedEditorComponent::updateTrimeshOutputScaleControlEdit(float value) {
    if (delegate != nullptr && delegate->updateTrimeshOutputScaleEdit(value)) {
        setLocalOutputScale(
                renderProfile.getSliceStyle().isSpectral() ? "range" : "gain",
                value);
    }
}

void TrimeshExpandedEditorComponent::endTrimeshOutputScaleControlEdit() {
    if (delegate != nullptr) {
        delegate->endTrimeshOutputScaleEdit();
    }
}

void TrimeshExpandedEditorComponent::setLocalOutputScale(const String& id, float value) {
    for (auto& parameter : node.parameters) {
        if (parameter.id == id) {
            parameter.value = String(jlimit(0.f, 1.f, value), 6);
            repaint();
            return;
        }
    }
}

void TrimeshExpandedEditorComponent::setLocalMorphValue(const String& id, float value) {
    const String parameterId = id.isNotEmpty() ? id : activeMorphParameterId;
    if (parameterId.isEmpty()) {
        return;
    }

    activeMorphParameterId = parameterId;
    widget.setEditorMorphPosition(MeshDimensionality::axisForPort(parameterId),
            formatTrimeshMorphValue(value).getFloatValue());
    widget.syncExpandedFromNode(node);
    repaint();
}

void TrimeshExpandedEditorComponent::beginTrimeshVertexControlEdit(
        const String& id,
        float value) {
    if (delegate != nullptr) {
        delegate->beginTrimeshVertexParameterEdit(id, value);
    }
}

void TrimeshExpandedEditorComponent::updateTrimeshVertexControlEdit(float value) {
    if (delegate != nullptr) {
        delegate->updateTrimeshVertexParameterEdit(value);
    }
}

void TrimeshExpandedEditorComponent::endTrimeshVertexControlEdit() {
    if (delegate != nullptr) {
        delegate->endTrimeshVertexParameterEdit();
    }
}

void TrimeshExpandedEditorComponent::showTrimeshVertexGuideMenu(
        const String& id,
        Rectangle<int> screenArea) {
    if (delegate != nullptr) {
        delegate->showTrimeshGuideAttachmentMenu(vertexGuideParameterField(id), screenArea);
    }
}

void TrimeshExpandedEditorComponent::selectTrimeshVertex(int index) {
    if (delegate != nullptr) {
        delegate->selectTrimeshVertex(index);
    }
    controls.refreshSelectionState();
}

void TrimeshExpandedEditorComponent::requestTrimeshPanelRepaint() {
    controls.refreshSelectionState();
    repaint();

    if (delegate != nullptr) {
        delegate->repaintTrimeshEditorOpenGL();
    }
}

void TrimeshExpandedEditorComponent::setTrimeshPanelCursor(
        TrimeshPanelHostKind host,
        const MouseCursor& cursor) {
    if (host == TrimeshPanelHostKind::Panel2D) {
        panel2DCursor = cursor;
    } else {
        panel3DCursor = cursor;
    }
    setMouseCursor(cursor);
}

Rectangle<float> TrimeshExpandedEditorComponent::closeButtonBounds() const {
    return headerLayoutFor(getLocalBounds().toFloat()).close;
}

Rectangle<float> TrimeshExpandedEditorComponent::contentBounds() const {
    return TrimeshLayout::contentBounds(getLocalBounds().toFloat());
}

String TrimeshExpandedEditorComponent::vertexGuideParameterField(const String& parameterId) const {
    return parameterId.fromLastOccurrenceOf(".", false, false);
}

MouseCursor TrimeshExpandedEditorComponent::cursorFor(Point<float> position) {
    if (closeButtonBounds().contains(position)) {
        return MouseCursor::PointingHandCursor;
    }

    MouseCursor controlsCursor = controls.cursorFor(position);
    if (controlsCursor != MouseCursor::NormalCursor) {
        return controlsCursor;
    }

    Component* panel2D = widget.getExpandedPanel2DComponentIfCreated();
    if (panel2D != nullptr && panel2D->getBounds().contains(position.roundToInt())) {
        return panel2DCursor;
    }

    Component* panel3D = widget.getExpandedPanel3DComponentIfCreated();
    if (panel3D != nullptr && panel3D->getBounds().contains(position.roundToInt())) {
        return panel3DCursor;
    }

    return MouseCursor::NormalCursor;
}

void TrimeshExpandedEditorComponent::updateCursor(Point<float> position) {
    setMouseCursor(cursorFor(position));
}

void TrimeshExpandedEditorComponent::updatePanelHosts() {
    if (node.kind != NodeKind::TrilinearMesh || getWidth() <= 0 || getHeight() <= 0) {
        return;
    }

    const Rectangle<float> content = contentBounds();
    widget.setRenderProfile(renderProfile);
    Component* panel3D = widget.getExpandedPanel3DComponentIfCreated();
    Component* panel2D = widget.getExpandedPanel2DComponentIfCreated();

    if (panel3D == nullptr && NodeParameterMap(node).intValue("dimensionCount", 0) > 0) {
        panel3D = widget.prepareExpandedPanel3DComponent(node, content);
    }

    if (panel2D == nullptr) {
        panel2D = widget.prepareExpandedPanel2DComponent(node, content);
    }

    if (panel2D == nullptr) {
        return;
    }

    const TrimeshLayout layout(content, NodeParameterMap(node).intValue("dimensionCount", 0));
    if (panel3D != nullptr) {
        if (panel3D->getParentComponent() != this) {
            addAndMakeVisible(panel3D);
        }
        panel3D->setBounds(layout.surface.toNearestInt());
        panel3D->setVisible(!layout.surface.isEmpty());
        panel3D->toFront(false);
    }

    if (panel2D->getParentComponent() != this) {
        addAndMakeVisible(panel2D);
    }

    panel2D->setBounds(layout.curve.toNearestInt());

    panel2D->setVisible(true);
    panel2D->toFront(false);

    controls.toFront(false);
    enabled.toFront(false);
    dimensionSelector.toFront(false);
}

void TrimeshExpandedEditorComponent::updateControlsHost() {
    controls.setBounds(getLocalBounds());
    controls.setNode(node);
    controls.setContentBounds(contentBounds());
    controls.setVisible(node.kind == NodeKind::TrilinearMesh);
    controls.toFront(false);
    enabled.toFront(false);
    dimensionSelector.toFront(false);
}

void TrimeshExpandedEditorComponent::updateSignalControls() {
    const TrimeshLayout layout(contentBounds(), NodeParameterMap(node).intValue("dimensionCount", 0));
    dimensionSelector.setBounds(layout.dimensionsButton().toNearestInt());
    const bool magnitude = signalTypeSelector.selectedValue() == "spectralMagnitude";
    const bool phase = signalTypeSelector.selectedValue() == "spectralPhase";
    polaritySelector.setVisible(magnitude);
    magnitudeModeSelector.setVisible(magnitude);
    phaseModeSelector.setVisible(phase);

    const bool compact = getWidth() < 950;
    const int gap = compact ? 16 : 22;
    constexpr int typeWidth = 189;
    constexpr int modeWidth = 130;
    constexpr int polarityWidth = 118;
    const int total = typeWidth + modeWidth + polarityWidth + 2 * gap;
    const int available = jmax(1, roundToInt(layout.output.getX()) - 12);
    const int start = jlimit(0, compact ? 110 : 222, available - total);
    const float scale = jmin(1.f, (float) available / total);
    int cursor = start;
    const auto place = [&](PropertySegmentedSelector& selector, int width) {
        selector.setBounds(cursor, 11, roundToInt(width * scale), 24);
        cursor = selector.getRight() + roundToInt(gap * scale);
    };
    place(signalTypeSelector, typeWidth);
    if (magnitude || phase) {
        place(magnitude ? magnitudeModeSelector : phaseModeSelector, modeWidth);
    }
    if (magnitude) {
        place(polaritySelector, polarityWidth);
    }
}

}
