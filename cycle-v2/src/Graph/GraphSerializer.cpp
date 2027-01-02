#include <array>
#include <charconv>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

#include "Graph/GraphSerializer.h"
#include "Graph/OutputStageRepresentationMigration.h"
#include "Graph/MeshDimensionalityMigration.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphValidator.h"
#include "Graph/GlobalAudioGraphRepresentationMigration.h"
#include "Graph/NodeDefinition.h"
#include "Graph/TrimeshSemanticRepresentationMigration.h"

#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Guide/GuideHeatmapAsset.h"

namespace CycleV2 {

namespace {

constexpr auto formatId = "cycle-v2-graph";
constexpr int unisonWidthLayoutVersion = 1;
constexpr float legacyUnisonWidth = 256.f;
constexpr int maximumDecimalPlaces = 5;
constexpr int parameterDecimalPlaces = 15;
constexpr int maximumLineLength = 140;

struct StringHash {
    size_t operator()(const String& value) const {
        return (size_t) value.hashCode64();
    }
};

bool readRequiredString(
        const DynamicObject& object,
        const Identifier& name,
        String& result);

bool parameterFromJSON(
        const var& value,
        const ParameterDefinition& definition,
        String& result) {
    switch (definition.type) {
        case ParameterType::Boolean:
            if (!value.isBool()) {
                return false;
            }
            result = (bool) value ? "1" : "0";
            return true;
        case ParameterType::Integer:
            if (!value.isInt() && !value.isInt64()) {
                return false;
            }
            result = String((int64) value);
            break;
        case ParameterType::Float: {
            if (!value.isDouble() && !value.isInt() && !value.isInt64()) {
                return false;
            }
            const double number = (double) value;
            if (!std::isfinite(number)) {
                return false;
            }
            result = String(number, 15).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
            if (result == "-0") {
                result = "0";
            }
            break;
        }
        default:
            if (!value.isString()) {
                return false;
            }
            result = value.toString();
            break;
    }
    return definition.accepts(result);
}

var positionToJSON(Point<float> position) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("x", position.x);
    result->setProperty("y", position.y);
    return var(result.release());
}

bool informationCardOffsetFromJSON(const var& value, Point<float>& offset) {
    const auto* object = value.getDynamicObject();
    if (object == nullptr) {
        return false;
    }
    const var x = object->getProperty("x");
    const var y = object->getProperty("y");
    const auto isNumber = [](const var& coordinate) {
        return coordinate.isDouble() || coordinate.isInt() || coordinate.isInt64();
    };
    if (!isNumber(x) || !isNumber(y) || !isValidInformationCardOffset((double) x, (double) y)) {
        return false;
    }
    offset = { (float) (double) x, (float) (double) y };
    return true;
}

var rectangleToJSON(Rectangle<float> bounds) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("x", bounds.getX());
    result->setProperty("y", bounds.getY());
    result->setProperty("width", bounds.getWidth());
    result->setProperty("height", bounds.getHeight());
    return var(result.release());
}

bool rectangleFromJSON(const var& value, Rectangle<float>& bounds) {
    const auto* object = value.getDynamicObject();
    if (object == nullptr
            || !object->hasProperty("x")
            || !object->hasProperty("y")
            || !object->hasProperty("width")
            || !object->hasProperty("height")) {
        return false;
    }
    const double x = object->getProperty("x");
    const double y = object->getProperty("y");
    const double width = object->getProperty("width");
    const double height = object->getProperty("height");
    if (!std::isfinite(x)
            || !std::isfinite(y)
            || !std::isfinite(width)
            || !std::isfinite(height)
            || width <= 0.
            || height <= 0.) {
        return false;
    }
    bounds = {
            (float) x,
            (float) y,
            (float) width,
            (float) height
    };
    return true;
}

var audioResourceToJSON(const AudioSampleResource& resource) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("id", resource.id);
    result->setProperty("name", resource.name);
    result->setProperty("sampleRate", resource.sampleRate);
    Array<var> samples;
    samples.ensureStorageAllocated((int) resource.samples.size());
    for (float sample : resource.samples) {
        samples.add(sample);
    }
    result->setProperty("samples", std::move(samples));
    return var(result.release());
}

bool audioResourceFromJSON(const var& value, AudioSampleResource& resource) {
    const auto* object = value.getDynamicObject();
    const auto* samples = object != nullptr
            ? object->getProperty("samples").getArray()
            : nullptr;
    if (object == nullptr
            || !readRequiredString(*object, "id", resource.id)
            || !readRequiredString(*object, "name", resource.name)
            || samples == nullptr
            || samples->isEmpty()
            || samples->size() > 16384) {
        return false;
    }

    resource.sampleRate = object->getProperty("sampleRate");
    if (!std::isfinite(resource.sampleRate) || resource.sampleRate <= 0.0) {
        return false;
    }
    resource.samples.reserve((size_t) samples->size());
    for (const var& encoded : *samples) {
        if (!encoded.isDouble() && !encoded.isInt() && !encoded.isInt64()) {
            return false;
        }
        const double sample = encoded;
        if (!std::isfinite(sample) || sample < -1.0 || sample > 1.0) {
            return false;
        }
        resource.samples.push_back((float) sample);
    }
    return true;
}

var audioResourceBindingToJSON(const NodeAudioResourceBinding& binding) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("nodeId", binding.nodeId);
    result->setProperty("resourceId", binding.resourceId);
    result->setProperty("mode", binding.mode);
    return var(result.release());
}

bool audioResourceBindingFromJSON(
        const var& value,
        NodeAudioResourceBinding& binding) {
    const auto* object = value.getDynamicObject();
    return object != nullptr
            && readRequiredString(*object, "nodeId", binding.nodeId)
            && readRequiredString(*object, "resourceId", binding.resourceId)
            && readRequiredString(*object, "mode", binding.mode);
}

String portSideToString(PortSide side) {
    switch (side) {
        case PortSide::Left:   return "left";
        case PortSide::Top:    return "top";
        case PortSide::Right:  return "right";
        case PortSide::Bottom: return "bottom";
    }
    return {};
}

bool portSideFromString(const String& value, PortSide& side) {
    if (value == "left") {
        side = PortSide::Left;
    } else if (value == "top") {
        side = PortSide::Top;
    } else if (value == "right") {
        side = PortSide::Right;
    } else if (value == "bottom") {
        side = PortSide::Bottom;
    } else {
        return false;
    }
    return true;
}

var portSideOverrides(
        const std::vector<Port>& ports,
        const std::vector<Port>& defaults) {
    auto result = std::make_unique<DynamicObject>();
    for (const auto& port : ports) {
        const auto found = std::find_if(defaults.begin(), defaults.end(), [&](const auto& candidate) {
            return candidate.id == port.id;
        });
        if (found != defaults.end() && found->side != port.side) {
            result->setProperty(port.id, portSideToString(port.side));
        }
    }
    return result->getProperties().isEmpty() ? var() : var(result.release());
}

var nodePortSideOverrides(const Node& node, const NodeDefinition& definition) {
    auto result = std::make_unique<DynamicObject>();
    const var inputs = portSideOverrides(node.inputs, definition.inputs);
    const var outputs = portSideOverrides(node.outputs, definition.outputs);
    if (!inputs.isVoid()) {
        result->setProperty("inputs", inputs);
    }
    if (!outputs.isVoid()) {
        result->setProperty("outputs", outputs);
    }
    return result->getProperties().isEmpty() ? var() : var(result.release());
}

bool applyPortSideOverrides(const var& encoded, std::vector<Port>& ports) {
    if (encoded.isVoid()) {
        return true;
    }
    const auto* object = encoded.getDynamicObject();
    if (object == nullptr) {
        return false;
    }
    for (const auto& property : object->getProperties()) {
        const auto found = std::find_if(ports.begin(), ports.end(), [&](const auto& port) {
            return port.id == property.name.toString();
        });
        PortSide side;
        if (found == ports.end() || !property.value.isString()
                || !portSideFromString(property.value.toString(), side)) {
            return false;
        }
        found->side = side;
    }
    return true;
}

var edgeToJSON(const Edge& edge) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("sourceNodeId", edge.sourceNodeId);
    result->setProperty("sourcePortId", edge.sourcePortId);
    result->setProperty("destNodeId", edge.destNodeId);
    result->setProperty("destPortId", edge.destPortId);
    result->setProperty("connectionKind", idForConnectionKind(edge.connectionKind));
    result->setProperty("attachmentType", idForAttachmentType(edge.attachmentType));
    return var(result.release());
}

var probeToJSON(const SignalProbe& probe) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("id", probe.id);
    result->setProperty("sourceNodeId", probe.sourceNodeId);
    result->setProperty("sourcePortId", probe.sourcePortId);
    result->setProperty("anchorDestNodeId", probe.anchorDestNodeId);
    result->setProperty("anchorDestPortId", probe.anchorDestPortId);
    result->setProperty("label", probe.label);
    result->setProperty("tapPosition", probe.tapPosition);
    result->setProperty("railOrder", probe.railOrder);
    if (probe.view != PresetPreviewView::Time) {
        result->setProperty("view", idForPresetPreviewView(probe.view));
    }
    if (probe.canvasPosition.has_value()) {
        result->setProperty("canvasX", probe.canvasPosition->x);
        result->setProperty("canvasY", probe.canvasPosition->y);
    }
    return var(result.release());
}

String guideFieldToJSON(GuideCurveField field) {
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

bool guideFieldFromJSON(const String& value, GuideCurveField& field) {
    if (value == "time") {
        field = GuideCurveField::Time;
    } else if (value == "red") {
        field = GuideCurveField::Red;
    } else if (value == "blue") {
        field = GuideCurveField::Blue;
    } else if (value == "phase") {
        field = GuideCurveField::Phase;
    } else if (value == "amp") {
        field = GuideCurveField::Amplitude;
    } else if (value == "curve") {
        field = GuideCurveField::Curve;
    } else {
        return false;
    }
    return true;
}

var guideToJSON(const GuideCurveResource& guide) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("id", guide.id);
    result->setProperty("shortLabel", guide.shortLabel);
    result->setProperty("name", guide.name);
    result->setProperty("colourIndex", guide.colourIndex);
    result->setProperty("shelfOrder", guide.shelfOrder);
    result->setProperty("enabled", guide.enabled);
    result->setProperty("noise", guide.noise);
    result->setProperty("dcOffset", guide.dcOffset);
    result->setProperty("phase", guide.phase);
    if (guide.noiseSeed >= 0) {
        result->setProperty("noiseSeed", guide.noiseSeed);
    }
    result->setProperty("revision", (int64) guide.revision);
    if (guide.heatmapAssetId.isNotEmpty()) {
        result->setProperty("heatmapAssetId", guide.heatmapAssetId);
    }
    result->setProperty("model", guide.model != nullptr ? guide.model->writeJSON() : var());
    return var(result.release());
}

var guideHeatmapToJSON(const GuideHeatmapAsset& asset) {
    auto result = std::make_unique<DynamicObject>();
    result->setProperty("id", asset.id());
    result->setProperty("filename", asset.filename());
    result->setProperty("mediaType", asset.mediaType());
    result->setProperty("width", asset.width());
    result->setProperty("height", asset.height());
    result->setProperty("data", Base64::toBase64(
            asset.encodedData().getData(), asset.encodedData().getSize()));
    return var(result.release());
}

var guideAssignmentToJSON(const GuideCurveAssignment& assignment) {
    auto target = std::make_unique<DynamicObject>();
    target->setProperty("kind", assignment.targetKind
                    == GuideCurveTargetKind::EnvelopeCubeComponent
            ? "envelopeCubeComponent"
            : "trimeshCubeComponent");
    target->setProperty("cubeIndex", assignment.target.cubeIndex);
    target->setProperty("field", guideFieldToJSON(assignment.target.field));

    auto result = std::make_unique<DynamicObject>();
    result->setProperty("guideId", assignment.guideId);
    result->setProperty("targetNodeId", assignment.targetNodeId);
    result->setProperty("target", var(target.release()));
    return var(result.release());
}

const Port* findPort(const Node& node, const String& id, bool input) {
    const auto& ports = input ? node.inputs : node.outputs;
    const auto found = std::find_if(ports.begin(), ports.end(), [&](const auto& port) {
        return port.id == id;
    });
    return found != ports.end() ? &*found : nullptr;
}

PortDomain resolvedEdgeDomain(const Port& source, const Port& destination) {
    return source.domain == PortDomain::ControlSignal
            && destination.domain != PortDomain::ControlSignal
            ? destination.domain
            : source.domain;
}

bool readRequiredString(const DynamicObject& object, const Identifier& name, String& result) {
    const var value = object.getProperty(name);
    if (!value.isString() || value.toString().isEmpty()) {
        return false;
    }
    result = value.toString();
    return true;
}

bool isScalarJSON(const var& value) {
    return value.getDynamicObject() == nullptr && value.getArray() == nullptr;
}

bool isRemovedLegacyParameter(NodeKind kind, const String& parameterId) {
    return (kind == NodeKind::Envelope && parameterId == "dynamic")
            || (kind == NodeKind::SpectralLayer
                    && (parameterId == "range" || parameterId == "mode"))
            || (kind == NodeKind::VoiceContext && parameterId == "domain")
            || (kind == NodeKind::TrilinearMesh && parameterId == "spectralMode");
}

String scalarToJSON(const var& value) {
    return JSON::toString(value, true, maximumDecimalPlaces);
}

String parameterScalarToJSON(const var& value) {
    return JSON::toString(value, true, parameterDecimalPlaces);
}

String meshScalarToJSON(const var& value) {
    if (!value.isDouble()) {
        return scalarToJSON(value);
    }

    const float number = (float) (double) value;
    if (number == 0.f) {
        return "0.0";
    }
    char buffer[64];
    const auto conversion = std::to_chars(buffer, buffer + sizeof(buffer), number);
    jassert(conversion.ec == std::errc());
    String result = String::fromUTF8(buffer, (int) (conversion.ptr - buffer));
    if (!result.containsChar('.')
            && !result.containsChar('e')
            && !result.containsChar('E')) {
        result << ".0";
    }
    return result;
}

bool isMeshVertexObject(const DynamicObject& object) {
    return object.hasProperty("time")
            && object.hasProperty("phase")
            && object.hasProperty("amp")
            && object.hasProperty("key")
            && object.hasProperty("mod")
            && object.hasProperty("weight")
            && object.hasProperty("id");
}

String singleLineObject(
        const DynamicObject& object,
        bool meshVertexObject,
        bool parameterObject) {
    String result { "{ " };
    bool first = true;
    for (const auto& property : object.getProperties()) {
        if (!isScalarJSON(property.value)) {
            return {};
        }
        if (!first) {
            result << ", ";
        }
        result << scalarToJSON(property.name.toString()) << ": "
               << (meshVertexObject
                        ? meshScalarToJSON(property.value)
                        : parameterObject
                                ? parameterScalarToJSON(property.value)
                                : scalarToJSON(property.value));
        first = false;
    }
    return first ? String("{}") : result + " }";
}

String singleLineArray(const Array<var>& values) {
    String result { "[ " };
    for (int index = 0; index < values.size(); ++index) {
        if (!isScalarJSON(values[index])) {
            return {};
        }
        if (index > 0) {
            result << ", ";
        }
        result << scalarToJSON(values[index]);
    }
    return values.isEmpty() ? String("[]") : result + " ]";
}

void appendIndent(String& output, int depth) {
    output << String::repeatedString("    ", depth);
}

void appendCanonicalJSON(
        const var& value,
        int depth,
        String& output,
        bool parameterObject = false);

void appendCanonicalObject(
        const DynamicObject& object,
        int depth,
        String& output,
        bool parameterObject) {
    const bool meshVertexObject = isMeshVertexObject(object);
    const String compact = singleLineObject(
            object,
            meshVertexObject,
            parameterObject);
    const bool edgeObject = object.hasProperty("sourceNodeId")
            && object.hasProperty("destNodeId");
    if (compact.isNotEmpty()
            && (edgeObject
                    || meshVertexObject
                    || depth * 4 + compact.length() <= maximumLineLength)) {
        output << compact;
        return;
    }

    output << "{\n";
    const auto& properties = object.getProperties();
    int index = 0;
    for (const auto& property : properties) {
        appendIndent(output, depth + 1);
        output << scalarToJSON(property.name.toString()) << ": ";
        if (property.name == Identifier("railBends")) {
            // Rounding near the diagonal can turn a shallow bend into a
            // straight segment, making its sparse entry invalid on reload.
            output << JSON::toString(property.value, true, 17);
        } else {
            appendCanonicalJSON(
                    property.value,
                    depth + 1,
                    output,
                    parameterObject || property.name == Identifier("parameters"));
        }
        output << (++index < properties.size() ? ",\n" : "\n");
    }
    appendIndent(output, depth);
    output << "}";
}

void appendCanonicalArray(const Array<var>& values, int depth, String& output) {
    const String compact = singleLineArray(values);
    if (compact.isNotEmpty() && depth * 4 + compact.length() <= maximumLineLength) {
        output << compact;
        return;
    }

    output << "[\n";
    for (int index = 0; index < values.size(); ++index) {
        appendIndent(output, depth + 1);
        appendCanonicalJSON(values[index], depth + 1, output);
        output << (index + 1 < values.size() ? ",\n" : "\n");
    }
    appendIndent(output, depth);
    output << "]";
}

void appendCanonicalJSON(
        const var& value,
        int depth,
        String& output,
        bool parameterObject) {
    if (const auto* object = value.getDynamicObject()) {
        appendCanonicalObject(*object, depth, output, parameterObject);
    } else if (const auto* array = value.getArray()) {
        appendCanonicalArray(*array, depth, output);
    } else {
        output << (parameterObject
                ? parameterScalarToJSON(value)
                : scalarToJSON(value));
    }
}

}

var GraphSerializer::parameterToJSON(const NodeParameter& parameter, const ParameterDefinition& definition) {
    switch (definition.type) {
        case ParameterType::Boolean: return parameter.value.getIntValue() != 0;
        case ParameterType::Integer: return parameter.value.getIntValue();
        case ParameterType::Float:   return parameter.value.getDoubleValue();
        default:                     return parameter.value;
    }
}

var GraphSerializer::writeJSON(const NodeGraph& graph) const {
    return writeJSON(graph, {});
}

var GraphSerializer::writeJSON(
        const NodeGraph& graph,
        const PresetPresentation& presentation) const {
    auto root = std::make_unique<DynamicObject>();
    root->setProperty("format", formatId);
    root->setProperty("formatVersion", currentFormatVersion);
    root->setProperty("unisonWidthLayoutVersion", unisonWidthLayoutVersion);

    Array<var> nodes;
    const auto& registry = NodeDefinitionRegistry::instance();
    for (const auto& node : graph.getNodes()) {
        const auto* definition = registry.find(node.kind);
        auto encoded = std::make_unique<DynamicObject>();
        encoded->setProperty("id", node.id);
        encoded->setProperty("kind", registry.typeIdFor(node.kind));
        encoded->setProperty("definitionVersion", definition != nullptr ? definition->version : 1);
        encoded->setProperty("position", positionToJSON(node.bounds.getPosition()));
        if (node.rationale.isNotEmpty()) {
            encoded->setProperty("rationale", node.rationale);
        }
        if (definition != nullptr) {
            const var portSides = nodePortSideOverrides(node, *definition);
            if (!portSides.isVoid()) {
                encoded->setProperty("portSides", portSides);
            }
        }
        if (node.reverseInputPortOrder) {
            encoded->setProperty("reverseInputPortOrder", true);
        }

        auto parameters = std::make_unique<DynamicObject>();
        if (definition != nullptr) {
            for (const auto& parameterDefinition : definition->parameters) {
                if (parameterDefinition.persisted) {
                    const auto found = std::find_if(
                            node.parameters.begin(),
                            node.parameters.end(),
                            [&](const auto& parameter) {
                                return parameter.id == parameterDefinition.id;
                            });
                    const NodeParameter parameter = found != node.parameters.end()
                            ? *found
                            : NodeParameter {
                                    parameterDefinition.id,
                                    parameterDefinition.label,
                                    parameterDefinition.defaultValue
                            };
                    parameters->setProperty(
                            parameter.id,
                            parameterToJSON(parameter, parameterDefinition));
                }
            }
        }
        encoded->setProperty("parameters", var(parameters.release()));
        if (node.model != nullptr) {
            encoded->setProperty("model", node.model->writeJSON());
        }
        if (node.editorState.getDynamicObject() != nullptr) {
            encoded->setProperty("editor", node.editorState);
        }
        nodes.add(var(encoded.release()));
    }
    root->setProperty("nodes", var(std::move(nodes)));

    if (!graph.getNodeGroups().empty()) {
        Array<var> groups;
        for (const auto& group : graph.getNodeGroups()) {
            auto encoded = std::make_unique<DynamicObject>();
            encoded->setProperty("id", group.id);
            encoded->setProperty("title", group.title);
            encoded->setProperty("collapsed", group.collapsed);
            if (group.rationale.isNotEmpty()) {
                encoded->setProperty("rationale", group.rationale);
            }
            if (group.informationCardOffset.has_value()) {
                encoded->setProperty("informationCardOffset", positionToJSON(*group.informationCardOffset));
            }
            Array<var> members;
            for (const auto& nodeId : group.nodeIds) {
                members.add(nodeId);
            }
            encoded->setProperty("nodeIds", var(std::move(members)));
            groups.add(var(encoded.release()));
        }
        root->setProperty("nodeGroups", var(std::move(groups)));
    }

    if (!graph.getAudioResources().empty()) {
        Array<var> audioResources;
        for (const auto& resource : graph.getAudioResources()) {
            audioResources.add(audioResourceToJSON(resource));
        }
        root->setProperty("audioResources", var(std::move(audioResources)));

        Array<var> audioResourceBindings;
        for (const auto& binding : graph.getAudioResourceBindings()) {
            audioResourceBindings.add(audioResourceBindingToJSON(binding));
        }
        root->setProperty("audioResourceBindings", var(std::move(audioResourceBindings)));
    }

    Array<var> guides;
    for (const auto& guide : graph.getGuideCurves()) {
        guides.add(guideToJSON(guide));
    }
    root->setProperty("guides", var(std::move(guides)));

    Array<var> guideHeatmaps;
    for (const auto& heatmap : graph.getGuideHeatmaps()) {
        if (heatmap != nullptr) {
            guideHeatmaps.add(guideHeatmapToJSON(*heatmap));
        }
    }
    root->setProperty("guideHeatmaps", var(std::move(guideHeatmaps)));

    Array<var> guideAssignments;
    for (const auto& assignment : graph.getGuideAssignments()) {
        guideAssignments.add(guideAssignmentToJSON(assignment));
    }
    root->setProperty("guideAssignments", var(std::move(guideAssignments)));

    Array<var> edges;
    for (const auto& edge : graph.getEdges()) {
        edges.add(edgeToJSON(edge));
    }
    root->setProperty("edges", var(std::move(edges)));

    Array<var> probes;
    for (const auto& probe : graph.getSignalProbes()) {
        probes.add(probeToJSON(probe));
    }
    root->setProperty("probes", var(std::move(probes)));
    if (!presentation.empty()) {
        root->setProperty(
                "presetPresentation",
                PresetPresentationCodec::writeJSON(presentation));
    }
    return var(root.release());
}

GraphLoadResult GraphSerializer::readJSON(const var& value) const {
    GraphLoadResult result;
    var migratedValue = value.clone();
    const auto representationMigration =
            GlobalAudioGraphRepresentationMigration().migrate(migratedValue);
    if (!representationMigration.succeeded()) {
        result.issues.push_back({
                GraphLoadCode::UnsupportedVersion,
                representationMigration.error
        });
        return result;
    }
    const auto trimeshMigration =
            TrimeshSemanticRepresentationMigration().migrate(migratedValue);
    if (!trimeshMigration.succeeded()) {
        result.issues.push_back({
                GraphLoadCode::UnsupportedVersion,
                trimeshMigration.error
        });
        return result;
    }
    const auto dimensionalityMigration = MeshDimensionalityMigration().migrate(migratedValue);
    if (!dimensionalityMigration.succeeded()) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema, dimensionalityMigration.error });
        return result;
    }
    const auto outputMigration = OutputStageRepresentationMigration().migrate(migratedValue);
    if (outputMigration.failed()) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema, outputMigration.getErrorMessage() });
        return result;
    }
    const auto* root = migratedValue.getDynamicObject();
    if (root == nullptr || root->getProperty("format").toString() != formatId) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema, "Root object is not a Cycle V2 graph" });
        return result;
    }
    const int formatVersion = (int) root->getProperty("formatVersion");
    if (formatVersion != currentFormatVersion) {
        result.issues.push_back({ GraphLoadCode::UnsupportedVersion, "Unsupported Cycle V2 graph format version" });
        return result;
    }
    const int savedUnisonWidthLayoutVersion =
            (int) root->getProperty("unisonWidthLayoutVersion");

    const var description = root->getProperty("presetPresentation").getProperty("description", {});
    if (!description.isVoid() && (!description.isString()
            || description.toString().length() > maximumExplanationLength)) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema,
                "Preset description must be text of at most 16384 characters" });
        return result;
    }
    const auto presentation = PresetPresentationCodec::readJSON(
            root->getProperty("presetPresentation"));
    result.presentation = presentation.presentation;
    result.presentationWarning = presentation.warning;

    const auto* encodedNodes = root->getProperty("nodes").getArray();
    const var encodedGroupsValue = root->getProperty("nodeGroups");
    const auto* encodedGroups = encodedGroupsValue.getArray();
    const auto* encodedEdges = root->getProperty("edges").getArray();
    const auto* encodedProbes = root->getProperty("probes").getArray();
    const auto* encodedGuides = root->getProperty("guides").getArray();
    const auto* encodedGuideHeatmaps = root->getProperty("guideHeatmaps").getArray();
    const auto* encodedGuideAssignments = root->getProperty("guideAssignments").getArray();
    if (encodedNodes == nullptr || encodedEdges == nullptr || encodedProbes == nullptr
            || encodedGuides == nullptr || encodedGuideHeatmaps == nullptr
            || encodedGuideAssignments == nullptr) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema,
                "Graph nodes, edges, probes, guides, heatmaps, and guide assignments must be arrays" });
        return result;
    }
    if (!encodedGroupsValue.isVoid() && encodedGroups == nullptr) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema,
                "Node groups must be an array" });
        return result;
    }

    const var encodedAudioResourcesValue = root->getProperty("audioResources");
    const var encodedAudioBindingsValue = root->getProperty("audioResourceBindings");
    const auto* encodedAudioResources = encodedAudioResourcesValue.getArray();
    const auto* encodedAudioBindings = encodedAudioBindingsValue.getArray();
    if ((!encodedAudioResourcesValue.isVoid() && encodedAudioResources == nullptr)
            || (!encodedAudioBindingsValue.isVoid() && encodedAudioBindings == nullptr)) {
        result.issues.push_back({ GraphLoadCode::InvalidSchema,
                "Audio resources and bindings must be arrays" });
        return result;
    }

    const auto& registry = NodeDefinitionRegistry::instance();
    std::unordered_set<String, StringHash> nodeIds;
    std::unordered_set<String, StringHash> legacyEnvelopeIds;
    std::unordered_map<String, float, StringHash> legacyPanRanges;
    for (const auto& encodedValue : *encodedNodes) {
        const auto* encoded = encodedValue.getDynamicObject();
        String nodeId;
        String kindId;
        if (encoded == nullptr
                || !readRequiredString(*encoded, "id", nodeId)
                || !readRequiredString(*encoded, "kind", kindId)) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema, "Node identity and kind must be non-empty strings" });
            continue;
        }
        if (!nodeIds.emplace(nodeId).second) {
            result.issues.push_back({ GraphLoadCode::DuplicateIdentity, "Duplicate node identity '" + nodeId + "'" });
            continue;
        }
        const auto* definition = registry.find(kindId);
        if (definition == nullptr) {
            result.issues.push_back({ GraphLoadCode::UnknownNodeType, "Unknown node kind '" + kindId + "'" });
            continue;
        }
        if ((int) encoded->getProperty("definitionVersion") != definition->version) {
            result.issues.push_back({ GraphLoadCode::UnsupportedVersion, "Unsupported definition version for node '" + nodeId + "'" });
            continue;
        }

        Node node = GraphNodeFactory().createNode(definition->kind, nodeId, {});
        const auto* position = encoded->getProperty("position").getDynamicObject();
        if (position == nullptr) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema, "Node '" + nodeId + "' has no valid position" });
            continue;
        }
        const double x = position->getProperty("x");
        const double y = position->getProperty("y");
        if (!std::isfinite(x) || !std::isfinite(y)) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema, "Node '" + nodeId + "' position is not finite" });
            continue;
        }
        const float legacyUnisonOffset = node.kind == NodeKind::Unison
                && savedUnisonWidthLayoutVersion < unisonWidthLayoutVersion
                ? node.bounds.getWidth() - legacyUnisonWidth
                : 0.f;
        node.bounds.setPosition((float) x - legacyUnisonOffset, (float) y);

        const var reverseInputPortOrder = encoded->getProperty("reverseInputPortOrder");
        if (!reverseInputPortOrder.isVoid() && !reverseInputPortOrder.isBool()) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema,
                    "Node '" + nodeId + "' has invalid input port order" });
            continue;
        }
        node.reverseInputPortOrder = reverseInputPortOrder.isBool()
                && (bool) reverseInputPortOrder;

        const var portSides = encoded->getProperty("portSides");
        const auto* portSideGroups = portSides.getDynamicObject();
        if ((!portSides.isVoid() && portSideGroups == nullptr)
                || (portSideGroups != nullptr
                    && (!applyPortSideOverrides(portSideGroups->getProperty("inputs"), node.inputs)
                        || !applyPortSideOverrides(portSideGroups->getProperty("outputs"), node.outputs)))) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema,
                    "Node '" + nodeId + "' has invalid port side overrides" });
            continue;
        }

        const auto* parameters = encoded->getProperty("parameters").getDynamicObject();
        if (parameters == nullptr) {
            result.issues.push_back({ GraphLoadCode::InvalidParameter, "Node '" + nodeId + "' parameters must be an object" });
            continue;
        }
        bool parametersValid = true;
        if (node.kind == NodeKind::SpectralLayer && parameters->hasProperty("range")) {
            const var rangeValue = parameters->getProperty("range");
            const double range = rangeValue;
            if ((!rangeValue.isDouble() && !rangeValue.isInt() && !rangeValue.isInt64())
                    || !std::isfinite(range)
                    || range < 0.0
                    || range > 1.0) {
                result.issues.push_back({ GraphLoadCode::InvalidParameter,
                        "Invalid legacy range on Pan node '" + nodeId + "'" });
                continue;
            }
            legacyPanRanges.emplace(nodeId, (float) range);
        }
        if (node.kind == NodeKind::SpectralLayer && parameters->hasProperty("mode")) {
            const var mode = parameters->getProperty("mode");
            if (!mode.isString()
                    || (mode.toString() != "auto"
                            && mode.toString() != "additive"
                            && mode.toString() != "multiplicative")) {
                result.issues.push_back({ GraphLoadCode::InvalidParameter,
                        "Invalid legacy mode on Pan node '" + nodeId + "'" });
                continue;
            }
        }
        // Graphs written before the spectral clock option used pitch-clocked playback.
        if (node.kind == NodeKind::VoiceContext && !parameters->hasProperty("pitchIndependentSpectralControl")) {
            for (auto& parameter : node.parameters) {
                if (parameter.id == "pitchIndependentSpectralControl") {
                    parameter.value = "0";
                    break;
                }
            }
        }
        if (node.kind == NodeKind::Envelope && !parameters->hasProperty("purpose")) {
            legacyEnvelopeIds.emplace(nodeId);
        }
        for (const auto& property : parameters->getProperties()) {
            const String parameterId = property.name.toString();
            if (isRemovedLegacyParameter(node.kind, parameterId)
                    || (node.kind == NodeKind::VoiceContext && parameterId == "voices")) {
                continue;
            }
            const auto* parameterDefinition = registry.findParameter(node.kind, parameterId);
            String normalized;
            if (parameterDefinition == nullptr
                    || !parameterFromJSON(property.value, *parameterDefinition, normalized)) {
                result.issues.push_back({ GraphLoadCode::InvalidParameter,
                        "Invalid parameter '" + parameterId + "' on node '" + nodeId + "'" });
                parametersValid = false;
                break;
            }
            auto found = std::find_if(node.parameters.begin(), node.parameters.end(), [&](const auto& parameter) {
                return parameter.id == parameterId;
            });
            jassert(found != node.parameters.end());
            found->value = parameterDefinition->normalized(normalized);
        }
        if (!parametersValid) {
            continue;
        }
        applyEnvelopePurpose(node);

        if (definition->modelCodec != nullptr) {
            String error;
            node.model = definition->modelCodec->readJSON(encoded->getProperty("model"), error);
            if (node.model == nullptr) {
                result.issues.push_back({ GraphLoadCode::InvalidModel,
                        "Invalid model for node '" + nodeId + "': " + error });
                continue;
            }
        } else if (!encoded->getProperty("model").isVoid()) {
            result.issues.push_back({ GraphLoadCode::InvalidModel, "Node '" + nodeId + "' does not accept a model" });
            continue;
        }
        const var editor = encoded->getProperty("editor");
        if (!editor.isVoid() && editor.getDynamicObject() == nullptr) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema, "Node '" + nodeId + "' editor state must be an object" });
            continue;
        }
        const var rationale = encoded->getProperty("rationale");
        if (!rationale.isVoid() && (!rationale.isString()
                || rationale.toString().length() > maximumExplanationLength)) {
            result.issues.push_back({ GraphLoadCode::InvalidSchema,
                    "Node rationale must be text of at most 16384 characters" });
            continue;
        }
        node.rationale = rationale.toString();
        node.editorState = editor;
        registry.normalize(node);
        result.graph.addNode(std::move(node));
    }

    if (encodedGroups != nullptr) {
        for (const var& value : *encodedGroups) {
            const auto* encoded = value.getDynamicObject();
            const auto* members = encoded != nullptr
                    ? encoded->getProperty("nodeIds").getArray() : nullptr;
            NodeGroup group;
            if (encoded == nullptr || members == nullptr
                    || !readRequiredString(*encoded, "id", group.id)
                    || !readRequiredString(*encoded, "title", group.title)
                    || members->size() < 2) {
                result.issues.push_back({ GraphLoadCode::InvalidGraph,
                        "Node group identity, title, and members must be valid" });
                continue;
            }
            for (const var& member : *members) {
                if (!member.isString()) {
                    group.nodeIds.clear();
                    break;
                }
                group.nodeIds.push_back(member.toString());
            }
            group.collapsed = (bool) encoded->getProperty("collapsed");
            const var rationale = encoded->getProperty("rationale");
            if (encoded->hasProperty("rationale") && (!rationale.isString()
                    || rationale.toString().length() > maximumExplanationLength)) {
                result.issues.push_back({ GraphLoadCode::InvalidSchema,
                        "Group rationale must be text of at most 16384 characters" });
                continue;
            }
            group.rationale = rationale.toString();
            if (encoded->hasProperty("informationCardOffset")) {
                Point<float> offset;
                if (!informationCardOffsetFromJSON(encoded->getProperty("informationCardOffset"), offset)) {
                    result.issues.push_back({ GraphLoadCode::InvalidSchema,
                            "Group information card offset must contain finite x/y within 100000 world units" });
                    continue;
                }
                group.informationCardOffset = offset;
            }
            if (!result.graph.addNodeGroup(std::move(group))) {
                result.issues.push_back({ GraphLoadCode::InvalidGraph,
                        "Node group has duplicate or missing members" });
            }
        }
    }

    std::unordered_set<String, StringHash> audioResourceIds;
    if (encodedAudioResources != nullptr) {
        for (const var& encoded : *encodedAudioResources) {
            AudioSampleResource resource;
            if (!audioResourceFromJSON(encoded, resource)) {
                result.issues.push_back({ GraphLoadCode::InvalidSchema,
                        "Audio resource is malformed" });
                continue;
            }
            if (!audioResourceIds.emplace(resource.id).second
                    || !result.graph.addAudioResource(std::move(resource))) {
                result.issues.push_back({ GraphLoadCode::DuplicateIdentity,
                        "Audio resource identity must be unique" });
            }
        }
    }

    std::unordered_set<String, StringHash> audioBindingNodeIds;
    if (encodedAudioBindings != nullptr) {
        for (const var& encoded : *encodedAudioBindings) {
            NodeAudioResourceBinding binding;
            if (!audioResourceBindingFromJSON(encoded, binding)) {
                result.issues.push_back({ GraphLoadCode::InvalidSchema,
                        "Audio resource binding is malformed" });
                continue;
            }
            if (!audioBindingNodeIds.emplace(binding.nodeId).second) {
                result.issues.push_back({ GraphLoadCode::DuplicateIdentity,
                        "A node may have only one audio resource binding" });
                continue;
            }
            if (!result.graph.bindAudioResource(std::move(binding))) {
                result.issues.push_back({ GraphLoadCode::InvalidGraph,
                        "Audio resource binding has a missing node or resource" });
            }
        }
    }

    std::unordered_set<String, StringHash> heatmapIds;
    for (const auto& encodedValue : *encodedGuideHeatmaps) {
        const auto* encoded = encodedValue.getDynamicObject();
        String id;
        String filename;
        String mediaType;
        String base64;
        if (encoded == nullptr
                || !readRequiredString(*encoded, "id", id)
                || !readRequiredString(*encoded, "filename", filename)
                || !readRequiredString(*encoded, "mediaType", mediaType)
                || !readRequiredString(*encoded, "data", base64)
                || !heatmapIds.emplace(id).second) {
            result.issues.push_back({ GraphLoadCode::DuplicateIdentity,
                    "Guide heatmap identity and encoded data must be unique and non-empty" });
            continue;
        }
        MemoryOutputStream decoded;
        String error;
        if (!Base64::convertFromBase64(decoded, base64)) {
            result.issues.push_back({ GraphLoadCode::InvalidModel,
                    "Guide heatmap data is not valid Base64" });
            continue;
        }
        const GuideHeatmapAssetPtr asset = GuideHeatmapAsset::decode(
                decoded.getMemoryBlock(), filename, error);
        if (asset == nullptr || asset->id() != id || asset->mediaType() != mediaType
                || asset->width() != (int) encoded->getProperty("width")
                || asset->height() != (int) encoded->getProperty("height")
                || !result.graph.addGuideHeatmap(asset)) {
            result.issues.push_back({ GraphLoadCode::InvalidModel,
                    "Invalid Guide heatmap asset: " + error });
        }
    }

    std::unordered_set<String, StringHash> guideIds;
    std::unordered_set<String, StringHash> guideLabels;
    for (const auto& encodedValue : *encodedGuides) {
        const auto* encoded = encodedValue.getDynamicObject();
        GuideCurveResource guide;
        if (encoded == nullptr
                || !readRequiredString(*encoded, "id", guide.id)
                || !readRequiredString(*encoded, "shortLabel", guide.shortLabel)
                || !guideIds.emplace(guide.id).second
                || !guideLabels.emplace(guide.shortLabel).second) {
            result.issues.push_back({ GraphLoadCode::DuplicateIdentity,
                    "Guide identity and short label must be unique non-empty strings" });
            continue;
        }
        guide.name = encoded->getProperty("name").toString();
        guide.colourIndex = (int) encoded->getProperty("colourIndex");
        guide.shelfOrder = (int) encoded->getProperty("shelfOrder");
        const var enabled = encoded->getProperty("enabled");
        const double noise = encoded->getProperty("noise");
        const double dcOffset = encoded->getProperty("dcOffset");
        const double phase = encoded->getProperty("phase");
        if (!enabled.isBool() || !std::isfinite(noise) || !std::isfinite(dcOffset)
                || !std::isfinite(phase)) {
            result.issues.push_back({ GraphLoadCode::InvalidParameter,
                    "Guide parameters must be finite and enabled must be boolean" });
            continue;
        }
        guide.enabled = (bool) enabled;
        guide.noise = (float) noise;
        guide.dcOffset = (float) dcOffset;
        guide.phase = (float) phase;
        const var noiseSeed = encoded->getProperty("noiseSeed");
        if (!noiseSeed.isVoid() && !noiseSeed.isInt() && !noiseSeed.isInt64()) {
            result.issues.push_back({ GraphLoadCode::InvalidParameter,
                    "Guide noise seed must be an integer" });
            continue;
        }
        guide.noiseSeed = noiseSeed.isVoid() ? -1 : (int) noiseSeed;
        const var encodedRevision = encoded->getProperty("revision");
        const int64 guideRevision = (int64) encodedRevision;
        guide.heatmapAssetId = encoded->getProperty("heatmapAssetId").toString();
        if (encodedRevision.isVoid() || guideRevision < 1
                || (guide.heatmapAssetId.isNotEmpty()
                        && result.graph.findGuideHeatmap(guide.heatmapAssetId) == nullptr)) {
            result.issues.push_back({ GraphLoadCode::InvalidModel,
                    "Guide revision and heatmap reference must be valid" });
            continue;
        }
        guide.revision = (uint64_t) guideRevision;
        String error;
        guide.model = GuideCurveModelCodec().readJSON(
                encoded->getProperty("model"), error);
        if (guide.model == nullptr || !result.graph.addGuideCurve(std::move(guide))) {
            result.issues.push_back({ GraphLoadCode::InvalidModel,
                    "Invalid model for Guide Curve resource: " + error });
        }
    }

    for (const auto& encodedValue : *encodedGuideAssignments) {
        const auto* encoded = encodedValue.getDynamicObject();
        GuideCurveAssignment assignment;
        const auto* target = encoded != nullptr
                ? encoded->getProperty("target").getDynamicObject()
                : nullptr;
        String field;
        if (encoded == nullptr
                || target == nullptr
                || !readRequiredString(*encoded, "guideId", assignment.guideId)
                || !readRequiredString(*encoded, "targetNodeId", assignment.targetNodeId)
                || !readRequiredString(*target, "field", field)
                || !guideFieldFromJSON(field, assignment.target.field)) {
            result.issues.push_back({ GraphLoadCode::InvalidGraph,
                    "Guide assignment must contain a typed cube-component target" });
            continue;
        }
        const String targetKind = target->getProperty("kind").toString();
        if (targetKind == "envelopeCubeComponent") {
            assignment.targetKind = GuideCurveTargetKind::EnvelopeCubeComponent;
        } else if (targetKind != "trimeshCubeComponent") {
            result.issues.push_back({ GraphLoadCode::InvalidGraph,
                    "Guide assignment has an unknown target kind" });
            continue;
        }
        assignment.target.cubeIndex = (int) target->getProperty("cubeIndex");
        const Node* targetNode = result.graph.findNode(assignment.targetNodeId);
        if (assignment.target.cubeIndex < 0 || targetNode == nullptr
                || (assignment.targetKind == GuideCurveTargetKind::TrimeshCubeComponent
                        ? targetNode->kind != NodeKind::TrilinearMesh
                        : targetNode->kind != NodeKind::Envelope)
                || !result.graph.assignGuideCurve(std::move(assignment))) {
            result.issues.push_back({ GraphLoadCode::InvalidGraph,
                    "Guide assignment references an invalid resource or target" });
        }
    }

    for (const auto& encodedValue : *encodedEdges) {
        const auto* encoded = encodedValue.getDynamicObject();
        Edge edge;
        if (encoded == nullptr
                || !readRequiredString(*encoded, "sourceNodeId", edge.sourceNodeId)
                || !readRequiredString(*encoded, "sourcePortId", edge.sourcePortId)
                || !readRequiredString(*encoded, "destNodeId", edge.destNodeId)
                || !readRequiredString(*encoded, "destPortId", edge.destPortId)) {
            result.issues.push_back({ GraphLoadCode::InvalidGraph, "Edge address fields must be non-empty strings" });
            continue;
        }
        const Node* sourceNode = result.graph.findNode(edge.sourceNodeId);
        const Node* destinationNode = result.graph.findNode(edge.destNodeId);
        const Port* source = sourceNode != nullptr ? findPort(*sourceNode, edge.sourcePortId, false) : nullptr;
        const Port* destination = destinationNode != nullptr
                ? findPort(*destinationNode, edge.destPortId, true)
                : nullptr;
        if (source == nullptr || destination == nullptr) {
            result.issues.push_back({ GraphLoadCode::InvalidGraph, "Edge references an unknown node or static port" });
            continue;
        }
        const bool typedStaticAttachment = source != nullptr
                && destination != nullptr
                && source->connectionKind != ConnectionKind::Signal
                && source->connectionKind == destination->connectionKind
                && source->attachmentType != AttachmentType::None
                && source->attachmentType == destination->attachmentType;
        edge.domain = resolvedEdgeDomain(*source, *destination);
        ConnectionKind inferredConnectionKind = ConnectionKind::Signal;
        AttachmentType inferredAttachmentType = AttachmentType::None;
        if (destination->purpose == PortPurpose::ScratchAttachment) {
            inferredConnectionKind = ConnectionKind::ProcessingAttachment;
            inferredAttachmentType = AttachmentType::ScratchEnvelope;
        } else if (typedStaticAttachment) {
            inferredConnectionKind = source->connectionKind;
            inferredAttachmentType = source->attachmentType;
        }
        const var encodedConnectionKind = encoded->getProperty("connectionKind");
        const var encodedAttachmentType = encoded->getProperty("attachmentType");
        const auto connectionKind = encodedConnectionKind.isVoid()
                ? std::optional<ConnectionKind>(inferredConnectionKind)
                : connectionKindForId(encodedConnectionKind.toString());
        const auto attachmentType = encodedAttachmentType.isVoid()
                && connectionKind == inferredConnectionKind
                ? std::optional<AttachmentType>(inferredAttachmentType)
                : attachmentTypeForId(encodedAttachmentType.toString());
        if (!connectionKind.has_value() || !attachmentType.has_value()) {
                result.issues.push_back({
                        GraphLoadCode::InvalidGraph,
                        "Edge has invalid connection or attachment metadata"
                });
                continue;
        }
        edge.connectionKind = *connectionKind;
        edge.attachmentType = *attachmentType;
        result.graph.addEdge(std::move(edge));
    }

    for (const auto& entry : legacyPanRanges) {
        const String& panNodeId = entry.first;
        for (const auto& edge : result.graph.getEdges()) {
            if (edge.destNodeId != panNodeId || edge.destPortId != "in") {
                continue;
            }
            Node* source = result.graph.findNodeForEditing(edge.sourceNodeId);
            if (source == nullptr || source->kind != NodeKind::TrilinearMesh) {
                break;
            }
            for (auto& parameter : source->parameters) {
                if (parameter.id == "range") {
                    const auto* definition = registry.findParameter(
                            NodeKind::TrilinearMesh,
                            "range");
                    jassert(definition != nullptr);
                    parameter.value = definition != nullptr
                            ? definition->normalized(String(entry.second, 6))
                            : String(entry.second, 6);
                    break;
                }
            }
            break;
        }
    }

    for (const auto& nodeId : legacyEnvelopeIds) {
        Node* envelope = result.graph.findNodeForEditing(nodeId);
        if (envelope == nullptr) {
            continue;
        }
        EnvelopePurpose purpose = EnvelopePurpose::Control;
        for (const auto& edge : result.graph.getEdges()) {
            if (edge.sourceNodeId != nodeId || edge.sourcePortId != "env") {
                continue;
            }
            purpose = edge.isProcessingAttachment()
                    ? EnvelopePurpose::Scratch
                    : EnvelopePurpose::Volume;
            break;
        }
        for (auto& parameter : envelope->parameters) {
            if (parameter.id == "purpose") {
                parameter.value = envelopePurposeToString(purpose);
                break;
            }
        }
        applyEnvelopePurpose(*envelope);
    }

    std::unordered_set<String, StringHash> probeIds;
    for (const auto& encodedValue : *encodedProbes) {
        const auto* encoded = encodedValue.getDynamicObject();
        SignalProbe probe;
        if (encoded == nullptr
                || !readRequiredString(*encoded, "id", probe.id)
                || !readRequiredString(*encoded, "sourceNodeId", probe.sourceNodeId)
                || !readRequiredString(*encoded, "sourcePortId", probe.sourcePortId)
                || !readRequiredString(*encoded, "anchorDestNodeId", probe.anchorDestNodeId)
                || !readRequiredString(*encoded, "anchorDestPortId", probe.anchorDestPortId)
                || !probeIds.emplace(probe.id).second) {
            result.issues.push_back({ GraphLoadCode::DuplicateIdentity, "Invalid or duplicate signal probe identity" });
            continue;
        }
        probe.label = encoded->getProperty("label").toString();
        probe.tapPosition = (float) encoded->getProperty("tapPosition");
        probe.railOrder = (int) encoded->getProperty("railOrder");
        probe.view = presetPreviewViewForId(encoded->getProperty("view").toString())
                .value_or((bool) encoded->getProperty("frequencyView")
                        ? PresetPreviewView::Spectrum : PresetPreviewView::Time);
        if (encoded->hasProperty("canvasX") && encoded->hasProperty("canvasY")) {
            const float x = (float) encoded->getProperty("canvasX");
            const float y = (float) encoded->getProperty("canvasY");
            if (!std::isfinite(x) || !std::isfinite(y)) {
                result.issues.push_back({ GraphLoadCode::InvalidGraph, "Signal probe canvas position must be finite" });
                continue;
            }
            probe.canvasPosition = juce::Point<float>(x, y);
        }
        if (!std::isfinite(probe.tapPosition) || probe.tapPosition < 0.f || probe.tapPosition > 1.f) {
            result.issues.push_back({ GraphLoadCode::InvalidGraph, "Signal probe tap position must be finite and normalized" });
            continue;
        }
        result.graph.addSignalProbe(std::move(probe));
    }

    if (result.issues.empty()) {
        for (const auto& issue : GraphValidator().validate(result.graph)) {
            result.issues.push_back({ GraphLoadCode::InvalidGraph, issue.message });
        }
    }
    if (!result.issues.empty()) {
        result.graph = {};
    }
    return result;
}

String GraphSerializer::toJsonString(const NodeGraph& graph) const {
    return toJsonString(writeJSON(graph));
}

String GraphSerializer::toJsonString(
        const NodeGraph& graph,
        const PresetPresentation& presentation) const {
    return toJsonString(writeJSON(graph, presentation));
}

String GraphSerializer::toJsonString(const var& graphRepresentation) const {
    String result;
    appendCanonicalJSON(graphRepresentation, 0, result);
    return result + "\n";
}

NodeGraph GraphSerializer::fromJsonString(const String& json) const {
    return loadJsonString(json).graph;
}

GraphLoadResult GraphSerializer::loadJsonString(const String& json) const {
    if (json.trimStart().startsWithChar('<')) {
        GraphLoadResult result;
        result.issues.push_back({ GraphLoadCode::InvalidJson, "Legacy XML Cycle V2 graphs are not supported" });
        return result;
    }

    var parsed;
    const Result parseResult = JSON::parse(json, parsed);
    if (parseResult.failed()) {
        GraphLoadResult result;
        result.issues.push_back({ GraphLoadCode::InvalidJson, "Could not parse Cycle V2 graph JSON: " + parseResult.getErrorMessage() });
        return result;
    }
    return readJSON(parsed);
}

}
