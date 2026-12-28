#include <array>
#include <cmath>
#include <utility>

#include "UI/NodeCanvasAutomationInspector.h"
#include "UI/Editors/MorphSpaceLayout.h"
#include "UI/NodeCanvasEditorCoordinator.h"
#include "Graph/MeshDimensionality.h"
#include "UI/ExplanationEditor.h"

#include "UI/SignalProbeDetailView.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Guide/GuideHeatmapAsset.h"
#include "Nodes/Trimesh/Editor/TrimeshExpandedEditorComponent.h"
#include "Nodes/Trimesh/Editor/TrimeshWidget.h"
#include "Runtime/GraphPresentationFacts.h"
#include "UI/NodeViewModule.h"
#include "UI/NodePreviewRenderer.h"
#include "UI/OutputMeterPresentation.h"

namespace CycleV2 {

namespace {

constexpr float kExpandedEditorHeaderHeight = 34.f;

String updateProductLabel(UpdateProduct product) {
    switch (product) {
        case UpdateProduct::LocalSlice:          return "LocalSlice";
        case UpdateProduct::LocalSurface:        return "LocalSurface";
        case UpdateProduct::InteractionOverlay:  return "InteractionOverlay";
        case UpdateProduct::CompactPreview:      return "CompactPreview";
        case UpdateProduct::PreviewTraversal:    return "PreviewTraversal";
        case UpdateProduct::ProbePreview:        return "ProbePreview";
        case UpdateProduct::AudioConfiguration:  return "AudioConfiguration";
        case UpdateProduct::DurablePublication:  return "DurablePublication";
    }
    return "Unknown";
}

String updatePhaseLabel(UpdateTracePhase phase) {
    switch (phase) {
        case UpdateTracePhase::Dirtied:                  return "Dirtied";
        case UpdateTracePhase::Started:                  return "Started";
        case UpdateTracePhase::Completed:                return "Completed";
        case UpdateTracePhase::Published:                return "Published";
        case UpdateTracePhase::AlreadyCurrent:           return "AlreadyCurrent";
        case UpdateTracePhase::NotObserved:              return "NotObserved";
        case UpdateTracePhase::DeferredUntilCommit:      return "DeferredUntilCommit";
        case UpdateTracePhase::SupersededBeforeStart:    return "SupersededBeforeStart";
        case UpdateTracePhase::CancelledDuringExecution: return "CancelledDuringExecution";
        case UpdateTracePhase::StaleResultDiscarded:     return "StaleResultDiscarded";
        case UpdateTracePhase::NoEffectiveChange:        return "NoEffectiveChange";
        case UpdateTracePhase::InvariantViolation:       return "InvariantViolation";
    }
    return "Unknown";
}

String guideFieldLabel(GuideCurveField field) {
    switch (field) {
        case GuideCurveField::Time:       return "time";
        case GuideCurveField::Red:        return "red";
        case GuideCurveField::Blue:       return "blue";
        case GuideCurveField::Phase:      return "phase";
        case GuideCurveField::Amplitude:  return "amp";
        case GuideCurveField::Curve:      return "curve";
    }
    return {};
}

String portSideLabel(PortSide side) {
    switch (side) {
        case PortSide::Left:   return "left";
        case PortSide::Top:    return "top";
        case PortSide::Right:  return "right";
        case PortSide::Bottom: return "bottom";
    }
    return {};
}

class AutomationValueEncoder {
public:
    static var rectangleToVar(Rectangle<float> bounds) {
        auto* object = new DynamicObject();
        object->setProperty("x", bounds.getX());
        object->setProperty("y", bounds.getY());
        object->setProperty("width", bounds.getWidth());
        object->setProperty("height", bounds.getHeight());
        return object;
    }

    static var pointToVar(Point<float> point) {
        auto* object = new DynamicObject();
        object->setProperty("x", point.x);
        object->setProperty("y", point.y);
        return object;
    }

    static Rectangle<float> rectangleFromVar(const var& value) {
        const auto* object = value.getDynamicObject();
        if (object == nullptr) {
            return {};
        }
        return {
            static_cast<float>(object->getProperty("x")),
            static_cast<float>(object->getProperty("y")),
            static_cast<float>(object->getProperty("width")),
            static_cast<float>(object->getProperty("height"))
        };
    }

    static var pointerTargetToVar(const String& id, const String& kind, Rectangle<float> bounds,
                                  const String& nodeId = {}, const String& portId = {}, bool input = false,
                                  const String& parameterId = {}, const String& axis = {}) {
        auto* object = new DynamicObject();
        object->setProperty("id", id);
        object->setProperty("kind", kind);
        object->setProperty("bounds", rectangleToVar(bounds));
        object->setProperty("centre", pointToVar(bounds.getCentre()));

        if (nodeId.isNotEmpty()) {
            object->setProperty("nodeId", nodeId);
        }
        if (portId.isNotEmpty()) {
            object->setProperty("portId", portId);
            object->setProperty("input", input);
        }
        if (parameterId.isNotEmpty()) {
            object->setProperty("parameterId", parameterId);
        }
        if (axis.isNotEmpty()) {
            object->setProperty("axis", axis);
        }

        return object;
    }

    static void addMorphFaceTargets(Array<var>& targets, const Node& node, Rectangle<float> diagram) {
        const MorphSpaceLayout space(diagram, MorphDimensions(3));
        constexpr const char* names[] { "yellow", "red", "blue" };
        for (int axis = 0; axis < 3; ++axis) {
            const auto origin = space.cubeFacePoint(axis, 0.f, 0.f);
            const auto first = space.cubeFacePoint(axis, 1.f, 0.f);
            const auto second = space.cubeFacePoint(axis, 0.f, 1.f);
            const Point<float> points[] { origin, first, second, space.cubeFacePoint(axis, 1.f, 1.f) };
            var target = pointerTargetToVar("expanded:" + node.id + ".morphFace." + names[axis],
                    "morphCubeFace", Rectangle<float>::findAreaContainingPoints(points, 4), node.id);
            auto* encoded = target.getDynamicObject();
            encoded->setProperty("firstVector", pointToVar(first - origin));
            encoded->setProperty("secondVector", pointToVar(second - origin));
            targets.add(target);
        }
    }

    static var portToVar(const Port& port) {
        auto* object = new DynamicObject();
        object->setProperty("id", port.id);
        object->setProperty("label", port.label);
        object->setProperty("domain", labelForDomain(port.domain));
        object->setProperty("channelLayout", labelForChannelLayout(port.channelLayout));
        object->setProperty("purpose", port.purpose == PortPurpose::ScratchAttachment ? "scratchAttachment" : "signal");
        object->setProperty("input", port.input);
        object->setProperty("side", portSideLabel(port.side));
        return object;
    }

    static var parameterToVar(const NodeParameter& parameter) {
        auto* object = new DynamicObject();
        object->setProperty("id", parameter.id);
        object->setProperty("label", parameter.label);
        object->setProperty("value", parameter.value);
        return object;
    }

    static var edgeToVar(const Edge& edge) {
        auto* object = new DynamicObject();
        object->setProperty("sourceNodeId", edge.sourceNodeId);
        object->setProperty("sourcePortId", edge.sourcePortId);
        object->setProperty("destNodeId", edge.destNodeId);
        object->setProperty("destPortId", edge.destPortId);
        object->setProperty("domain", labelForDomain(edge.domain));
        object->setProperty("attachment", edge.isAttachment());
        object->setProperty("connectionKind", idForConnectionKind(edge.connectionKind));
        object->setProperty("attachmentType", idForAttachmentType(edge.attachmentType));
        return object;
    }

    static var probeToVar(const SignalProbe& probe) {
        auto* object = new DynamicObject();
        object->setProperty("id", probe.id);
        object->setProperty("sourceNodeId", probe.sourceNodeId);
        object->setProperty("sourcePortId", probe.sourcePortId);
        object->setProperty("anchorDestNodeId", probe.anchorDestNodeId);
        object->setProperty("anchorDestPortId", probe.anchorDestPortId);
        object->setProperty("label", probe.label);
        object->setProperty("view", idForPresetPreviewView(probe.view));
        object->setProperty("tapPosition", probe.tapPosition);
        object->setProperty("railOrder", probe.railOrder);
        object->setProperty("connected", probe.sourceNodeId.isNotEmpty());
        if (probe.canvasPosition.has_value()) {
            object->setProperty("canvasX", probe.canvasPosition->x);
            object->setProperty("canvasY", probe.canvasPosition->y);
        }
        return object;
    }

    static var probePreviewStatsToVar(const GraphPreviewResult::SignalProbePreview& preview) {
        auto* object = new DynamicObject();
        double absoluteTotal = 0.0;
        float gridPeak {};
        for (float value : preview.values) {
            absoluteTotal += (double) (value >= 0.f ? value : -value);
            gridPeak = jmax(gridPeak, std::abs(value));
        }
        object->setProperty("probeId", preview.probeId);
        object->setProperty("connected", preview.connected);
        object->setProperty("domain", labelForDomain(preview.domain));
        object->setProperty("gridColumns", (int) preview.gridColumns);
        object->setProperty("gridRows", (int) preview.gridRows);
        object->setProperty("noteOffTime", preview.noteOffTime);
        object->setProperty("releaseDuration", preview.releaseDuration);
        object->setProperty("sampleCount", (int) preview.values.size());
        object->setProperty("absoluteSum", absoluteTotal);
        object->setProperty("gridPeak", gridPeak);
        object->setProperty("waveformSamples", preview.waveform != nullptr ? (int) preview.waveform->size() : 0);
        float waveformPeak {};
        int waveformOverUnitySamples {};
        if (preview.waveform != nullptr) {
            for (const float sample : *preview.waveform) {
                const float magnitude = std::abs(sample);
                waveformPeak = jmax(waveformPeak, magnitude);
                waveformOverUnitySamples += magnitude > 1.f ? 1 : 0;
            }
        }
        object->setProperty("waveformPeak", waveformPeak);
        object->setProperty("waveformOverUnitySamples", waveformOverUnitySamples);
        return object;
    }

    static String labelForPreviewRole(PreviewModuleRole role) {
        switch (role) {
        case PreviewModuleRole::Waveform:
            return "Waveform";
        case PreviewModuleRole::Image:
            return "Image";
        case PreviewModuleRole::MeshSurface:
            return "Mesh Surface";
        case PreviewModuleRole::SpectrumMagnitude:
            return "Spectrum Magnitude";
        case PreviewModuleRole::SpectrumPhase:
            return "Spectrum Phase";
        case PreviewModuleRole::Envelope:
            return "Envelope";
        case PreviewModuleRole::ImpulseResponse:
            return "Impulse Response";
        case PreviewModuleRole::Waveshaper:
            return "Waveshaper";
        case PreviewModuleRole::ReverbSpectrogram:
            return "Reverb Spectrogram";
        case PreviewModuleRole::EqualizerResponse:
            return "Equalizer Response";
        case PreviewModuleRole::OutputMeters:
            return "Output Meters";
        case PreviewModuleRole::VoiceContext:
            return "Voice Context";
        case PreviewModuleRole::SignalSpy:
            return "Signal Spy";
        case PreviewModuleRole::ModulationSource:
            return "Modulation Source";
        case PreviewModuleRole::Generic:
            return "Generic";
        case PreviewModuleRole::None:
        default:
            return "None";
        }
    }

    static var previewStatsToVar(const NodePreviewResult& preview) {
        auto* object = new DynamicObject();
        const auto& values = preview.primary;
        float minimum = values.empty() ? 0.f : values.front();
        float maximum = minimum;
        double total = 0.0;
        double absoluteTotal = 0.0;

        for (float value : values) {
            minimum = jmin(minimum, value);
            maximum = jmax(maximum, value);
            total += (double) value;
            absoluteTotal += (double) (value >= 0.f ? value : -value);
        }

        const double count = (double) jmax(1, (int) values.size());
        object->setProperty("nodeId", preview.nodeId);
        object->setProperty("role", labelForPreviewRole(preview.role));
        object->setProperty("domain", labelForDomain(preview.domain));
        object->setProperty("gridColumns", (int) preview.gridColumns);
        object->setProperty("gridRows", (int) preview.gridRows);
        object->setProperty("sampleCount", (int) values.size());
        object->setProperty(
                "contentFingerprint",
                String((int64_t) nodePreviewResultFingerprint(preview)));
        object->setProperty("contentRevision", String((int64_t) preview.contentRevision));
        object->setProperty("minimum", minimum);
        object->setProperty("maximum", maximum);
        object->setProperty("mean", total / count);
        object->setProperty("absoluteSum", absoluteTotal);
        return object;
    }

    static var audioMetricsToVar(const SignalPayload& payload, double sampleRate) {
        auto* object = new DynamicObject();
        const auto& samples = payload.block.samples;
        double sumSquares = 0.0;
        float peak = 0.f;

        for (float sample : samples) {
            const float magnitude = sample >= 0.f ? sample : -sample;
            peak = jmax(peak, magnitude);
            sumSquares += (double) sample * (double) sample;
        }

        const double sampleCount = (double) jmax(1, (int) samples.size());
        object->setProperty("sampleRate", sampleRate);
        object->setProperty("channels", 1);
        object->setProperty("samples", (int) samples.size());
        object->setProperty("durationMs", sampleRate > 0.0 ? 1000.0 * (double) samples.size() / sampleRate : 0.0);
        object->setProperty("peak", peak);
        object->setProperty("rms", std::sqrt(sumSquares / sampleCount));
        object->setProperty("domain", labelForDomain(payload.domain));
        object->setProperty("channelLayout", labelForChannelLayout(payload.channelLayout));
        return object;
    }

    static String trimeshHitRegionKind(TrimeshExpandedHitRegionKind kind) {
        switch (kind) {
        case TrimeshExpandedHitRegionKind::MorphSpace:
            return "trimeshMorphSpace";
        case TrimeshExpandedHitRegionKind::MorphControl:
            return "trimeshMorphRail";
        case TrimeshExpandedHitRegionKind::OutputScale:
            return "trimeshOutputScale";
        case TrimeshExpandedHitRegionKind::PrimaryAxis:
            return "trimeshPrimaryAxis";
        case TrimeshExpandedHitRegionKind::LinkToggle:
            return "trimeshLinkToggle";
        case TrimeshExpandedHitRegionKind::VertexParameter:
            return "trimeshVertexParameter";
        case TrimeshExpandedHitRegionKind::VertexGuideGain:
            return "trimeshVertexGuideGain";
        case TrimeshExpandedHitRegionKind::VertexGuideAttachment:
            return "trimeshVertexGuideAttachment";
        }

        return "trimeshControl";
    }

    static Rectangle<float> expandedEditorBounds(
            Rectangle<float> canvasContentBounds,
            const Node& node) {
        return NodeCanvasEditorCoordinator::boundsFor(&node, canvasContentBounds);
    }

    static Rectangle<float> expandedEditorCloseButton(Rectangle<float> panel) {
        return Rectangle<float>(22.f, 22.f)
                .withCentre({ panel.getRight() - 22.f, panel.getY() + kExpandedEditorHeaderHeight * 0.5f });
    }

    static void addEnvelopeModeTargets(
            Array<var>& targets,
            const Node& node,
            Rectangle<float> panel,
            const DynamicObject& curveEditorState) {
        const var options = curveEditorState.getProperty("modeOptions");
        if (!options.isArray()) {
            return;
        }

        for (const var& option : *options.getArray()) {
            const auto* object = option.getDynamicObject();
            if (object == nullptr) {
                continue;
            }
            const String mode = object->getProperty("id").toString();
            const Rectangle<float> bounds = AutomationValueEncoder::rectangleFromVar(
                    object->getProperty("bounds")).translated(panel.getX(), panel.getY());
            targets.add(pointerTargetToVar(
                    "expanded:" + node.id + ".envelopeMode." + mode,
                    "envelopeMode",
                    bounds,
                    node.id,
                    {},
                    false,
                    "purpose",
                    mode));
        }
    }

    static void addEnvelopeActionTargets(
            Array<var>& targets,
            const Node& node,
            Rectangle<float> panel,
            const DynamicObject& curveEditorState) {
        const std::array<std::pair<const char*, const char*>, 10> actions {{
            { "loop", "loopBounds" },
            { "sustain", "sustainBounds" },
            { "yellowLink", "yellowLinkBounds" },
            { "morphSpace", "morphInputBounds" },
            { "redLink", "redLinkBounds" },
            { "blueLink", "blueLinkBounds" },
            { "linear", "linearAxisScaleBounds" },
            { "logarithmic", "logarithmicAxisScaleBounds" },
            { "fitVertical", "fitVerticalBounds" },
            { "fullVertical", "fullVerticalBounds" }
        }};
        for (const auto& [id, boundsProperty] : actions) {
            if ((String(id) == "linear" || String(id) == "logarithmic")
                    && !(bool) curveEditorState.getProperty("axisScaleVisible")) {
                continue;
            }
            const auto bounds = AutomationValueEncoder::rectangleFromVar(
                    curveEditorState.getProperty(boundsProperty)).translated(
                            panel.getX(), panel.getY());
            targets.add(pointerTargetToVar(
                    "expanded:" + node.id + ".envelopeAction." + id,
                    "envelopeAction",
                    bounds,
                    node.id,
                    {},
                    false,
                    id));
        }
    }

    static void addEnvelopeTargets(
            Array<var>& targets,
            const Node& node,
            Rectangle<float> panel,
            const NodeEditorHost& editorHost) {
        DynamicObject editorState;
        editorHost.appendAutomationState(editorState);
        const var curveEditorAutomation = editorState.getProperty("effect2D");
        const auto* curveEditorState = curveEditorAutomation.getDynamicObject();
        if (curveEditorState == nullptr) {
            return;
        }
        addEnvelopeModeTargets(targets, node, panel, *curveEditorState);
        addEnvelopeActionTargets(targets, node, panel, *curveEditorState);
        if (const auto* axes = curveEditorState->getProperty("primaryAxisButtons").getArray()) {
            for (const auto& axis : *axes) {
                const String id = axis.getProperty("id", {}).toString();
                const auto bounds = AutomationValueEncoder::rectangleFromVar(axis.getProperty("bounds", {}))
                        .translated(panel.getX(), panel.getY());
                targets.add(pointerTargetToVar("expanded:" + node.id + ".envelopePrimaryAxis." + id,
                        "envelopePrimaryAxis", bounds, node.id));
            }
        }
        if ((int) curveEditorState->getProperty("dimensionCount") == 3) {
            addMorphFaceTargets(targets, node, AutomationValueEncoder::rectangleFromVar(
                    curveEditorState->getProperty("morphPlaneBounds")).translated(panel.getX(), panel.getY()));
        }
        const auto addZoomTargets = [&](const var& zoom, const var& frame, const String& family) {
            const auto origin = AutomationValueEncoder::rectangleFromVar(frame).getPosition() + panel.getPosition();
            for (const String axis : { "horizontal", "vertical" }) {
                const auto control = zoom.getProperty(axis, {});
                if ((bool) control.getProperty("visible", false)) {
                    const auto bounds = AutomationValueEncoder::rectangleFromVar(control).translated(origin.x, origin.y);
                    targets.add(pointerTargetToVar("expanded:" + node.id + ".envelopeZoom." + family + "." + axis,
                            "envelopeZoom", bounds, node.id));
                }
            }
            if (family == "surface") {
                const auto bounds = AutomationValueEncoder::rectangleFromVar(zoom.getProperty("viewport", {}))
                        .translated(origin.x, origin.y);
                targets.add(pointerTargetToVar("expanded:" + node.id + ".envelopeSurface",
                        "envelopeSurface", bounds, node.id));
            }
        };
        const auto panelState = curveEditorState->getProperty("panelState");
        addZoomTargets(panelState.getProperty("zoomControls", {}), curveEditorState->getProperty("panelFrameBounds"), "curve");
        if ((int) curveEditorState->getProperty("dimensionCount") > 0) {
            addZoomTargets(panelState.getProperty("morphSurface", {}).getProperty("zoomControls", {}),
                    curveEditorState->getProperty("morphSurfaceBounds"), "surface");
        }

        const auto* parameterRails = curveEditorState->getProperty(
                "vertexParameterRails").getArray();
        if (parameterRails == nullptr) {
            return;
        }
        for (const auto& parameterValue : *parameterRails) {
            const auto* parameter = parameterValue.getDynamicObject();
            if (parameter == nullptr) {
                continue;
            }
            const String field = parameter->getProperty("id").toString()
                    .fromLastOccurrenceOf(".", false, false);
            const String parameterId = parameter->getProperty("id").toString();
            if (parameterId != "guide.time") {
                const auto bounds = AutomationValueEncoder::rectangleFromVar(parameter->getProperty("bounds"))
                        .translated(panel.getX(), panel.getY());
                targets.add(pointerTargetToVar("expanded:" + node.id + ".envelopeVertexParameter." + parameterId,
                        "envelopeVertexControl", bounds, node.id));
            }
            const std::array<std::pair<const char*, const char*>, 2> guideControls {{
                    { "envelopeGuide", "guideBounds" },
                    { "envelopeGuideGain", "guideGainBounds" }
            }};
            for (const auto& [suffix, property] : guideControls) {
                const auto bounds = AutomationValueEncoder::rectangleFromVar(
                        parameter->getProperty(property)).translated(
                                panel.getX(), panel.getY());
                if (bounds.isEmpty()) {
                    continue;
                }
                targets.add(pointerTargetToVar(
                        "expanded:" + node.id + "." + suffix + "." + field,
                        "envelopeGuideControl",
                        bounds,
                        node.id));
            }
        }
    }

    static void addModulationTargets(Array<var>& targets, const Node& node,
            Rectangle<float> panel, const NodeEditorHost& editorHost) {
        DynamicObject state;
        editorHost.appendAutomationState(state);
        const bool triple = node.kind == NodeKind::ModulationTriple;
        const auto root = state.getProperty(triple ? "modulationTriple" : "modulationSource");
        const auto addRow = [&](const var& row, const String& prefix) {
            const auto rowBounds = AutomationValueEncoder::rectangleFromVar(row.getProperty("rowBounds", {}));
            for (const String kind : { "constant", "controller" }) {
                if (!(bool) row.getProperty(kind + "Visible", false)) {
                    continue;
                }
                const auto control = row.getProperty(kind + "Control", {});
                for (const String part : { "track", "value" }) {
                    const auto bounds = AutomationValueEncoder::rectangleFromVar(control.getProperty(part, {}))
                            .translated(panel.getX() + rowBounds.getX(), panel.getY() + rowBounds.getY());
                    const String suffix = part == "value" ? "Value" : "";
                    targets.add(pointerTargetToVar("expanded:" + node.id + ".modulation." + prefix + "." + kind + suffix,
                            "modulationProperty", bounds, node.id));
                }
            }
        };
        if (!triple) {
            addRow(root, "source");
            return;
        }
        for (const String axis : { "yellow", "red", "blue" }) {
            addRow(root.getProperty(axis, {}), axis);
            addRow(root.getProperty("envelope", {}).getProperty(axis, {}),
                    "envelope" + axis.substring(0, 1).toUpperCase() + axis.substring(1));
        }
    }

    static void addEffectParameterTargets(
            Array<var>& targets,
            const Node& node,
            Rectangle<float> panel,
            const NodeEditorHost& editorHost) {
        DynamicObject editorState;
        editorHost.appendAutomationState(editorState);
        const var effectStateValue = editorState.getProperty("effectParameters");
        const auto* effectState = effectStateValue.getDynamicObject();
        if (effectState == nullptr) {
            return;
        }
        const var controlsValue = effectState->getProperty("controls");
        const auto* controls = controlsValue.getArray();
        if (controls == nullptr) {
            return;
        }
        for (const auto& control : *controls) {
            const auto* object = control.getDynamicObject();
            if (object == nullptr) {
                continue;
            }
            const String id = object->getProperty("id").toString();
            const auto bounds = AutomationValueEncoder::rectangleFromVar(
                    object->getProperty("sliderBounds")).translated(
                            panel.getX(), panel.getY());
            targets.add(pointerTargetToVar(
                    "expanded:" + node.id + ".parameter." + id,
                    "effectParameter",
                    bounds,
                    node.id,
                    {},
                    false,
                    id));
        }
    }

    static void addExpandedEditorTargets(
            Array<var>& targets,
            const Node& node,
            Rectangle<float> canvasContentBounds,
            const NodeEditorHost& editorHost) {
        const Component* editorComponent = editorHost.component();
        const bool hostedComponentReady = editorComponent != nullptr
                && editorComponent->isShowing()
                && !editorComponent->getLocalBounds().isEmpty();
        const bool requiresHostedComponent = NodeViewModuleRegistry::instance()
                .moduleFor(node.kind).capabilities().hostedEditor;
        const bool nativeReady = hostedComponentReady || !requiresHostedComponent;
        Rectangle<float> panel = editorComponent != nullptr
                ? editorComponent->getBounds().toFloat()
                : expandedEditorBounds(canvasContentBounds, node);
        const int firstExpandedTarget = targets.size();
        targets.add(pointerTargetToVar("expanded:" + node.id, "expandedEditor", panel, node.id));
        targets.add(pointerTargetToVar("expanded:" + node.id + ".close", "expandedCloseButton",
                                       expandedEditorCloseButton(panel), node.id));

        if (node.kind == NodeKind::TrilinearMesh) {
            Rectangle<float> content = panel;
            content.removeFromTop(kExpandedEditorHeaderHeight);
            content = content.reduced(10.f, 8.f);

            const int count = MeshDimensionality::dimensions(node).axisCount();
            if (count > 0) {
                targets.add(pointerTargetToVar("expanded:" + node.id + ".panel3D", "trimeshPanel3D",
                        TrimeshWidget::expandedGridPanelContentBounds(content, count), node.id));
            }
            targets.add(pointerTargetToVar("expanded:" + node.id + ".panel2D", "trimeshPanel2D",
                                           TrimeshWidget::expandedWavePanelContentBounds(content, count), node.id));

            const auto* trimeshEditor = dynamic_cast<const TrimeshExpandedEditorComponent*>(
                    editorComponent);
            const bool showOutputScale = trimeshEditor != nullptr
                    && trimeshEditor->showsOutputScale();
            if (count == 3 && trimeshEditor != nullptr) {
                addMorphFaceTargets(targets, node,
                        trimeshEditor->morphDiagramBounds().translated(panel.getX(), panel.getY()));
            }
            for (const auto& region : TrimeshWidget::expandedControlHitRegions(
                    content,
                    showOutputScale,
                    trimeshEditor != nullptr
                            ? trimeshEditor->outputScaleParameterId()
                            : "range", count)) {
                const String kind = trimeshHitRegionKind(region.kind);
                const String suffix = region.parameterId.isNotEmpty() ? region.parameterId : region.axisValue;
                const Rectangle<float> targetBounds =
                        region.kind == TrimeshExpandedHitRegionKind::VertexParameter
                        ? region.bounds.reduced(5.f, 8.f)
                        : region.bounds;
                targets.add(pointerTargetToVar("expanded:" + node.id + "." + kind + "." + suffix, kind, targetBounds,
                                               node.id, {}, false, region.parameterId, region.axisValue));
            }
        } else {
            addEffectParameterTargets(targets, node, panel, editorHost);
            if (node.kind == NodeKind::ModulationTriple || node.kind == NodeKind::ModulationSource) {
                addModulationTargets(targets, node, panel, editorHost);
            }
            if (node.kind == NodeKind::Envelope) {
                addEnvelopeTargets(targets, node, panel, editorHost);
            }

            if (!editorHost.panelBoundsForAutomation().isEmpty()) {
                const Rectangle<float> panelHost =
                        editorHost.panelBoundsForAutomation().translated(panel.getX(), panel.getY());
                targets.add(pointerTargetToVar(
                        "expanded:" + node.id + ".panel2D",
                        "effect2DPanel",
                        panelHost,
                        node.id));
            }
        }

        if (MeshDimensionality::applies(node.kind) && editorComponent != nullptr) {
            std::vector<const Component*> pending { editorComponent };
            while (!pending.empty()) {
                const auto* child = pending.back();
                pending.pop_back();
                const String id = child->getComponentID();
                if (id.startsWith("meshDimensions.")) {
                    const auto bounds = editorComponent->getLocalArea(child, child->getLocalBounds())
                            .toFloat().translated(panel.getX(), panel.getY());
                    targets.add(pointerTargetToVar("expanded:" + node.id + "." + id,
                            "meshDimension", bounds, node.id));
                }
                for (int index = 0; index < child->getNumChildComponents(); ++index) {
                    pending.push_back(child->getChildComponent(index));
                }
            }
        }

        for (int i = firstExpandedTarget; i < targets.size(); ++i) {
            auto* target = targets.getReference(i).getDynamicObject();
            if (target == nullptr) {
                continue;
            }

            target->setProperty("nativeReady", nativeReady);
            if (!hostedComponentReady) {
                continue;
            }

            const Rectangle<float> bounds = rectangleFromVar(target->getProperty("bounds"));
            const Point<float> editorLocalOrigin = bounds.getPosition() - panel.getPosition();
            const Rectangle<int> editorLocalBounds(
                    roundToInt(editorLocalOrigin.x),
                    roundToInt(editorLocalOrigin.y),
                    roundToInt(bounds.getWidth()),
                    roundToInt(bounds.getHeight()));
            target->setProperty(
                    "screenBounds",
                    rectangleToVar(editorComponent->localAreaToGlobal(editorLocalBounds).toFloat()));
        }
    }
};

}

NodeCanvasAutomationInspector::NodeCanvasAutomationInspector(NodeCanvasAutomationContext contextToUse) :
        context(contextToUse) {
}

var NodeCanvasAutomationInspector::exportState(const NodeCanvasAutomationPresentation& state) const {
    const NodeGraph& graph = context.document.graph();
    const auto& compileResult = context.presentation.compileResult();
    const auto& runtimeTrace = context.presentation.runtimeTrace();
    const auto& previewResult = context.presentation.previewResult();
    auto* root = new DynamicObject();
    root->setProperty("schema", "cycle-v2-automation-state.v1");
    root->setProperty("width", context.canvas.getWidth());
    root->setProperty("height", context.canvas.getHeight());
    root->setProperty("zoom", context.viewport.getZoom());
    root->setProperty("panX", context.viewport.getPan().x);
    root->setProperty("panY", context.viewport.getPan().y);
    root->setProperty("selectedNodeId", state.selectedNodeId);
    Array<var> selectedNodeIds;
    for (const auto& nodeId : state.selectedNodeIds) {
        selectedNodeIds.add(nodeId);
    }
    root->setProperty("selectedNodeIds", selectedNodeIds);
    root->setProperty("selectedNodeCount", selectedNodeIds.size());
    root->setProperty("expandedNodeId", state.expandedNodeId);
    root->setProperty("sidebarTab", state.sidebarTab);
    root->setProperty("selectedEdgeIndex", state.selectedEdgeIndex);
    root->setProperty("hoveredEdgeIndex", state.hoveredEdgeIndex);
    root->setProperty("documentDirty", context.document.isDirty());
    root->setProperty("documentRevision", (int64) context.document.revision());
    root->setProperty("graphRevision", (int64) graph.getRevision());
    root->setProperty("canUndo", context.document.canUndo());
    root->setProperty("canRedo", context.document.canRedo());
    root->setProperty("documentFile", context.document.file().getFullPathName());
    root->setProperty("previewVoiceLengthSeconds", state.previewVoiceLengthSeconds);
    root->setProperty("editStatusMessage", state.editStatusMessage);
    root->setProperty("hoverRepaintRequestCount", (int64) state.hoverRepaintRequestCount);
    root->setProperty("canvasRepaintRequestCount", (int64) state.canvasRepaintRequestCount);
    root->setProperty("statusRepaintRequestCount", (int64) state.statusRepaintRequestCount);
    root->setProperty("nodeCount", (int) graph.getNodes().size());
    Array<var> nodeGroups;
    for (const auto& group : graph.getNodeGroups()) {
        auto* encoded = new DynamicObject();
        encoded->setProperty("id", group.id);
        encoded->setProperty("title", group.title);
        encoded->setProperty("collapsed", group.collapsed);
        encoded->setProperty("memberCount", (int) group.nodeIds.size());
        encoded->setProperty("rationale", group.rationale);
        encoded->setProperty("cardEnabled", group.informationCardOffset.has_value());
        if (group.informationCardOffset.has_value()) {
            auto* offset = new DynamicObject();
            offset->setProperty("x", group.informationCardOffset->x);
            offset->setProperty("y", group.informationCardOffset->y);
            encoded->setProperty("cardOffset", offset);
        }
        nodeGroups.add(encoded);
    }
    root->setProperty("nodeGroups", nodeGroups);
    root->setProperty("nodeGroupCount", nodeGroups.size());
    root->setProperty("informationCardCount", (int) state.informationCards.size());
    root->setProperty("focusedInformationGroup", state.focusedInformationGroup);
    root->setProperty("informationCardDragging", state.informationCardDragging);
    root->setProperty("presetDescription", context.document.presentation().description);
    root->setProperty("explanationEditorOpen", !state.explanationEditor.isVoid());
    root->setProperty("explanationEditor", state.explanationEditor);
    root->setProperty("edgeCount", (int) graph.getEdges().size());
    root->setProperty("probeCount", (int) graph.getSignalProbes().size());
    root->setProperty("guideCount", (int) graph.getGuideCurves().size());
    root->setProperty("guideAssignmentCount", (int) graph.getGuideAssignments().size());
    root->setProperty("probeDetailId", state.probeDetailId);
    root->setProperty("probeDetailOpen", state.probeDetailId.isNotEmpty());
    root->setProperty("probeWaveform", state.probeWaveform);
    root->setProperty("outputSpyView", idForPresetPreviewView(context.document.presentation().outputSpyView));
    root->setProperty("probeDetailResolution", (int) state.probeDetailResolution);
    root->setProperty("probeDetailColumns", (int) state.probeDetailColumns);
    root->setProperty("probeDetailRows", (int) state.probeDetailRows);
    root->setProperty("probeDetailReleaseDuration", state.probeDetailReleaseDuration);
    root->setProperty("probeDetailNoteOffPosition", state.probeDetailNoteOffPosition);
    root->setProperty("probeDetailNoteOffTime", state.probeDetailNoteOffTime);
    root->setProperty("probeDetailRenderedNoteOffTime", state.probeDetailRenderedNoteOffTime);
    root->setProperty("probeDetailRenderCount", (int64) state.probeDetailRenderCount);
    root->setProperty("probeDetailContentRevision", String(state.probeDetailContentRevision));
    root->setProperty("probeDetailReleaseDragging", state.probeDetailReleaseDragging);
    root->setProperty("compileSucceeded", compileResult.succeeded());
    root->setProperty("validationIssueCount", (int) compileResult.validationIssues.size());
    root->setProperty("compileIssueCount", (int) compileResult.compileIssues.size());
    root->setProperty("runtimeTraceNodeCount", (int) runtimeTrace.nodes.size());
    root->setProperty("previewNodeCount", (int) previewResult.nodes.size());
    root->setProperty(
            "probeRefreshMode",
            state.probeRefreshMode == ProbeRefreshMode::LiveLatest ? "Live" : "On Release");
    root->setProperty("expandedGuideId", state.guideDock.expandedGuideId);

    auto* guideDock = new DynamicObject();
    guideDock->setProperty("expanded", state.guideDock.expanded);
    guideDock->setProperty("guidesMinimized", state.guideDock.guidesMinimized);
    guideDock->setProperty("guideVerticalOffset", state.guideDock.guideVerticalOffset);
    guideDock->setProperty("selectedGuideId", state.guideDock.selectedGuideId);
    guideDock->setProperty("hoveredGuideId", state.guideDock.hoveredGuideId);
    guideDock->setProperty("hoveredProbeId", state.guideDock.hoveredProbeId);
    guideDock->setProperty("keyboardFocusTarget", state.guideDock.keyboardFocusTarget);
    guideDock->setProperty("keyboardFocusItemId", state.guideDock.keyboardFocusItemId);
    guideDock->setProperty("guideTileCount", (int) state.guideDock.guideTiles.size());
    guideDock->setProperty("heatmapGuideCount", state.guideDock.heatmapGuideCount);
    guideDock->setProperty(
            "visibleGuidePreviewCount",
            state.guideDock.visibleGuidePreviewCount);
    guideDock->setProperty(
            "expandedGuideHeatmapActive",
            state.guideDock.expandedGuideHeatmapActive);
    guideDock->setProperty(
            "expandedGuideHeatmapFilename",
            state.guideDock.expandedGuideHeatmapFilename);
    guideDock->setProperty(
            "guideShelfBounds",
            AutomationValueEncoder::rectangleToVar(state.guideDock.guideShelfBounds));
    guideDock->setProperty(
            "guideEditorBounds",
            AutomationValueEncoder::rectangleToVar(state.guideDock.guideEditorBounds));
    guideDock->setProperty("editor", state.guideDock.guideEditorState);
    root->setProperty("guideDock", guideDock);

    Array<var> spyCards;
    for (const auto& card : state.spyCards) {
        auto* item = new DynamicObject();
        item->setProperty("id", card.probeId);
        item->setProperty("bounds", AutomationValueEncoder::rectangleToVar(card.bounds));
        spyCards.add(var(item));
    }
    root->setProperty("spyCards", std::move(spyCards));
    root->setProperty("spyCardCount", (int) state.spyCards.size());
    Array<var> selectedSpyIds;
    for (const auto& spyId : state.selectedSpyIds) {
        selectedSpyIds.add(spyId);
    }
    root->setProperty("selectedSpyIds", std::move(selectedSpyIds));
    root->setProperty("popupMenuTargetScreenX", state.popupMenuTargetScreenArea.getX());
    root->setProperty("popupMenuTargetScreenY", state.popupMenuTargetScreenArea.getY());

    Array<var> causalUpdates;
    for (const auto& event : context.presentation.updateTrace().snapshot()) {
        auto* update = new DynamicObject();
        update->setProperty("editId", String((int64_t) event.edit.editId));
        update->setProperty("gestureId", String((int64_t) event.edit.gestureId));
        update->setProperty("nodeId", event.nodeId);
        update->setProperty("product", updateProductLabel(event.product));
        update->setProperty("phase", updatePhaseLabel(event.phase));
        update->setProperty("fingerprint", String((int64_t) event.inputFingerprint));
        update->setProperty("sequence", String((int64_t) event.sequence));
        causalUpdates.add(update);
    }
    root->setProperty("causalUpdates", causalUpdates);

    Array<var> nodes;
    for (const auto& node : graph.getNodes()) {
        auto* nodeObject = new DynamicObject();
        nodeObject->setProperty("id", node.id);
        nodeObject->setProperty("kind", labelForNodeKind(node.kind));
        nodeObject->setProperty("title", labelForNodeKind(node.kind));
        nodeObject->setProperty("subtitle", node.subtitle);
        nodeObject->setProperty("rationale", node.rationale);
        if (node.kind == NodeKind::Envelope) {
            nodeObject->setProperty(
                    "compactPurposeIcon",
                    envelopePurposeToString(envelopePurposeFor(node)));
        }
        nodeObject->setProperty("bounds", AutomationValueEncoder::rectangleToVar(node.bounds));

        Array<var> inputs;
        for (const auto& port : node.inputs) {
            inputs.add(AutomationValueEncoder::portToVar(port));
        }

        Array<var> outputs;
        for (const auto& port : node.outputs) {
            outputs.add(AutomationValueEncoder::portToVar(port));
        }

        Array<var> parameters;
        for (const auto& parameter : node.parameters) {
            parameters.add(AutomationValueEncoder::parameterToVar(parameter));
        }

        nodeObject->setProperty("inputs", inputs);
        nodeObject->setProperty("outputs", outputs);
        nodeObject->setProperty("parameters", parameters);
        if (node.model != nullptr) {
            nodeObject->setProperty("model", node.model->writeJSON());
        }
        if (node.editorState.getDynamicObject() != nullptr) {
            nodeObject->setProperty("editor", node.editorState);
        }
        nodes.add(nodeObject);
    }

    Array<var> edges;
    for (const auto& edge : graph.getEdges()) {
        edges.add(AutomationValueEncoder::edgeToVar(edge));
    }

    Array<var> probes;
    for (const auto& probe : graph.getSignalProbes()) {
        probes.add(AutomationValueEncoder::probeToVar(probe));
    }

    Array<var> guides;
    for (const auto& guide : graph.getGuideCurves()) {
        auto* guideObject = new DynamicObject();
        guideObject->setProperty("id", guide.id);
        guideObject->setProperty("shortLabel", guide.shortLabel);
        guideObject->setProperty("name", guide.name);
        guideObject->setProperty("colourIndex", guide.colourIndex);
        guideObject->setProperty("shelfOrder", guide.shelfOrder);
        guideObject->setProperty("usageCount", graph.guideUsageCount(guide.id));
        guideObject->setProperty("enabled", guide.enabled);
        guideObject->setProperty("noise", guide.noise);
        guideObject->setProperty("dcOffset", guide.dcOffset);
        guideObject->setProperty("phase", guide.phase);
        guideObject->setProperty("heatmapActive", guide.heatmapAssetId.isNotEmpty());
        if (const GuideHeatmapAsset* heatmap = graph.findGuideHeatmap(guide.heatmapAssetId)) {
            guideObject->setProperty("heatmapFilename", heatmap->filename());
            guideObject->setProperty("heatmapWidth", heatmap->width());
            guideObject->setProperty("heatmapHeight", heatmap->height());
        }
        guideObject->setProperty("model", guide.model != nullptr ? guide.model->writeJSON() : var());
        guides.add(guideObject);
    }

    Array<var> guideAssignments;
    for (const auto& assignment : graph.getGuideAssignments()) {
        auto* target = new DynamicObject();
        target->setProperty("kind", "trimeshCubeComponent");
        target->setProperty("cubeIndex", assignment.target.cubeIndex);
        target->setProperty("field", guideFieldLabel(assignment.target.field));

        auto* assignmentObject = new DynamicObject();
        assignmentObject->setProperty("guideId", assignment.guideId);
        assignmentObject->setProperty("targetNodeId", assignment.targetNodeId);
        assignmentObject->setProperty("target", target);
        guideAssignments.add(assignmentObject);
    }

    Array<var> validationIssues;
    for (const auto& issue : compileResult.validationIssues) {
        auto* issueObject = new DynamicObject();
        issueObject->setProperty("message", issue.message);
        issueObject->setProperty("sourceNodeId", issue.sourceNodeId);
        issueObject->setProperty("sourcePortId", issue.sourcePortId);
        issueObject->setProperty("destNodeId", issue.destNodeId);
        issueObject->setProperty("destPortId", issue.destPortId);
        validationIssues.add(issueObject);
    }

    Array<var> compileIssues;
    for (const auto& issue : compileResult.compileIssues) {
        auto* issueObject = new DynamicObject();
        issueObject->setProperty("message", issue.message);
        compileIssues.add(issueObject);
    }

    Array<var> nodeOrder;
    for (const auto& nodeId : compileResult.plan.nodeOrder) {
        nodeOrder.add(nodeId);
    }

    Array<var> previewStats;
    for (const auto& preview : previewResult.nodes) {
        var stats = AutomationValueEncoder::previewStatsToVar(preview);
        stats.getDynamicObject()->setProperty(
                "audioProcessCount",
                static_cast<int>(context.presentation.previewAudioProcessCount(preview.nodeId)));
        previewStats.add(std::move(stats));
    }

    Array<var> probePreviewStats;
    for (const auto& preview : previewResult.probes) {
        probePreviewStats.add(AutomationValueEncoder::probePreviewStatsToVar(preview));
    }

    root->setProperty("nodes", nodes);
    root->setProperty("edges", edges);
    root->setProperty("probes", probes);
    root->setProperty("guides", guides);
    root->setProperty("guideAssignments", guideAssignments);
    root->setProperty("validationIssues", validationIssues);
    root->setProperty("compileIssues", compileIssues);
    root->setProperty("nodeOrder", nodeOrder);
    root->setProperty("previewModWheelValue", context.presentation.previewModWheelValue());
    root->setProperty(
            "previewRenderCount",
            static_cast<int>(context.presentation.previewRenderCount()));
    root->setProperty("previewReleaseDuration", previewResult.previewReleaseDuration);
    root->setProperty("previewStats", previewStats);
    root->setProperty("probePreviewStats", probePreviewStats);
    if (previewResult.defaultOutput.has_value()) {
        root->setProperty("defaultOutputPreviewStats",
                AutomationValueEncoder::probePreviewStatsToVar(*previewResult.defaultOutput));
    }

    if (state.expandedNodeId.isNotEmpty()) {
        root->setProperty("expandedNodeControls", inspectNodeControls(state.expandedNodeId, state));
    }

    return root;
}

String NodeCanvasAutomationInspector::exportGraphJson() const { return context.document.toJson(); }

var NodeCanvasAutomationInspector::inspectNodeControls(const String& nodeId,
                                                       const NodeCanvasAutomationPresentation& state) const {
    auto* root = new DynamicObject();
    const Node* node = context.document.graph().findNode(nodeId);
    root->setProperty("nodeId", nodeId);
    root->setProperty("documentRevision", (int64) context.document.revision());
    root->setProperty("resolved", node != nullptr);

    if (node == nullptr) {
        return root;
    }

    root->setProperty("rationale", node->rationale);
    root->setProperty("kind", labelForNodeKind(node->kind));
    root->setProperty("expanded", state.expandedNodeId == nodeId);

    Array<var> parameters;
    for (const auto& parameter : node->parameters) {
        parameters.add(AutomationValueEncoder::parameterToVar(parameter));
    }
    root->setProperty("parameters", parameters);
    if (node->model != nullptr) {
        root->setProperty("model", node->model->writeJSON());
    }
    if (node->editorState.getDynamicObject() != nullptr) {
        root->setProperty("editor", node->editorState);
    }

    if (context.editorHost.isEditing(nodeId)) {
        context.editorHost.appendAutomationState(*root);
    }

    return root;
}

var NodeCanvasAutomationInspector::inspectPointerTargets(const NodeCanvasAutomationPresentation& state) const {
    auto* root = new DynamicObject();
    Array<var> targets;
    targets.add(AutomationValueEncoder::pointerTargetToVar(
            "workspace.presetInformation", "presetExplanation", state.presetInformationBounds));
    for (const auto& [id, bounds] : state.explanationTargets) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(id,
                id.startsWith("groupInformation:") ? "groupExplanation" : "explanationEditor", bounds));
    }
    for (const auto& card : state.informationCards) {
        const String id = "groupCard:" + card.groupId;
        targets.add(AutomationValueEncoder::pointerTargetToVar(id, "groupInformationCard", card.bounds.card));
        targets.add(AutomationValueEncoder::pointerTargetToVar(id + ".header", "groupInformationCardHeader",
                card.bounds.header.withTrimmedRight(card.bounds.close.getWidth())));
        targets.add(AutomationValueEncoder::pointerTargetToVar(id + ".body", "groupInformationCardBody", card.bounds.body));
        targets.add(AutomationValueEncoder::pointerTargetToVar(id + ".close", "groupInformationCardClose", card.bounds.close));
    }
    for (const auto& node : context.document.graph().getNodes()) {
        if (context.presentation.snapshot().facts != nullptr
                && context.document.graph().isNodeVisible(node.id)
                && ExplanationBadge::isVisible(node, state.selectedNodeId)) {
            const auto bounds = context.viewport.toScreen(NodeCanvasScene::presentationWorldBounds(
                    context.document.graph(), node, context.presentation.snapshot().facts->edgeIndex()));
            targets.add(AutomationValueEncoder::pointerTargetToVar(
                    "explanation:" + node.id, "nodeExplanation", ExplanationBadge::boundsFor(node, bounds,
                            context.viewport.getZoom(), context.presentation.snapshot().facts->audioScopeAnalysis()
                                    .scopeFor(node.id) == AuthoredAudioScope::Global)));
        }
    }
    targets.add(
            AutomationValueEncoder::pointerTargetToVar("canvas", "canvas", context.canvas.getLocalBounds().toFloat()));
    if (state.guideDock.expanded) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "guideShelf",
                "guideShelf",
                state.guideDock.guideShelfBounds));
        if (!state.guideDock.guideMinimizeBounds.isEmpty()) {
            targets.add(AutomationValueEncoder::pointerTargetToVar(
                    "guideShelf.minimize",
                    "guideShelfMinimize",
                    state.guideDock.guideMinimizeBounds));
        }
        if (!state.guideDock.addGuideBounds.isEmpty()) {
            targets.add(AutomationValueEncoder::pointerTargetToVar(
                    "guideShelf.add",
                    "guideShelfAdd",
                    state.guideDock.addGuideBounds));
        }
        if (!state.guideDock.guidesMinimized) {
            for (const auto& tile : state.guideDock.guideTiles) {
                targets.add(AutomationValueEncoder::pointerTargetToVar(
                        "guide:" + tile.guideId,
                        "guide",
                        tile.bounds));
                targets.add(AutomationValueEncoder::pointerTargetToVar(
                        "guide:" + tile.guideId + ".delete",
                        "guideDelete",
                        tile.deleteBounds));
            }
        }
    }
    for (const auto& card : state.spyCards) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "spy:" + card.probeId,
                "spy",
                card.bounds));
    }
    if (!state.guideDock.guideEditorBounds.isEmpty()) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "guideEditor:" + state.guideDock.expandedGuideId,
                "guideEditor",
                state.guideDock.guideEditorBounds));
        const Rectangle<float> guidePanel = AutomationValueEncoder::rectangleFromVar(
                state.guideDock.guideEditorState.getProperty("panelBounds", {}));
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "guideEditor:" + state.guideDock.expandedGuideId + ".panel2D",
                "guideEditorPanel",
                guidePanel.translated(
                        state.guideDock.guideEditorBounds.getX(),
                        state.guideDock.guideEditorBounds.getY())));
        for (const auto& target : state.guideDock.guideEditorTargets) {
            targets.add(AutomationValueEncoder::pointerTargetToVar(
                    target.id,
                    "guideEditorControl",
                    target.bounds));
        }
    }
    for (const auto& target : context.editorHost.pointerTargetsForAutomation()) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                target.id,
                "expandedEditorControl",
                target.bounds));
    }
    for (const auto& [id, bounds] : state.probeDetailTargets) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(id, "probeDetailControl", bounds));
    }
    if (state.probeDetailId.isNotEmpty()) {
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "probeDetail:" + state.probeDetailId,
                "probeDetail",
                state.probeDetailBounds));
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "probeDetail:" + state.probeDetailId + ".release",
                "probeReleaseHandle", state.probeDetailReleaseBounds));
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "probeDetail:" + state.probeDetailId + ".releaseIcon",
                "probeReleaseIcon", state.probeDetailReleaseIconBounds));
        targets.add(AutomationValueEncoder::pointerTargetToVar(
                "probeDetail:" + state.probeDetailId + ".voice",
                "probeVoiceTimeline", state.probeDetailVoiceBounds));
    }

    const GraphPresentationSnapshot& presentationSnapshot = context.presentation.snapshot();
    const GraphEdgeIndex* edgeIndex = presentationSnapshot.facts != nullptr
            ? &presentationSnapshot.facts->edgeIndex()
            : nullptr;
    const auto& sceneSnapshot = scene.build(
            context.document.graph(),
            context.viewport,
            context.presentation.revision(),
            context.document.revision(),
            edgeIndex);

    for (const auto& sceneTarget : sceneSnapshot.targets) {
        if (sceneTarget.snapOnly) {
            continue;
        }
        if (sceneTarget.kind != NodeSceneTargetKind::Node
                && sceneTarget.kind != NodeSceneTargetKind::NodeGroupToggle
                && sceneTarget.kind != NodeSceneTargetKind::NodeGroupBackground
                && !sceneTarget.isPort()) {
            continue;
        }

        targets.add(AutomationValueEncoder::pointerTargetToVar(
                sceneTarget.semanticId,
                sceneTarget.kind == NodeSceneTargetKind::Node
                        ? "node"
                        : sceneTarget.kind == NodeSceneTargetKind::NodeGroupToggle
                        ? "nodeGroupToggle"
                        : sceneTarget.kind == NodeSceneTargetKind::NodeGroupBackground
                        ? "nodeGroupBackground"
                        : (sceneTarget.kind == NodeSceneTargetKind::InputPort ? "inputPort" : "outputPort"),
                sceneTarget.bounds, sceneTarget.nodeId, sceneTarget.portId,
                sceneTarget.kind == NodeSceneTargetKind::InputPort));

        if (sceneTarget.kind == NodeSceneTargetKind::NodeGroupToggle
                || sceneTarget.kind == NodeSceneTargetKind::NodeGroupBackground) {
            const auto& groups = context.document.graph().getNodeGroups();
            const auto found = std::find_if(groups.begin(), groups.end(),
                    [&](const NodeGroup& group) {
                        return group.id == sceneTarget.nodeId;
                    });
            if (found != groups.end()) {
                const int index = (int) std::distance(groups.begin(), found);
                targets.add(AutomationValueEncoder::pointerTargetToVar(
                        (sceneTarget.kind == NodeSceneTargetKind::NodeGroupToggle
                                ? "groupToggle:" : "groupBackground:") + String(index),
                        sceneTarget.kind == NodeSceneTargetKind::NodeGroupToggle
                                ? "nodeGroupToggle" : "nodeGroupBackground",
                        sceneTarget.bounds,
                        sceneTarget.nodeId));
            }
            continue;
        }

        const Node* node = context.document.graph().findNode(sceneTarget.nodeId);
        if (sceneTarget.kind == NodeSceneTargetKind::Node
                && node != nullptr
                && node->kind == NodeKind::Gain) {
            const auto preview = NodePreviewRenderer::boundsFor(
                    *node,
                    sceneTarget.bounds,
                    context.viewport.getZoom());
            targets.add(AutomationValueEncoder::pointerTargetToVar(
                    "outputGain:" + node->id,
                    "outputGain",
                    OutputMeterPresentation::layout(preview).gainHitTarget,
                    node->id));
        }
    }

    const auto& graphEdges = context.document.graph().getEdges();
    for (const auto& sceneEdge : sceneSnapshot.edges) {
        if (sceneEdge.edgeIndex < 0 || sceneEdge.edgeIndex >= (int) graphEdges.size()) {
            continue;
        }

        const auto& edge = graphEdges[(size_t) sceneEdge.edgeIndex];
        auto* target = new DynamicObject();
        target->setProperty("id", "edge:" + String(sceneEdge.edgeIndex));
        target->setProperty("kind", edge.isAttachment() ? "attachmentEdge" : "edge");
        target->setProperty("edgeIndex", sceneEdge.edgeIndex);
        target->setProperty("bounds", AutomationValueEncoder::rectangleToVar(sceneEdge.hitPath.getBounds()));
        target->setProperty("sourceNodeId", edge.sourceNodeId);
        target->setProperty("sourcePortId", edge.sourcePortId);
        target->setProperty("destNodeId", edge.destNodeId);
        target->setProperty("destPortId", edge.destPortId);
        target->setProperty("modulationBundle", sceneEdge.modulationBundle);
        target->setProperty("bundleEdgeCount", (int) sceneEdge.edgeIndices.size());
        target->setProperty(
                "destinationBundleIncludesYellow",
                sceneEdge.destinationBundleIncludesYellow);
        targets.add(target);
    }

    const Node* expandedNode = context.document.graph().findNode(state.expandedNodeId);
    if (expandedNode != nullptr) {
        AutomationValueEncoder::addExpandedEditorTargets(
                targets,
                *expandedNode,
                state.editorContentBounds,
                context.editorHost);
    }

    for (auto& targetValue : targets) {
        auto* target = targetValue.getDynamicObject();
        auto* bounds = target != nullptr ? target->getProperty("bounds").getDynamicObject() : nullptr;

        if (bounds == nullptr || !target->getProperty("screenBounds").isVoid()) {
            continue;
        }
        if (!target->getProperty("nativeReady").isVoid()
                && !(bool) target->getProperty("nativeReady")) {
            continue;
        }

        const Rectangle<float> localBounds((float) bounds->getProperty("x"), (float) bounds->getProperty("y"),
                                           (float) bounds->getProperty("width"), (float) bounds->getProperty("height"));
        const Point<float> screenOrigin = context.canvas.localPointToGlobal(localBounds.getPosition());
        target->setProperty("screenBounds",
                            AutomationValueEncoder::rectangleToVar(localBounds.withPosition(screenOrigin)));
    }

    root->setProperty("schema", "cycle-v2-pointer-targets.v1");
    root->setProperty("coordinateSpace", "canvasLocalAndScreen");
    root->setProperty("targetCount", targets.size());
    root->setProperty("targets", targets);
    return root;
}

var NodeCanvasAutomationInspector::captureAudio(size_t frameCount) const {
    auto* root = new DynamicObject();
    const auto& compileResult = context.presentation.compileResult();
    root->setProperty("schema", "cycle-v2-audio-capture.v1");
    root->setProperty("compileSucceeded", compileResult.succeeded());
    root->setProperty("requestedFrames", (int) frameCount);

    if (!compileResult.succeeded()) {
        Array<var> issues;

        for (const auto& issue : compileResult.validationIssues) {
            auto* object = new DynamicObject();
            object->setProperty("message", issue.message);
            object->setProperty("sourceNodeId", issue.sourceNodeId);
            object->setProperty("destNodeId", issue.destNodeId);
            issues.add(object);
        }

        root->setProperty("validationIssues", issues);
        return root;
    }

    const GraphAudioResult result = context.presentation.captureAudio(context.document.graph(), frameCount);
    const auto samplesAreFinite = [](const SignalBuffer& samples) {
        return std::all_of(
                samples.begin(),
                samples.end(),
                [](float sample) {
                    return std::isfinite(sample);
                });
    };
    const auto payloadIsFinite = [&](const SignalPayload& payload) {
        return samplesAreFinite(payload.block.samples)
                && (!payload.isStereo() || samplesAreFinite(payload.secondaryBlock.samples));
    };
    const bool finite = payloadIsFinite(result.output);
    Array<var> nonFiniteNodes;
    for (const auto& node : result.nodes) {
        if (!payloadIsFinite(node.output)) {
            nonFiniteNodes.add(node.nodeId);
        }
    }
    root->setProperty("nonFiniteNodes", nonFiniteNodes);
    root->setProperty("finite", finite);
    if (!finite) {
        return root;
    }
    root->setProperty("metrics", AutomationValueEncoder::audioMetricsToVar(result.output, 44100.0));

    Array<var> samples;
    for (float sample : result.output.block.samples) {
        samples.add(sample);
    }
    root->setProperty("samples", samples);

    Array<var> nodes;
    for (const auto& node : result.nodes) {
        auto* object = new DynamicObject();
        object->setProperty("nodeId", node.nodeId);
        object->setProperty("metrics", AutomationValueEncoder::audioMetricsToVar(node.output, 44100.0));
        object->setProperty("outputCount", (int) node.outputs.size());
        nodes.add(object);
    }

    root->setProperty("nodeCount", nodes.size());
    root->setProperty("nodes", nodes);
    return root;
}

}
