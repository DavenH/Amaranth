#include <cmath>
#include <cstring>
#include <algorithm>

#include <UI/HeadingFont.h>
#include "UI/NodeCanvasPresentation.h"
#include "UI/CanvasUtilityDock.h"
#include "UI/ExplanationEditor.h"

#include "Graph/NodeParameterMap.h"
#include "Graph/MeshDimensionality.h"
#include "Runtime/FingerprintBuilder.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/NodeCableRenderer.h"
#include "UI/NodeCanvasGlRenderer.h"
#include "UI/EnvelopePurposeIconRenderer.h"
#include "UI/GraphEndpointNodeRenderer.h"
#include "UI/ModulationCableBundle.h"
#include "UI/NodePortLayout.h"
#include "UI/NodePortGeometry.h"
#include "UI/NodeIconRenderer.h"
#include "UI/NodeGroupPresentation.h"
#include "UI/NodeViewModule.h"
#include "UI/VoiceContextCompactEditor.h"
#include "UI/NodeInputQuickCreate.h"
#include "Graph/GraphRenderSemanticResolver.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Guide/GuideCurveMeshPreparation.h"
#include "Nodes/Trimesh/Rendering/TrimeshRenderProfile.h"
#include "UI/Preview/EffectPlotPalette.h"

namespace CycleV2 {

namespace {

bool hasLiveGainMeter(const NodeCanvasPresentationFrame& frame, const Node& node) {
    const auto& plan = frame.snapshot.compileResult.plan;
    if (node.kind != NodeKind::Gain || !plan.defaultOutputProbe.has_value()) {
        return false;
    }
    const int index = plan.defaultOutputProbe->sourceStepIndex;
    return index >= 0 && index < (int) plan.steps.size()
            && plan.steps[(size_t) index].nodeId == node.id;
}

bool isNodeSelected(const NodeCanvasPresentationFrame& frame, const String& nodeId) {
    if (frame.selectedNodeIds.empty()) {
        return nodeId == frame.selectedNodeId;
    }
    return std::find(
            frame.selectedNodeIds.begin(),
            frame.selectedNodeIds.end(),
            nodeId) != frame.selectedNodeIds.end();
}

uint64_t unisonContextFingerprint(const UnisonPreviewContext& context) {
    uint64_t durationBits {};
    std::memcpy(&durationBits, &context.voiceDurationSeconds, sizeof(durationBits));
    FingerprintBuilder fingerprint;
    fingerprint
            .add((uint64_t) context.midiNote)
            .add(durationBits)
            .add(context.pitchEnvelopeUnitValues.size());
    for (const float value : context.pitchEnvelopeUnitValues) {
        uint32_t valueBits {};
        std::memcpy(&valueBits, &value, sizeof(valueBits));
        fingerprint.add(valueBits);
    }
    fingerprint.add(context.pitchEnvelopeUnitValuesByLane.size());
    for (const auto& lane : context.pitchEnvelopeUnitValuesByLane) {
        fingerprint.add(lane.size());
        for (const float value : lane) {
            uint32_t valueBits {};
            std::memcpy(&valueBits, &value, sizeof(valueBits));
            fingerprint.add(valueBits);
        }
    }
    return fingerprint.value();
}

float portScale(float zoom) {
    return zoom / NodePortGeometry::referenceZoom;
}

void paintNodeFrame(Graphics& graphics, Rectangle<float> nodeBounds, float zoom,
        bool selected, const String& label, float titleRightReservation = 0.f) {
    const float corner = CanvasChromeMetrics::panelCornerRadius * portScale(zoom);
    const auto header = nodeBounds.withHeight(NodePreviewRenderer::headerHeight * zoom);

    graphics.setColour(CanvasChromePalette::surface);
    graphics.fillRoundedRectangle(nodeBounds, corner);
    graphics.setColour(CanvasChromePalette::raisedSurface);
    graphics.fillRoundedRectangle(header, corner);
    graphics.fillRect(header.withTrimmedTop(header.getHeight() - corner));
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawRoundedRectangle(
            nodeBounds,
            corner,
            CanvasChromeMetrics::restingBorderWidth);

    if (selected) {
        graphics.setColour(CanvasChromePalette::selectionOutline.withAlpha(0.16f));
        graphics.drawRoundedRectangle(
                nodeBounds.expanded(4.f),
                corner + 4.f,
                3.f);
        graphics.setColour(CanvasChromePalette::selectionOutline.withAlpha(0.92f));
        graphics.drawRoundedRectangle(
                nodeBounds.expanded(2.f),
                corner + CanvasChromeMetrics::microCornerRadius,
                CanvasChromeMetrics::activeBorderWidth);
    }

    graphics.setFont(Amaranth::headingFont(21.f * zoom));
    graphics.setColour(CanvasChromePalette::text);
    Rectangle<float> titleBounds = header.reduced(13.f * zoom, 4.f * zoom)
            .withTrimmedRight(titleRightReservation * zoom);
    graphics.drawFittedText(label, titleBounds.toNearestInt(),
            Justification::centredLeft, 1, 0.8f);
}

void paintPanGestureArc(
        Graphics& graphics,
        Rectangle<float> nodeBounds,
        float pan,
        Colour colour,
        float scale) {
    constexpr float startAngle = MathConstants<float>::pi * 1.25f;
    constexpr float centreAngle = MathConstants<float>::twoPi;
    constexpr float endAngle = MathConstants<float>::pi * 2.75f;
    const Point<float> centre = nodeBounds.getCentre();
    const float radius = jmin(nodeBounds.getWidth(), nodeBounds.getHeight()) * 0.52f;
    const bool centred = std::abs(pan - 0.5f) < 0.0001f;
    const float valueAngle = startAngle + pan * (endAngle - startAngle);
    const Point<float> marker {
            centre.x + std::sin(valueAngle) * radius,
            centre.y - std::cos(valueAngle) * radius
    };

    Path rangeArc;
    rangeArc.addCentredArc(
            centre.x,
            centre.y,
            radius,
            radius,
            0.f,
            startAngle,
            endAngle,
            true);
    graphics.setColour(CanvasChromePalette::strongBorder.withAlpha(0.72f));
    graphics.strokePath(
            rangeArc,
            PathStrokeType(jmax(1.2f, 1.5f * scale), PathStrokeType::curved));

    if (!centred) {
        Path valueArc;
        valueArc.addCentredArc(
                centre.x,
                centre.y,
                radius,
                radius,
                0.f,
                jmin(centreAngle, valueAngle),
                jmax(centreAngle, valueAngle),
                true);
        graphics.setColour(colour.withAlpha(0.98f));
        graphics.strokePath(
                valueArc,
                PathStrokeType(
                        jmax(1.8f, 2.4f * scale),
                        PathStrokeType::curved,
                        PathStrokeType::rounded));
    }

    const Point<float> detentInner(centre.x, centre.y - radius + 2.f * scale);
    const Point<float> detentOuter(centre.x, centre.y - radius - 3.f * scale);
    graphics.setColour((centred ? Colours::white : colour).withAlpha(centred ? 1.f : 0.58f));
    graphics.drawLine(
            Line<float>(detentInner, detentOuter),
            jmax(1.f, (centred ? 2.2f : 1.2f) * scale));

    const float markerDiameter = (centred ? 4.8f : 4.f) * scale;
    graphics.setColour((centred ? Colours::white : colour).withAlpha(0.98f));
    graphics.fillEllipse(
            Rectangle<float>(markerDiameter, markerDiameter).withCentre(marker));
}

void paintConfigurationSocket(
        Graphics& graphics,
        Point<float> centre,
        float scale,
        Colour colour,
        bool input) {
    const Rectangle<float> socket = Rectangle<float>(
            NodePortGeometry::socketDiameter * scale,
            NodePortGeometry::socketDiameter * scale)
            .withCentre(centre);
    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.96f));
    graphics.fillRoundedRectangle(socket.expanded(2.f * scale), 2.5f * scale);
    graphics.setColour(colour.withAlpha(0.26f));
    graphics.fillRoundedRectangle(socket.expanded(1.f * scale), 2.f * scale);
    graphics.setColour(input
            ? colour
            : CanvasChromePalette::canvasBackground.withAlpha(0.96f));
    graphics.fillRoundedRectangle(socket, 1.8f * scale);
    graphics.setColour(colour);
    graphics.drawRoundedRectangle(socket, 1.8f * scale, 1.4f * scale);
}

void paintRoundSocket(
        Graphics& graphics,
        Rectangle<float> bounds,
        float scale,
        Colour colour,
        bool input) {
    graphics.setColour(colour.withAlpha(0.22f));
    graphics.fillEllipse(bounds.expanded(1.4f * scale));
    if (input) {
        graphics.setColour(colour);
        graphics.fillEllipse(bounds);
        return;
    }

    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.92f));
    graphics.fillEllipse(bounds);
    graphics.setColour(colour);
    graphics.drawEllipse(bounds, 1.2f * scale);
}

void paintAttachmentSocket(
        Graphics& graphics,
        Point<float> centre,
        float scale,
        const Port& port,
        Colour fallbackColour) {
    if (port.attachmentType == AttachmentType::ModulationTriple) {
        NodeCableRenderer::paintModulationSocket(
                graphics,
                centre,
                NodePortGeometry::socketDiameter * scale,
                !port.input);
        return;
    }

    if (port.attachmentType == AttachmentType::Unison) {
        const float radius = NodePortGeometry::socketDiameter * scale * 0.5f;
        paintRoundSocket(
                graphics,
                Rectangle<float>(radius * 2.f, radius * 2.f).withCentre(centre),
                scale,
                EffectPlotPalette::accent,
                port.input);
        return;
    }

    paintConfigurationSocket(graphics, centre, scale, fallbackColour, port.input);
}

String modulationParameterId(const String& prefix, const String& name) {
    if (prefix.isEmpty()) {
        return name;
    }
    return prefix + name.substring(0, 1).toUpperCase() + name.substring(1);
}

String modulationSourceLabel(const Node& node, const String& prefix = {}) {
    if (prefix.isEmpty()) {
        const auto name = parameterValueForNode(node, "displayName", {});
        if (name.isNotEmpty()) {
            return name;
        }
    }
    const String source = parameterValueForNode(
            node,
            modulationParameterId(prefix, "source"),
            "modWheel");
    if (source == "voiceTime") {
        return "Voice Time";
    }
    if (source == "velocity") {
        return "Velocity";
    }
    if (source == "inverseVelocity") {
        return "1-Velocity";
    }
    if (source == "keyScale") {
        return "Key Scale";
    }
    if (source == "channelPressure") {
        return "Pressure";
    }
    if (source == "midiCC") {
        return "CC " + parameterValueForNode(
                node,
                modulationParameterId(prefix, "controller"),
                "1");
    }
    if (source == "constant") {
        return parameterValueForNode(
                node,
                modulationParameterId(prefix, "constant"),
                "0.5");
    }
    return "Mod Wheel";
}

void paintModulationShell(
        Graphics& graphics,
        Rectangle<float> bounds,
        float corner,
        bool selected) {
    graphics.setColour(CanvasChromePalette::surface);
    graphics.fillRoundedRectangle(bounds, corner);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawRoundedRectangle(
            bounds,
            corner,
            CanvasChromeMetrics::restingBorderWidth);
    if (selected) {
        graphics.setColour(CanvasChromePalette::selectionOutline.withAlpha(0.16f));
        graphics.drawRoundedRectangle(
                bounds.expanded(4.f),
                corner + 4.f,
                3.f);
        graphics.setColour(CanvasChromePalette::selectionOutline.withAlpha(0.92f));
        graphics.drawRoundedRectangle(
                bounds.expanded(2.f),
                corner + CanvasChromeMetrics::microCornerRadius,
                CanvasChromeMetrics::activeBorderWidth);
    }
}

void paintSingleModulationNode(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame,
        const Node& node,
        Rectangle<float> bounds,
        float zoom,
        float scale) {
    paintModulationShell(
            graphics,
            bounds,
            CanvasChromeMetrics::panelCornerRadius * scale,
            isNodeSelected(frame, node.id));
    const Rectangle<float> badge = bounds.removeFromLeft(52.f * zoom);
    graphics.setColour(CanvasChromePalette::raisedSurface);
    const float corner = CanvasChromeMetrics::panelCornerRadius * scale;
    graphics.fillRoundedRectangle(badge, corner);
    graphics.fillRect(badge.withTrimmedLeft(badge.getWidth() - corner));
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.setFont(FontOptions(CanvasChromeMetrics::labelFontSize * zoom));
    graphics.drawText("MOD", badge, Justification::centred);

    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(FontOptions(CanvasChromeMetrics::editorTitleFontSize * zoom));
    graphics.drawText(
            modulationSourceLabel(node),
            bounds.reduced(14.f * zoom, 2.f * zoom),
            Justification::centredLeft);

    const Point<float> centre {
            frame.viewport.toScreen(node.bounds).getRight(),
            frame.viewport.toScreen(node.bounds).getCentreY()
    };
    const float diameter = 8.4f * scale;
    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.92f));
    graphics.fillEllipse(Rectangle<float>(diameter, diameter).withCentre(centre));
    graphics.setColour(colourForDomain(PortDomain::ControlSignal));
    graphics.drawEllipse(Rectangle<float>(diameter, diameter).withCentre(centre), 1.2f * scale);
}

void paintTripleModulationNode(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame,
        const Node& node,
        Rectangle<float> bounds,
        float zoom,
        float scale) {
    paintModulationShell(
            graphics,
            bounds,
            CanvasChromeMetrics::panelCornerRadius * scale,
            isNodeSelected(frame, node.id));
    const String prefixes[] { "yellow", "red", "blue" };
    const MorphDimension dimensions[] {
            MorphDimension::Yellow,
            MorphDimension::Red,
            MorphDimension::Blue
    };
    const float rowHeight = bounds.getHeight() / 3.f;
    for (int row = 0; row < 3; ++row) {
        Rectangle<float> rowBounds(
                bounds.getX(),
                bounds.getY() + rowHeight * (float) row,
                bounds.getWidth(),
                rowHeight);
        graphics.setColour(colourForMorphDimension(dimensions[row]).withAlpha(0.88f));
        graphics.fillRoundedRectangle(
                rowBounds.removeFromLeft(6.f * zoom),
                CanvasChromeMetrics::insetCornerRadius * scale);
        graphics.setFont(FontOptions(CanvasChromeMetrics::sectionTitleFontSize * zoom));
        graphics.drawText(prefixes[row].substring(0, 1).toUpperCase(),
                rowBounds.removeFromLeft(30.f * zoom), Justification::centred);
        graphics.setColour(CanvasChromePalette::text);
        graphics.setFont(FontOptions(CanvasChromeMetrics::editorTitleFontSize * zoom));
        graphics.drawText(
                modulationSourceLabel(node, prefixes[row]),
                rowBounds.reduced(6.f * zoom, 2.f * zoom),
                Justification::centredLeft);
        if (row < 2) {
            graphics.setColour(CanvasChromePalette::border.withAlpha(0.72f));
            graphics.drawHorizontalLine(
                    roundToInt(rowBounds.getBottom()),
                    bounds.getX() + 10.f * zoom,
                    bounds.getRight() - 12.f * zoom);
        }
    }

    NodeCableRenderer::paintModulationSocket(
            graphics,
            frame.viewport.toScreen(
                    ModulationCableBundle::worldCentre(node, false)),
            ModulationCableBundle::socketDiameter * scale,
            true);
}

void paintEnvelopePurposeIcon(
        Graphics& graphics,
        const Node& node,
        Rectangle<float> header,
        float zoom) {
    const EnvelopePurpose purpose = envelopePurposeFor(node);
    const Rectangle<float> icon = header.reduced(10.f * zoom, 6.f * zoom)
            .withTrimmedRight(41.f * zoom)
            .removeFromRight(31.f * zoom);
    EnvelopePurposeIconRenderer::paint(graphics, purpose, icon);
}

Colour displayColour(const Node& node, const Port& port) {
    if (port.input && (node.kind == NodeKind::Envelope || node.kind == NodeKind::TrilinearMesh)) {
        if (port.id == "yellow") {
            return colourForMorphDimension(MorphDimension::Yellow);
        }
        if (port.id == "red") {
            return colourForMorphDimension(MorphDimension::Red);
        }
        if (port.id == "blue") {
            return colourForMorphDimension(MorphDimension::Blue);
        }
    }

    const auto& capabilities = NodeViewModuleRegistry::instance().moduleFor(node.kind).capabilities();
    if (capabilities.operationLayoutControl) {
        return colourForDomain(PortDomain::ControlSignal);
    }

    return colourForDomain(port.domain);
}

const Port* findPort(const Node& node, const PortAddress& address) {
    const auto& ports = address.input ? node.inputs : node.outputs;
    for (const auto& port : ports) {
        if (port.id == address.portId) {
            return &port;
        }
    }

    return nullptr;
}

const Node* findNode(const NodeGraph& graph, const String& id) {
    for (const auto& node : graph.getNodes()) {
        if (node.id == id) {
            return &node;
        }
    }

    return nullptr;
}

Rectangle<float> actionButton(Rectangle<float> nodeBounds, float zoom) {
    const float size = 27.f * zoom;
    return Rectangle<float>(size, size).withCentre({
            nodeBounds.getRight() - 21.f * zoom,
            nodeBounds.getY() + 21.f * zoom
    });
}

void paintGlobalProcessingIcon(
        Graphics& graphics,
        Rectangle<float> indicatorBounds,
        float zoom) {
    const Rectangle<float> icon = indicatorBounds.withSizeKeepingCentre(
            16.f * zoom,
            16.f * zoom);
    const float stroke = jmax(1.f, 1.25f * zoom);
    graphics.setColour(CanvasChromePalette::mutedText.withAlpha(0.94f));
    graphics.drawEllipse(icon, stroke);
    graphics.drawEllipse(icon.reduced(4.25f * zoom, 0.f), stroke);
    graphics.drawHorizontalLine(
            roundToInt(icon.getCentreY()),
            icon.getX() + 1.5f * zoom,
            icon.getRight() - 1.5f * zoom);
}

void paintActionButton(Graphics& graphics, Rectangle<float> button, float scale) {
    graphics.setColour(CanvasChromePalette::insetBackground.withAlpha(0.78f));
    graphics.fillEllipse(button);
    graphics.setColour(CanvasChromePalette::mutedText.withAlpha(0.82f));
    graphics.drawEllipse(button, scale);
}

void paintOperationAction(
        Graphics& graphics,
        Rectangle<float> button,
        float scale,
        OperationPortLayout layout) {
    paintActionButton(graphics, button, scale);

    const Rectangle<float> icon = button.reduced(button.getWidth() * 0.24f);
    const float stroke = jmax(1.f, button.getWidth() * 0.085f);
    const float dot = jmax(2.f, button.getWidth() * 0.14f);
    Point<float> first;
    Point<float> second;
    const Point<float> output(icon.getRight(), icon.getCentreY());

    switch (layout) {
        case OperationPortLayout::SideReversed:
            first = { icon.getX(), icon.getBottom() - icon.getHeight() * 0.30f };
            second = { icon.getX(), icon.getY() + icon.getHeight() * 0.30f };
            break;
        case OperationPortLayout::Vertical:
            first = { icon.getCentreX(), icon.getY() };
            second = { icon.getCentreX(), icon.getBottom() };
            break;
        case OperationPortLayout::Tee:
            first = { icon.getX(), icon.getCentreY() };
            second = { icon.getCentreX(), icon.getBottom() };
            break;
        case OperationPortLayout::Uptack:
            first = { icon.getX(), icon.getCentreY() };
            second = { icon.getCentreX(), icon.getY() };
            break;
        case OperationPortLayout::Side:
            first = { icon.getX(), icon.getY() + icon.getHeight() * 0.30f };
            second = { icon.getX(), icon.getBottom() - icon.getHeight() * 0.30f };
            break;
    }

    Path path;
    if (layout == OperationPortLayout::SideReversed) {
        path.startNewSubPath(first);
        path.lineTo({ icon.getCentreX(), icon.getY() });
        path.startNewSubPath(second);
        path.lineTo({ icon.getCentreX(), icon.getBottom() });
    } else {
        path.startNewSubPath(first);
        path.lineTo(icon.getCentre());
        path.lineTo(second);
    }
    path.startNewSubPath(icon.getCentre());
    path.lineTo(output);
    graphics.setColour(CanvasChromePalette::mutedText.withAlpha(0.78f));
    graphics.strokePath(path, PathStrokeType(stroke, PathStrokeType::curved, PathStrokeType::rounded));
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.drawEllipse(Rectangle<float>(dot, dot).withCentre(first), stroke);
    graphics.drawEllipse(Rectangle<float>(dot, dot).withCentre(second), stroke);
    graphics.fillEllipse(Rectangle<float>(dot, dot).withCentre(output));
}

void paintOutputAction(
        Graphics& graphics,
        Rectangle<float> button,
        float scale,
        PortSide side) {
    paintActionButton(graphics, button, scale);

    const Rectangle<float> icon = button.reduced(button.getWidth() * 0.24f);
    const float stroke = jmax(1.f, button.getWidth() * 0.085f);
    const float dot = jmax(2.f, button.getWidth() * 0.14f);
    const Point<float> centre = icon.getCentre();
    Point<float> output;

    if (side == PortSide::Top) {
        output = { centre.x, icon.getY() };
    } else if (side == PortSide::Bottom) {
        output = { centre.x, icon.getBottom() };
    } else {
        output = { icon.getRight(), centre.y };
    }

    graphics.setColour(CanvasChromePalette::mutedText.withAlpha(0.78f));
    graphics.drawEllipse(Rectangle<float>(dot, dot).withCentre(centre), stroke);
    graphics.drawLine(Line<float>(centre, output), stroke);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.fillEllipse(Rectangle<float>(dot, dot).withCentre(output));
}

void paintSinglePortAction(
        Graphics& graphics,
        Rectangle<float> button,
        float scale,
        SinglePortLayout layout) {
    paintActionButton(graphics, button, scale);

    const Rectangle<float> icon = button.reduced(button.getWidth() * 0.24f);
    const float stroke = jmax(1.f, button.getWidth() * 0.085f);
    const float dot = jmax(2.f, button.getWidth() * 0.14f);
    Point<float> input;
    Point<float> output;

    switch (layout) {
        case SinglePortLayout::LeftToRight:
            input = { icon.getX(), icon.getCentreY() };
            output = { icon.getRight(), icon.getCentreY() };
            break;
        case SinglePortLayout::LeftToBottom:
            input = { icon.getX(), icon.getCentreY() };
            output = { icon.getCentreX(), icon.getBottom() };
            break;
        case SinglePortLayout::TopToBottom:
            input = { icon.getCentreX(), icon.getY() };
            output = { icon.getCentreX(), icon.getBottom() };
            break;
    }

    Path path;
    path.startNewSubPath(input);
    path.lineTo(icon.getCentre());
    path.lineTo(output);
    graphics.setColour(CanvasChromePalette::mutedText.withAlpha(0.78f));
    graphics.strokePath(
            path,
            PathStrokeType(stroke, PathStrokeType::curved, PathStrokeType::rounded));
    graphics.drawEllipse(Rectangle<float>(dot, dot).withCentre(input), stroke);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.fillEllipse(Rectangle<float>(dot, dot).withCentre(output));
}

}

NodeCanvasPresentation::NodeCanvasPresentation(
        NodeCanvasScene& sceneToUse,
        NodePreviewRenderer& previewRendererToUse,
        NodeCanvasPresentationPerformanceObserver* performanceObserverToUse) :
        scene(sceneToUse)
    ,   previewRenderer(previewRendererToUse)
    ,   signalProbeCanvas(previewRendererToUse, performanceObserverToUse)
    ,   signalProbeDetailView(previewRendererToUse)
    ,   performanceObserver(performanceObserverToUse) {
}

void NodeCanvasPresentation::paint(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::Backdrop);
        paintGrid(graphics, frame);
    }

    {
        Graphics::ScopedSaveState contentClip(graphics);
        graphics.reduceClipRegion(frame.canvasBounds.toNearestInt());
        if (!frame.canvasOcclusion.isEmpty()) {
            graphics.excludeClipRegion(frame.canvasOcclusion.toNearestInt());
        }

        paintContent(graphics, frame);
    }

    if (!frame.canvasOcclusion.isEmpty()) {
        Graphics::ScopedSaveState scrimClip(graphics);
        graphics.reduceClipRegion(frame.workspaceBounds.toNearestInt());
        graphics.excludeClipRegion(frame.canvasOcclusion.toNearestInt());
        graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.70f));
        graphics.fillRect(frame.workspaceBounds);
        return;
    }

    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::GuideShelf);
        guideCurveShelf.paint(graphics, frame.graph, frame.workspaceBounds, frame.guideShelfState, frame.dockFocus);
    }
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::DockAndDetail);
        GuideRelationshipPresentation::paintTether(graphics, frame);
        GuideRelationshipPresentation::paintTetherTerminal(graphics, frame);
        if (frame.probeDetailState != nullptr) {
            signalProbeDetailView.paint(
                    graphics, frame.canvasBounds, frame.probeDetailBounds, *frame.probeDetailState);
        }
    }
}

void NodeCanvasPresentation::paintContent(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    scene.build(frame.graph, frame.viewport, frame.presentationRevision,
            frame.documentRevision, &frame.facts.edgeIndex());
    for (const auto& group : frame.graph.getNodeGroups()) {
        if (!group.collapsed) {
            const auto spyBounds = SignalProbeCanvas::cardBoundsForGroup(
                    frame.graph, group, scene.snapshot(), frame.viewport,
                    frame.probeCanvasState);
            NodeGroupPresentation::paint(
                    graphics, frame.graph, group, frame.viewport,
                    frame.facts.edgeIndex(), spyBounds);
        }
    }
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::SnapGuides);
        paintSnapGuides(graphics, frame);
    }
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::Cables);
        {
            ScopedNodeCanvasPresentationStage childMeasurement(
                    performanceObserver,
                    NodeCanvasPresentationStage::CableBodies);
            paintEdges(graphics, frame);
        }
        {
            ScopedNodeCanvasPresentationStage childMeasurement(
                    performanceObserver,
                    NodeCanvasPresentationStage::CableAnnotations);
            signalProbeCanvas.paintCableAnnotations(
                    graphics,
                    frame.graph,
                    scene.snapshot(),
                    frame.facts,
                    frame.viewport,
                    frame.probeCanvasState,
                    frame.viewport.getZoom());
        }
    }
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::PendingConnection);
        paintPendingConnection(graphics, frame);
    }
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::Nodes);
        paintCachedNodes(graphics, frame);
        for (const auto& node : frame.graph.getNodes()) {
            if (frame.graph.isNodeVisible(node.id)
                    && ExplanationBadge::isVisible(node, frame.selectedNodeId)) {
                const auto bounds = frame.viewport.toScreen(
                        NodeCanvasScene::presentationWorldBounds(frame.graph, node, frame.facts.edgeIndex()));
                ExplanationBadge::paint(graphics, ExplanationBadge::boundsFor(node, bounds, frame.viewport.getZoom(),
                        frame.facts.audioScopeAnalysis().scopeFor(node.id) == AuthoredAudioScope::Global),
                        node.rationale.isNotEmpty());
            }
        }
        paintInputQuickCreateHover(graphics, frame);
        ScopedNodeCanvasPresentationStage spyMeasurement(
                performanceObserver,
                NodeCanvasPresentationStage::SpyCanvas);
        signalProbeCanvas.paintCards(
                graphics,
                frame.graph,
                scene.snapshot(),
                frame.viewport,
                frame.snapshot,
                frame.facts,
                frame.probeCanvasState,
                frame.zooming);
        for (const auto& group : frame.graph.getNodeGroups()) {
            if (!group.collapsed) {
                NodeGroupPresentation::paintControls(
                        graphics, frame.graph, group, frame.viewport,
                        frame.facts.edgeIndex());
            }
        }
    }
    {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::RelationshipHighlights);
        GuideRelationshipPresentation::paintHighlights(graphics, frame);
    }
    const auto controllers = frame.viewport.toScreen(frame.controllerWorldBounds);
    if (!controllers.isEmpty() && graphics.clipRegionIntersects(controllers.expanded(6.f).toNearestInt())) {
        paintNodeFrame(graphics, controllers, frame.viewport.getZoom(), frame.controllerSelected, "Mod Mappings");
    }
    paintAreaSelection(graphics, frame);
    if (frame.informationCards != nullptr) {
        frame.informationCards->paint(graphics, frame.viewport,
                frame.focusedInformationGroup, frame.informationCardPreview);
    }
    if (frame.canvasOcclusion.isEmpty()) {
        ScopedNodeCanvasPresentationStage measurement(
                performanceObserver,
                NodeCanvasPresentationStage::Utilities);
        const auto footer = CanvasUtilityDock::layout(frame.utilityBounds).footer;
        graphics.setColour(CanvasChromePalette::dockSurface);
        graphics.fillRect(footer);
        graphics.setColour(CanvasChromePalette::border);
        graphics.drawHorizontalLine(roundToInt(footer.getY()), footer.getX(), footer.getRight());
        {
            ScopedNodeCanvasPresentationStage childMeasurement(
                    performanceObserver,
                    NodeCanvasPresentationStage::Legend);
            paintLegend(graphics, frame);
        }
        {
            ScopedNodeCanvasPresentationStage childMeasurement(
                    performanceObserver,
                    NodeCanvasPresentationStage::Palette);
            paintPalette(graphics, frame);
        }
        {
            ScopedNodeCanvasPresentationStage childMeasurement(
                    performanceObserver,
                    NodeCanvasPresentationStage::Status);
            paintStatus(graphics, frame);
        }
    }
}

bool NodeCanvasPresentation::renderOpenGL(
        NodeCanvasRenderer& renderer,
        const NodeCanvasPresentationFrame& frame,
        float scaleFactor) {
    renderer.prepareViewport(frame.canvasBounds, frame.workspaceBounds.getHeight(), scaleFactor);
    // Compact previews use the back buffer for readback. Cover every capture
    // with the grid before JUCE composites the nodes, even on a failed read.
    if (!frame.zooming) {
        renderOpenGLEffectPreviews(frame, scaleFactor);
    }
    const bool guideSnapshotUpdated = frame.canvasOcclusion.isEmpty()
            && guideCurveShelf.renderOpenGL(frame.graph, frame.workspaceBounds,
                    frame.canvasBounds, frame.guideShelfState, scaleFactor);
    renderer.renderBackground(
            frame.canvasBounds,
            frame.workspaceBounds.getHeight(),
            scaleFactor,
            frame.viewport.getZoom(),
            frame.viewport.getPan());
    return guideSnapshotUpdated;
}

bool NodeCanvasPresentation::guideShelfNeedsOpenGLPreviewRender() const {
    return guideCurveShelf.needsOpenGLPreviewRender();
}

int NodeCanvasPresentation::visibleGuidePreviewCount(const NodeGraph& graph) const {
    return guideCurveShelf.visiblePreviewCount(graph);
}

void NodeCanvasPresentation::clearDocumentCaches() {
    nodeLayerCache.clear();
    signalProbeCanvas.clearPreviewCache();
    guideCurveShelf.resetDocumentPreviews();
}

void NodeCanvasPresentation::paintGrid(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    if (frame.openGLUnderlay) {
        return;
    }

    graphics.fillAll(CanvasChromePalette::canvasBackground);

    const float minorStep = 32.f * frame.viewport.getZoom();
    const float majorStep = minorStep * 4.f;
    const Point<float> pan = frame.viewport.getPan();
    const auto paintLines = [&](float step, Colour colour) {
        graphics.setColour(colour);
        float startX = std::fmod(pan.x, step);
        float startY = std::fmod(pan.y, step);
        startX -= startX > 0.f ? step : 0.f;
        startY -= startY > 0.f ? step : 0.f;

        for (float x = startX; x < frame.canvasBounds.getRight(); x += step) {
            graphics.drawVerticalLine(roundToInt(x), 0.f, frame.canvasBounds.getHeight());
        }

        for (float y = startY; y < frame.canvasBounds.getBottom(); y += step) {
            graphics.drawHorizontalLine(roundToInt(y), 0.f, frame.canvasBounds.getWidth());
        }
    };

    paintLines(minorStep, CanvasChromePalette::gridMinor);
    paintLines(majorStep, CanvasChromePalette::gridMajor);
}

void NodeCanvasPresentation::paintEdges(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    const uint64_t startedAt = performanceObserver != nullptr
            ? performanceObserver->presentationTimestamp()
            : 0;
    const float zoom = frame.viewport.getZoom();
    const float physicalScale = graphics.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& edges = frame.graph.getEdges();
    const auto& snapshot = scene.build(
            frame.graph,
            frame.viewport,
            frame.presentationRevision,
            frame.documentRevision,
            &frame.facts.edgeIndex());

    const bool drawDirect = frame.nodeDragActive || frame.zooming;
    if (!drawDirect) {
        cableLayerCache.beginFrame(frame.canvasBounds.toNearestInt(), physicalScale);
    }
    const NodeSceneEdge* hovered = nullptr;
    NodeCableStyle hoverStyle;
    for (const auto& sceneEdge : snapshot.edges) {
        if (sceneEdge.edgeIndex < 0 || sceneEdge.edgeIndex >= (int) edges.size()) {
            continue;
        }

        const auto visible = NodeCableRenderer::visibleBounds(sceneEdge, zoom).getIntersection(frame.canvasBounds);
        if (visible.isEmpty()) {
            continue;
        }

        const auto& edge = edges[(size_t) sceneEdge.edgeIndex];
        const bool invalid = frame.facts.validationIssueForEdge(frame.graph, edge).message.isNotEmpty();
        const Colour colour = sceneEdge.inactive ? Colour(0xff76808c)
                : invalid ? Colour(0xffff5a5f)
                : colourForDomain(frame.facts.domainForEdge(frame.graph, edge));
        NodeCableStyle style {
                colour,
                invalid,
                sceneEdge.edgeIndex == frame.selectedEdgeIndex,
                sceneEdge.edgeIndex == frame.spliceTargetEdgeIndex,
                sceneEdge.modulationBundle,
                sceneEdge.inactive
        };
        if (drawDirect) {
            style.selected = style.selected || sceneEdge.edgeIndex == frame.hoveredEdgeIndex;
            NodeCableRenderer::paint(graphics, sceneEdge, style, zoom);
            continue;
        }
        prepareCachedEdge(sceneEdge, style, visible, zoom, physicalScale);
        // Hover changes on every crossing. Keep it out of the stable sprite and composite keys.
        if (sceneEdge.edgeIndex == frame.hoveredEdgeIndex && !style.selected && !style.spliceTarget) {
            hovered = &sceneEdge;
            hoverStyle = style;
            hoverStyle.selected = true;
        }
    }
    if (drawDirect) {
        return;
    }
    const NodeCanvasCableLayerCacheFrame cacheFrame = cableLayerCache.endFrame();
    cableLayerCache.drawComposite(graphics, cacheFrame);
    if (hovered != nullptr) {
        NodeCableRenderer::paint(graphics, *hovered, hoverStyle, zoom);
    }
    if (performanceObserver != nullptr) {
        const uint64_t elapsed = performanceObserver->presentationTimestamp() - startedAt;
        performanceObserver->cableLayerCacheCompleted(
                cacheFrame.spriteStats.hits,
                cacheFrame.spriteStats.misses,
                elapsed);
        performanceObserver->cableCompositeCacheCompleted(
                cacheFrame.compositeHit,
                elapsed);
    }
}

void NodeCanvasPresentation::prepareCachedEdge(
        const NodeSceneEdge& sceneEdge,
        const NodeCableStyle& style,
        Rectangle<float> logicalBounds,
        float zoom,
        float physicalScale) {
    const NodeCanvasCableLayerCacheAccess cache = cableLayerCache.access(
            sceneEdge,
            style,
            logicalBounds,
            zoom,
            physicalScale);
    if (!cache.hit) {
        Graphics imageGraphics(*cache.image);
        imageGraphics.addTransform(AffineTransform(
                physicalScale,
                0.f,
                -logicalBounds.getX() * physicalScale,
                0.f,
                physicalScale,
                -logicalBounds.getY() * physicalScale));
        NodeCableRenderer::paint(imageGraphics, sceneEdge, style, zoom);
    }
}

void NodeCanvasPresentation::paintPendingConnection(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    if (!frame.pendingConnection.has_value()) {
        return;
    }

    const auto& pending = *frame.pendingConnection;
    const Node* node = findNode(frame.graph, pending.source.nodeId);
    if (node != nullptr && ModulationCableBundle::isAddress(pending.source)) {
        const Point<float> start = frame.viewport.toScreen(
                ModulationCableBundle::worldCentre(*node, pending.source.input));
        const Point<float> source = pending.source.input ? pending.pointer : start;
        const Point<float> destination = pending.source.input ? start : pending.pointer;
        NodeCableRenderer::paintPending(graphics, {
                NodeCanvasScene::cablePath(
                        source,
                        destination,
                        PortSide::Right,
                        PortSide::Left,
                        frame.viewport.getZoom()),
                source,
                destination,
                colourForDomain(PortDomain::ControlSignal),
                true,
                node->kind != NodeKind::Envelope
        }, frame.viewport.getZoom());
        return;
    }
    const Port* port = node == nullptr ? nullptr : findPort(*node, pending.source);
    if (node == nullptr || port == nullptr) {
        return;
    }

    const Point<float> start = portPresentation(frame.viewport, *node, *port).centre;
    const Point<float> source = pending.source.input ? pending.pointer : start;
    const Point<float> destination = pending.source.input ? start : pending.pointer;
    const PortSide sourceSide = pending.source.input ? PortSide::Right : port->side;
    const PortSide destinationSide = pending.source.input ? port->side : PortSide::Left;
    NodeCableRenderer::paintPending(graphics, {
            NodeCanvasScene::cablePath(
                    source,
                    destination,
                    sourceSide,
                    destinationSide,
                    frame.viewport.getZoom()),
            source,
            destination,
            colourForDomain(port->domain)
    }, frame.viewport.getZoom());
}

void NodeCanvasPresentation::paintSnapGuides(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    const auto& guides = frame.snapGuides;
    if (guides.hasX) {
        const float x = frame.viewport.toScreen(Point<float>(guides.worldX, 0.f)).x;
        graphics.setColour(colourForDomain(PortDomain::TimeSignal).withAlpha(0.18f));
        graphics.drawLine(x, 0.f, x, frame.canvasBounds.getHeight(), 0.75f);
    }

    if (guides.hasY) {
        const float y = frame.viewport.toScreen(Point<float>(0.f, guides.worldY)).y;
        graphics.setColour(colourForDomain(PortDomain::PitchSignal).withAlpha(0.16f));
        graphics.drawLine(0.f, y, frame.canvasBounds.getWidth(), y, 0.75f);
    }
}

void NodeCanvasPresentation::paintAreaSelection(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    if (!frame.areaSelectionBounds.has_value()
            || frame.areaSelectionBounds->isEmpty()) {
        return;
    }

    const Rectangle<float> bounds = *frame.areaSelectionBounds;
    const Colour accent = CanvasChromePalette::areaSelection;
    graphics.setColour(accent.withAlpha(0.20f));
    graphics.fillRect(bounds);
    graphics.setColour(accent.withAlpha(0.90f));
    graphics.drawRect(bounds, 1.f);
}

void NodeCanvasPresentation::paintCachedNodes(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    const uint64_t startedAt = performanceObserver != nullptr
            ? performanceObserver->presentationTimestamp()
            : 0;
    nodeLayerCache.beginFrame();
    const float physicalScale = graphics.getInternalContext().getPhysicalPixelScaleFactor();
    const auto visibleArea = frame.canvasBounds.expanded(12.f * portScale(frame.viewport.getZoom()));
    for (const Node& node : frame.graph.getNodes()) {
        if (!frame.graph.isNodeVisible(node.id)) {
            continue;
        }
        const Rectangle<float> nodeBounds = frame.viewport.toScreen(
                NodeCanvasScene::presentationWorldBounds(
                        frame.graph, node, frame.facts.edgeIndex()));
        const auto visual = GraphEndpointNodeRenderer::visualBounds(
                node.kind, nodeBounds, frame.viewport.getBounds(), frame.viewport.getZoom());
        if (!visual.intersects(visibleArea) || frame.canvasOcclusion.contains(visual)) {
            continue;
        }
        paintCachedNode(graphics, frame, node, visual, physicalScale);
    }
    const NodeCanvasNodeLayerCacheStats stats = nodeLayerCache.endFrame();
    if (performanceObserver != nullptr) {
        performanceObserver->nodeLayerCacheCompleted(
                stats.hits,
                stats.misses,
                performanceObserver->presentationTimestamp() - startedAt);
    }
    paintInlinePanGesture(graphics, frame);
    for (const auto& group : frame.graph.getNodeGroups()) {
        if (group.collapsed) {
            NodeGroupPresentation::paint(
                    graphics, frame.graph, group, frame.viewport, frame.facts.edgeIndex());
        }
    }
}

void NodeCanvasPresentation::paintInlinePanGesture(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    if (frame.panGestureNodeId.isEmpty()) {
        return;
    }

    const Node* node = frame.graph.findNode(frame.panGestureNodeId);
    if (node == nullptr || node->kind != NodeKind::SpectralLayer) {
        return;
    }

    const float zoom = frame.viewport.getZoom();
    const float scale = portScale(zoom);
    const Rectangle<float> nodeBounds = frame.viewport.toScreen(
            NodeCanvasScene::presentationWorldBounds(
                    frame.graph, *node, frame.facts.edgeIndex()));
    const float pan = jlimit(0.f, 1.f, NodeParameterMap(*node).floatValue("pan", 0.5f));
    const Colour colour = colourForDomain(profileFor(frame, *node).getDomain());
    paintPanGestureArc(graphics, nodeBounds, pan, colour, scale);
}

void NodeCanvasPresentation::paintCachedNode(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame,
        const Node& node,
        Rectangle<float> visualBounds,
        float physicalScale) {
    const auto logicalBounds = visualBounds.expanded(32.f * portScale(frame.viewport.getZoom()));
    const NodePreviewResult* runtimePreview = frame.facts.previewFor(
            frame.snapshot, node.id);
    const bool selected = isNodeSelected(frame, node.id);
    NodeCanvasNodeLayerCacheAccess cache = frame.nodeDragActive
            ? nodeLayerCache.accessDuringMove(
                    node, logicalBounds, runtimePreview, selected, physicalScale)
            : NodeCanvasNodeLayerCacheAccess {};
    if (cache.image == nullptr) {
        cache = nodeLayerCache.access(
                node,
                logicalBounds,
                previewRenderer.nodePresentationFingerprint(node.id),
                renderContextFingerprintFor(frame, node),
                runtimePreview,
                selected,
                physicalScale,
                frame.zooming);
    }
    if (!cache.hit) {
        const uint64_t tileStartedAt = performanceObserver != nullptr
                ? performanceObserver->presentationTimestamp()
                : 0;
        Graphics imageGraphics(*cache.image);
        imageGraphics.addTransform(AffineTransform(
                physicalScale,
                0.f,
                -logicalBounds.getX() * physicalScale,
                0.f,
                physicalScale,
                -logicalBounds.getY() * physicalScale));
        paintNode(imageGraphics, frame, node);
        if (performanceObserver != nullptr) {
            performanceObserver->nodeTileCompleted(
                    node.id,
                    performanceObserver->presentationTimestamp() - tileStartedAt);
        }
    }
    nodeLayerCache.draw(graphics, cache);
}

UnisonPreviewContext NodeCanvasPresentation::unisonPreviewContextFor(
        const GraphExecutionPlan& plan,
        const String& unisonNodeId,
        UnisonPreviewContext fallback) {
    const auto directContext = std::find_if(
            plan.voiceContexts.begin(),
            plan.voiceContexts.end(),
            [&](const CompiledVoiceContext& candidate) {
                return candidate.nodeId == unisonNodeId;
            });
    if (directContext != plan.voiceContexts.end()) {
        fallback.voiceDurationSeconds = directContext->voiceDurationSeconds;
        fallback.pitchEnvelopeUnitValues = directContext->pitchEnvelopeUnitValues;
        fallback.pitchEnvelopeUnitValuesByLane
                = directContext->pitchEnvelopeUnitValuesByLane;
        return fallback;
    }
    std::vector<const Edge*> attachments;
    for (const auto& edge : plan.configurationAttachments) {
        if (edge.sourceNodeId == unisonNodeId
                && edge.attachmentType == AttachmentType::Unison) {
            attachments.push_back(&edge);
        }
    }
    if (attachments.size() != 1) {
        return fallback;
    }
    const Edge* attachment = attachments.front();
    const auto context = std::find_if(
            plan.voiceContexts.begin(),
            plan.voiceContexts.end(),
            [&](const CompiledVoiceContext& candidate) {
                return candidate.nodeId == attachment->destNodeId;
            });
    if (context != plan.voiceContexts.end()) {
        fallback.voiceDurationSeconds = context->voiceDurationSeconds;
        fallback.pitchEnvelopeUnitValues = context->pitchEnvelopeUnitValues;
        fallback.pitchEnvelopeUnitValuesByLane
                = context->pitchEnvelopeUnitValuesByLane;
    }
    return fallback;
}

Rectangle<float> NodeCanvasPresentation::globalProcessingIndicatorBounds(
        Rectangle<float> header,
        float zoom,
        bool besideAction) {
    if (header.isEmpty() || zoom <= 0.f) {
        return {};
    }
    Rectangle<float> result(24.f * zoom, 24.f * zoom);
    result.setCentre({
            header.getRight() - (besideAction ? 60.f : 20.f) * zoom,
            header.getCentreY()
    });
    return result;
}

void NodeCanvasPresentation::paintNode(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame,
        const Node& node) {
    const float zoom = frame.viewport.getZoom();
    const float scale = portScale(zoom);
    const Rectangle<float> nodeBounds = frame.viewport.toScreen(
            NodeCanvasScene::presentationWorldBounds(
                    frame.graph, node, frame.facts.edgeIndex()));
    if (node.kind == NodeKind::ModulationSource) {
        paintSingleModulationNode(graphics, frame, node, nodeBounds, zoom, scale);
        return;
    }
    if (node.kind == NodeKind::ModulationTriple) {
        paintTripleModulationNode(graphics, frame, node, nodeBounds, zoom, scale);
        return;
    }

    if (GraphEndpointNodeRenderer::isConnector(node.kind)) {
        GraphEndpointNodeRenderer::paintConnector(
                graphics, node.kind, nodeBounds, frame.viewport.getBounds(),
                zoom, isNodeSelected(frame, node.id));
    } else if (node.kind == NodeKind::SpectralLayer) {
        previewRenderer.paint(graphics, {
                node,
                nullptr,
                nodeBounds.reduced(5.f * zoom),
                profileFor(frame, node),
                zoom,
                true,
                frame.unisonPreviewContext
        });
    } else {
        const auto header = nodeBounds.withHeight(NodePreviewRenderer::headerHeight * zoom);
        const auto& capabilities = NodeViewModuleRegistry::instance()
                .moduleFor(node.kind).capabilities();
        const bool hasAction = supportsOperationPortLayout(node)
                || supportsSinglePortLayout(node)
                || capabilities.outputSideControl;
        const bool reservesHeaderRight = hasAction || node.kind == NodeKind::Envelope;
        const bool globalProcessing = frame.facts.audioScopeAnalysis().scopeFor(node.id)
                == AuthoredAudioScope::Global;
        const float existingReservation = globalProcessing
                ? (reservesHeaderRight ? 65.f : 24.f)
                : reservesHeaderRight ? 30.f : 0.f;
        const float titleRightReservation = ExplanationBadge::isVisible(node, frame.selectedNodeId)
                ? jmax(existingReservation, ExplanationBadge::titleReservation(node, globalProcessing))
                : existingReservation;
        paintNodeFrame(graphics, nodeBounds, zoom, isNodeSelected(frame, node.id),
                labelForNodeKind(node.kind), titleRightReservation);
        if (globalProcessing) {
            paintGlobalProcessingIcon(
                    graphics,
                    globalProcessingIndicatorBounds(header, zoom, reservesHeaderRight),
                    zoom);
        }

        if (node.kind == NodeKind::Envelope) {
            paintEnvelopePurposeIcon(graphics, node, header, zoom);
        }
        if (supportsOperationPortLayout(node)) {
            paintOperationAction(
                    graphics,
                    actionButton(nodeBounds, zoom),
                    scale,
                    nextOperationPortLayout(operationPortLayout(node)));
        } else if (supportsSinglePortLayout(node)) {
            paintSinglePortAction(
                    graphics,
                    actionButton(nodeBounds, zoom),
                    scale,
                    nextSinglePortLayout(singlePortLayout(node)));
        } else if (capabilities.outputSideControl) {
            paintOutputAction(
                    graphics,
                    actionButton(nodeBounds, zoom),
                    scale,
                    nextOutputPortSide(node));
        }

        const Rectangle<float> preview = previewRenderer.boundsFor(node, nodeBounds, zoom);
        if (node.kind == NodeKind::VoiceContext) {
            VoiceContextCompactEditor::paintNodeSummary(
                    graphics,
                    nodeBounds,
                    zoom,
                    node);
            VoiceContextCompactEditor::paintPortIcons(graphics, nodeBounds, zoom);
        } else if (node.kind == NodeKind::ScratchDefaultOverride) {
            const float iconSize = 24.f * zoom;
            NodeIconRenderer::paint(
                    graphics,
                    node.kind,
                    Rectangle<float>(iconSize, iconSize).withCentre(
                            nodeBounds.withTrimmedTop(header.getHeight()).getCentre()),
                    0.78f);
        } else {
            previewRenderer.paint(graphics, {
                    node,
                    frame.facts.previewFor(frame.snapshot, node.id),
                    preview,
                    profileFor(frame, node),
                    zoom,
                    true,
                    node.kind == NodeKind::Unison
                            ? unisonPreviewContextFor(
                                    frame.snapshot.compileResult.plan,
                                    node.id,
                                    frame.unisonPreviewContext)
                            : frame.unisonPreviewContext,
                    false,
                    hasLiveGainMeter(frame, node)
                            ? frame.liveOutputMeterLevels
                            : std::optional<OutputMeterLevels> {},
                    &frame.graph
            });
        }
    }

    const auto paintPort = [&](const Port& port) {
        const NodePortPresentation location = portPresentation(frame.viewport, node, port);
        const Colour colour = displayColour(node, port);
        if (port.connectionKind == ConnectionKind::ConfigurationAttachment) {
            paintAttachmentSocket(
                    graphics,
                    location.centre,
                    scale,
                    port,
                    colour);
            return;
        }
        paintRoundSocket(graphics, location.bounds, scale, colour, port.input);
    };

    if (node.kind != NodeKind::SpectralLayer) {
        for (const auto& port : node.inputs) {
            if (!NodeCanvasScene::snapOnlyInput(node, port, frame.facts.edgeIndex())
                    && !ModulationCableBundle::hidesIndividualPort(node, port)
                    && (MeshDimensionality::inputActive(node, port.id)
                        || !frame.facts.edgeIndex().edgesToInput(node.id, port.id).empty())) {
                paintPort(port);
            }
        }

        for (const auto& port : node.outputs) {
            paintPort(port);
        }
    }

    if (ModulationCableBundle::socketVisible(node, frame.facts.edgeIndex())) {
        NodeCableRenderer::paintModulationSocket(
                graphics,
                frame.viewport.toScreen(
                        ModulationCableBundle::worldCentre(node, true)),
                ModulationCableBundle::socketDiameter * scale,
                false,
                ModulationCableBundle::destinationIncludesYellow(node),
                MeshDimensionality::dimensions(node).cornerMask());
    }
}

void NodeCanvasPresentation::paintInputQuickCreateHover(
        Graphics& graphics,
        const NodeCanvasPresentationFrame& frame) {
    if (frame.hoverText.isEmpty() || frame.canvasOcclusion.contains(frame.pointer)) {
        return;
    }
    const auto target = NodeCanvasHitTester().hitTest(scene.snapshot(), frame.pointer);
    if (!target.has_value() || target->kind != NodeSceneTargetKind::InputPort) {
        return;
    }
    const Node* node = frame.graph.findNode(target->nodeId);
    if (!NodeInputQuickCreate::canCreate(
            node, target->portAddress(), frame.facts.edgeIndex())) {
        return;
    }

    const Point<float> socket = frame.viewport.toScreen(
            NodeInputQuickCreate::socketWorldCentre(*node, target->portAddress()));
    const float rowHeight = NodePortGeometry::sidePortSpacing * frame.viewport.getZoom();
    const Rectangle<float> badge = NodeInputQuickCreate::badgeBounds(
            socket, frame.viewport.getZoom());
    const Point<float> centre = badge.getCentre();
    const float diameter = badge.getWidth();
    const float arm = jmin(3.6f, diameter * 0.25f);
    const float padding = jmin(2.f, (rowHeight - diameter) * 0.5f);
    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.96f));
    graphics.fillEllipse(badge.expanded(padding));
    graphics.setColour(CanvasChromePalette::text.withAlpha(0.94f));
    graphics.drawEllipse(badge, 1.f);
    graphics.drawLine(centre.x - arm, centre.y, centre.x + arm, centre.y, 1.25f);
    graphics.drawLine(centre.x, centre.y - arm, centre.x, centre.y + arm, 1.25f);
}

NodePortPresentation NodeCanvasPresentation::portPresentation(
        const NodeCanvasViewport& viewport,
        const Node& node,
        const Port& port) {
    const Point<float> centre = viewport.toScreen(NodeCanvasScene::portWorldCentre(node, port));
    const float radius = NodePortGeometry::socketDiameter
            * portScale(viewport.getZoom())
            * 0.5f;
    return {
            Rectangle<float>(centre.x - radius, centre.y - radius, radius * 2.f, radius * 2.f),
            centre
    };
}

TrimeshRenderProfile NodeCanvasPresentation::profileFor(
        const NodeCanvasPresentationFrame& frame,
        const Node& node) const {
    return TrimeshRenderProfile::fromSemantic(renderSemanticFor(frame, node));
}

NodeRenderSemantic NodeCanvasPresentation::renderSemanticFor(
        const NodeCanvasPresentationFrame& frame,
        const Node& node) const {
    NodeRenderSemantic semantic = frame.facts.renderSemanticForNodeOutput(
            frame.graph, node.id, "out");
    if (semantic.domain == PortDomain::ControlSignal && !node.outputs.empty()) {
        semantic.domain = node.outputs.front().domain;
    }

    return semantic;
}

uint64_t NodeCanvasPresentation::renderContextFingerprintFor(
        const NodeCanvasPresentationFrame& frame,
        const Node& node) const {
    const NodeRenderSemantic semantic = renderSemanticFor(frame, node);

    FingerprintBuilder fingerprint;
    fingerprint
            .add((uint64_t) semantic.domain)
            .add((uint64_t) semantic.scalePolicy)
            .add((uint64_t) semantic.role);
    if (node.kind == NodeKind::TrilinearMesh) {
        fingerprint.add(GuideCurveMeshPreparation::configurationKey(frame.graph, node.id));
        const int styleSignature = TrimeshRenderProfile::fromSemantic(semantic)
                .getSurfaceStyle().materialStyleSignature();
        fingerprint.add((uint64_t) (styleSignature + 1));
    }
    if (hasLiveGainMeter(frame, node) && frame.liveOutputMeterLevels.has_value()) {
        uint32_t leftBits {};
        uint32_t rightBits {};
        std::memcpy(&leftBits, &frame.liveOutputMeterLevels->left, sizeof(leftBits));
        std::memcpy(&rightBits, &frame.liveOutputMeterLevels->right, sizeof(rightBits));
        fingerprint.add(leftBits).add(rightBits);
    }
    if (node.kind == NodeKind::Unison) {
        fingerprint.add(unisonContextFingerprint(unisonPreviewContextFor(
                frame.snapshot.compileResult.plan,
                node.id,
                frame.unisonPreviewContext)));
    } else if (node.kind == NodeKind::VoiceContext) {
        fingerprint.add(unisonContextFingerprint(frame.unisonPreviewContext));
    }
    return fingerprint.value();
}

void NodeCanvasPresentation::renderOpenGLEffectPreviews(
        const NodeCanvasPresentationFrame& frame,
        float scaleFactor) {
    const auto visibleArea = frame.canvasBounds;
    for (const auto& node : frame.graph.getNodes()) {
        if (!frame.graph.isNodeVisible(node.id)) {
            continue;
        }
        const Rectangle<float> nodeBounds = frame.viewport.toScreen(
                NodeCanvasScene::presentationWorldBounds(
                        frame.graph, node, frame.facts.edgeIndex()));
        if (!nodeBounds.intersects(visibleArea)
                || (!frame.canvasOcclusion.isEmpty()
                    && frame.canvasOcclusion.intersects(nodeBounds))) {
            continue;
        }

        // Capture the whole tile even when only a sliver of the node is visible.
        const auto preview = NodePreviewRenderer::boundsFor(node, nodeBounds, frame.viewport.getZoom());
        previewRenderer.renderOpenGL(node, preview.withPosition(frame.canvasBounds.getPosition()), scaleFactor);
    }
}

}
