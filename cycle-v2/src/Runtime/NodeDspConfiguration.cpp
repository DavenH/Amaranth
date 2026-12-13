#include <algorithm>

#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Curve/Mesh/Mesh.h>

#include "Runtime/NodeDspConfiguration.h"
#include "Nodes/Compressor/CompressorConfiguration.h"

#include "Graph/NodeParameterMap.h"
#include "Graph/TrimeshSignalSemantics.h"
#include "Nodes/Control/ModulationSource.h"
#include "Nodes/Control/ModulationTriple.h"
#include "Nodes/Delay/DelaySignalProcessor.h"
#include "Nodes/Effects/EffectSignalProcessors.h"
#include "Nodes/Envelope/EnvelopeSignalProcessor.h"
#include "Nodes/ImpulseResponse/ImpulseResponseAnalysis.h"
#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"
#include "Nodes/Trimesh/Dsp/TrimeshGuidePreparation.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Nodes/Unison/UnisonNode.h"
#include "Nodes/Waveshaper/WaveshaperSignalProcessor.h"

namespace CycleV2 {

namespace {

const Node* connectedSignalDestination(const NodeGraph* graph, const String& nodeId) {
    if (graph == nullptr) {
        return nullptr;
    }
    for (const auto& edge : graph->getEdges()) {
        if (edge.sourceNodeId == nodeId && edge.sourcePortId == "out" && !edge.isAttachment()) {
            return graph->findNode(edge.destNodeId);
        }
    }
    return nullptr;
}

int connectedSignalInputCount(const NodeGraph* graph, const String& nodeId) {
    if (graph == nullptr) {
        return 0;
    }

    return static_cast<int>(std::count_if(
            graph->getEdges().begin(),
            graph->getEdges().end(),
            [&](const Edge& edge) {
                return !edge.isAttachment() && edge.destNodeId == nodeId;
            }));
}

const Node* effectiveOperationAfterTransparentNodes(
        const NodeGraph* graph,
        const String& nodeId) {
    const Node* destination = connectedSignalDestination(graph, nodeId);
    while (destination != nullptr) {
        const bool transparentPan = destination->kind == NodeKind::SpectralLayer;
        const bool loneOperation = (destination->kind == NodeKind::Add
                        || destination->kind == NodeKind::Multiply)
                && connectedSignalInputCount(graph, destination->id) < 2
                && connectedSignalDestination(graph, destination->id) != nullptr;
        if (!transparentPan && !loneOperation) {
            break;
        }
        destination = connectedSignalDestination(graph, destination->id);
    }
    return destination;
}

bool feedsMultiply(const NodeGraph* graph, const String& nodeId) {
    const Node* destination = effectiveOperationAfterTransparentNodes(graph, nodeId);
    return destination != nullptr && destination->kind == NodeKind::Multiply;
}

bool resolvesMultiplicative(const NodeGraph* graph, const String& nodeId) {
    return feedsMultiply(graph, nodeId);
}

bool scratchSourceEnabled(
        const NodeGraph* graph,
        const String& nodeId,
        const String& resolvedSourceNodeId) {
    if (graph == nullptr) {
        return true;
    }
    if (resolvedSourceNodeId.isNotEmpty()) {
        const Node* source = graph->findNode(resolvedSourceNodeId);
        return source == nullptr
                || NodeParameterMap(*source).boolValue("enabled", true);
    }
    for (const auto& edge : graph->getEdges()) {
        if (edge.destNodeId != nodeId
                || edge.destPortId != "scratch"
                || edge.attachmentType != AttachmentType::ScratchEnvelope) {
            continue;
        }
        const Node* source = graph->findNode(edge.sourceNodeId);
        return source == nullptr
                || NodeParameterMap(*source).boolValue("enabled", true);
    }
    return true;
}

void applyTrimeshParameters(
        TrimeshConfiguration& configuration,
        const std::vector<NodeParameter>& parameters) {
    const NodeParameterMap parameterMap(parameters);
    configuration.enabled = parameterMap.boolValue("enabled", true);
    configuration.gain = CycleDsp::outputGain(parameterMap.floatValue("gain", 0.5f));
    configuration.range = parameterMap.floatValue("range", 0.5f);
    configuration.phaseVelocity = parameterMap.stringValue("phaseMode", "absolute")
            == "velocity";
    configuration.bipolar = TrimeshSignalSemantics::isBipolar(parameters);
    configuration.morph = {
            parameterMap.floatValue("yellow", 0.5f),
            parameterMap.floatValue("red", 0.5f),
            parameterMap.floatValue("blue", 0.5f)
    };
    configuration.dimensionCount = parameterMap.intValue("dimensionCount", 0);
    if (configuration.dimensionCount != 0) {
        configuration.staticSlice.reset();
    }
    const String axis = parameterMap.stringValue("primaryAxis", "yellow");
    configuration.primaryViewAxis = axis == "red" ? Vertex::Red
            : (axis == "blue" ? Vertex::Blue : Vertex::Time);
}

std::shared_ptr<TrimeshConfiguration> buildTrimeshConfiguration(
        const std::vector<NodeParameter>& parameters,
        const NodeModelStatePtr& model,
        const NodeGraph* graph,
        const String& nodeId,
        const String& scratchSourceNodeId) {
    auto configuration = std::make_shared<TrimeshConfiguration>();
    const NodeModelStatePtr modelToUse = model != nullptr
            ? model
            : TrimeshNodeModelCodec().createDefault();
    const auto typedModel = std::dynamic_pointer_cast<const TrimeshNodeModelState>(modelToUse);
    if (typedModel == nullptr) {
        return {};
    }
    applyTrimeshParameters(*configuration, parameters);
    configuration->scratchSourceEnabled = MorphDimensions::trimesh(configuration->dimensionCount).active(Vertex::Time)
            && scratchSourceEnabled(
            graph,
            nodeId,
            scratchSourceNodeId);
    configuration->mesh = typedModel->sharedMesh();
    if (graph != nullptr) {
        const Node* node = graph->findNode(nodeId);
        if (node != nullptr) {
            auto guides = TrimeshGuidePreparation::prepare(
                    *graph,
                    *node,
                    *configuration->mesh);
            configuration->mesh = std::move(guides.mesh);
            configuration->guideCurveProvider = std::move(guides.provider);
            configuration->guideAssignmentCount = guides.assignmentCount;
        }
    }
    if (configuration->dimensionCount == 0) {
        configuration->staticSlice = std::make_shared<const Rasterization::PreparedMeshSlice>(
                Rasterization::PreparedMeshSlice::forMesh(*configuration->mesh,
                        configuration->morph, Vertex::Time));
    }
    return configuration;
}

}

std::shared_ptr<const INodeDspConfiguration>
NodeDspConfigurationFactory::refreshTrimeshParameters(
        const std::vector<NodeParameter>& parameters,
        const INodeDspConfiguration* previous) {
    const auto* configuration = dynamic_cast<const TrimeshConfiguration*>(previous);
    if (configuration == nullptr || configuration->role() != AudioModuleRole::MeshSource) {
        return {};
    }
    auto refreshed = std::make_shared<TrimeshConfiguration>(*configuration);
    applyTrimeshParameters(*refreshed, parameters);
    return refreshed;
}

String NodeDspConfigurationFactory::keyFor(
        AudioModuleRole role,
        const std::vector<NodeParameter>& parameters,
        const NodeModelStatePtr& model,
        const AudioExecutionSpec& spec,
        const NodeGraph* graph,
        const String& nodeId,
        const String& scratchSourceNodeId) const {
    String key((int) role);
    const NodeParameterMap parameterMap(parameters);
    (void) spec;

    for (const auto& parameter : parameters) {
        key << ":" << parameter.id << "=" << parameter.value;
    }
    if (model != nullptr) {
        key << ":model=" << model->schemaId()
                << ":" << model->schemaVersion()
                << ":" << String((int64) model->revision())
                << ":" << String::toHexString(
                        (int64) reinterpret_cast<uintptr_t>(model.get()));
    }
    if (graph != nullptr) {
        key << GuideCurveMeshPreparation::configurationKey(*graph, nodeId);
    }
    if (role == AudioModuleRole::MeshSource) {
        key << ":scratchSourceEnabled="
            << (scratchSourceEnabled(graph, nodeId, scratchSourceNodeId) ? 1 : 0);
    }
    if (role == AudioModuleRole::SpectralLayer) {
        key << ":multiplicative=" << (resolvesMultiplicative(graph, nodeId) ? 1 : 0);
    }
    if (role == AudioModuleRole::ImpulseResponse) {
        key << IrSignalProcessor::resourceConfigurationKey(graph, nodeId);
    }

    return key;
}

std::shared_ptr<const INodeDspConfiguration> NodeDspConfigurationFactory::create(
        AudioModuleRole role,
        const std::vector<NodeParameter>& parameters,
        const NodeModelStatePtr& model,
        const AudioExecutionSpec& spec,
        const NodeGraph* graph,
        const String& nodeId,
        const String& scratchSourceNodeId,
        const INodeDspConfiguration* previous) const {
    if (role == AudioModuleRole::MeshSource) {
        return std::shared_ptr<const INodeDspConfiguration>(
                buildTrimeshConfiguration(
                        parameters,
                        model,
                        graph,
                        nodeId,
                        scratchSourceNodeId));
    }
    if (role == AudioModuleRole::ImpulseResponse) {
        if (!isSupportedImpulseResponseSampleRate(spec.sampleRate)) {
            return {};
        }
        return IrSignalProcessor::buildConfiguration(
                parameters,
                model,
                IrSignalProcessor::directResource(graph, nodeId));
    }
    if (role == AudioModuleRole::Reverb) {
        const auto* previousReverb = previous != nullptr
                        && previous->role() == AudioModuleRole::Reverb
                ? static_cast<const ReverbConfiguration*>(previous)
                : nullptr;
        return ReverbSignalProcessor::buildConfiguration(parameters, previousReverb);
    }
    if (role == AudioModuleRole::Gain) {
        auto configuration = std::make_shared<GainNodeConfiguration>();
        configuration->gain = CycleDsp::outputGain(NodeParameterMap(parameters).floatValue("gain", 0.5f));
        if (const auto* gain = dynamic_cast<const GainNodeConfiguration*>(previous)) {
            configuration->liveGain = gain->liveGain;
        }
        configuration->liveGain->store(configuration->gain, std::memory_order_release);
        return configuration;
    }
    if (role == AudioModuleRole::Envelope) {
        return EnvelopeSignalProcessor::buildConfiguration(
                parameters, model, graph, nodeId);
    }

    using Factory = std::shared_ptr<const INodeDspConfiguration> (*)(
            AudioModuleRole,
            const std::vector<NodeParameter>&,
            const NodeModelStatePtr&);
    struct Registration {
        AudioModuleRole role;
        Factory factory;
    };
    static const Registration registrations[] {
        { AudioModuleRole::ModulationSource, [](AudioModuleRole, const auto& values, const auto&) {
            return std::shared_ptr<const INodeDspConfiguration>(
                    ModulationSource::buildConfiguration(values));
        } },
        { AudioModuleRole::ModulationTriple, [](AudioModuleRole, const auto& values, const auto&) {
            return std::shared_ptr<const INodeDspConfiguration>(
                    buildModulationTripleConfiguration(values));
        } },
        { AudioModuleRole::WaveSource, [](AudioModuleRole roleToUse, const auto& values, const auto&) {
            auto configuration = buildTrimeshConfiguration(
                    values, {}, nullptr, {}, {});
            const NodeParameterMap parameters(values);
            configuration->processorRole = roleToUse;
            configuration->gain = parameters.floatValue("level", 1.f)
                    * parameters.floatValue("amplitude", 1.f);
            return std::shared_ptr<const INodeDspConfiguration>(configuration);
        } },
        { AudioModuleRole::ImageSource, [](AudioModuleRole roleToUse, const auto& values, const auto&) {
            auto configuration = std::make_shared<SourceNodeConfiguration>();
            configuration->processorRole = roleToUse;
            configuration->level = NodeParameterMap(values).floatValue("level", 1.f);
            return std::shared_ptr<const INodeDspConfiguration>(configuration);
        } },
        { AudioModuleRole::Fft, [](AudioModuleRole roleToUse, const auto& values, const auto&) {
            auto configuration = std::make_shared<FftNodeConfiguration>();
            configuration->processorRole = roleToUse;
            configuration->halfCycleCarry = false;
            return std::shared_ptr<const INodeDspConfiguration>(configuration);
        } },
        { AudioModuleRole::Ifft, [](AudioModuleRole roleToUse, const auto& values, const auto&) {
            auto configuration = std::make_shared<FftNodeConfiguration>();
            configuration->processorRole = roleToUse;
            configuration->halfCycleCarry = NodeParameterMap(values).stringValue("mode", "cyclic")
                    == "acyclicCarry";
            return std::shared_ptr<const INodeDspConfiguration>(configuration);
        } },
        { AudioModuleRole::Waveshaper, [](AudioModuleRole, const auto& values, const auto& modelState) {
            return std::shared_ptr<const INodeDspConfiguration>(
                    WaveshaperSignalProcessor::buildConfiguration(values, modelState));
        } },
        { AudioModuleRole::Compressor, [](AudioModuleRole, const auto& values, const auto&) {
            return std::shared_ptr<const INodeDspConfiguration>(
                    std::make_shared<CompressorConfiguration>(values));
        } },
        { AudioModuleRole::Delay, [](AudioModuleRole, const auto& values, const auto&) {
            auto configuration = std::make_shared<DelayConfiguration>();
            const NodeParameterMap parameters(values);
            configuration->enabled = parameters.boolValue("enabled", true);
            configuration->time = parameters.floatValue("time", 0.5f);
            configuration->feedback = parameters.floatValue("feedback", 0.5f);
            configuration->spin = parameters.floatValue("spin", 1.f);
            configuration->wet = parameters.floatValue("wet", 0.9f);
            configuration->spinIterations = parameters.floatValue("spinIters", 0.f);
            return std::shared_ptr<const INodeDspConfiguration>(configuration);
        } },
        { AudioModuleRole::Equalizer, [](AudioModuleRole, const auto& values, const auto&) {
            return std::shared_ptr<const INodeDspConfiguration>(
                    EqualizerSignalProcessor::buildConfiguration(values));
        } },
        { AudioModuleRole::Unison, [](AudioModuleRole, const auto& values, const auto& modelState) {
            return std::shared_ptr<const INodeDspConfiguration>(
                    buildUnisonNodeConfiguration(values, modelState));
        } },
    };

    if (role == AudioModuleRole::SpectralLayer) {
        auto configuration = std::make_shared<PanConfiguration>();
        const NodeParameterMap parameterMap(parameters);
        configuration->pan = parameterMap.floatValue("pan", 0.5f);
        configuration->multiplicative = resolvesMultiplicative(graph, nodeId);
        return configuration;
    }

    for (const auto& registration : registrations) {
        if (registration.role == role) {
            return registration.factory(role, parameters, model);
        }
    }

    return {};
}

}
