#include <Audio/CycleDsp/CycleDelay.h>
#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Audio/CycleDsp/IrModel.h>
#include <Audio/CycleDsp/UnisonCore.h>
#include <App/AppConstants.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <type_traits>

#include "Graph/NodeDefinition.h"

#include "Nodes/Control/ModulationSource.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Nodes/Unison/UnisonNode.h"
#include "Runtime/PreviewPitchResolver.h"

namespace CycleV2 {

namespace {

constexpr auto presentation = ParameterImpact::Presentation;
constexpr auto preview = ParameterImpact::Preview;
constexpr auto graph = ParameterImpact::GraphSemantics;
constexpr auto dsp = ParameterImpact::DspConfiguration;
constexpr auto reset = ParameterImpact::ProcessorReset;
constexpr float wideCompactPreviewWidth = 269.2f;

float defaultTrimeshKeyPosition() {
    return ModulationSource::normalizeKey(
            PreviewPitchResolver::defaultMidiNote,
            Constants::LowestMidiNote,
            Constants::HighestMidiNote);
}

Port input(
        String id,
        String label,
        PortDomain domain,
        ChannelLayout layout = ChannelLayout::Mono,
        PortPurpose purpose = PortPurpose::Signal,
        PortSide side = PortSide::Left,
        ConnectionKind connectionKind = ConnectionKind::Signal,
        AttachmentType attachmentType = AttachmentType::None,
        DefaultModulationSlot defaultSlot = DefaultModulationSlot::None,
        ControlTiming timing = ControlTiming::Unspecified) {
    return {
            std::move(id), std::move(label), domain, layout, purpose, true, side,
            purpose == PortPurpose::ScratchAttachment
                    ? ConnectionKind::ProcessingAttachment
                    : connectionKind,
            purpose == PortPurpose::ScratchAttachment
                    ? AttachmentType::ScratchEnvelope
                    : attachmentType,
            defaultSlot, timing
    };
}

Port output(
        String id,
        String label,
        PortDomain domain,
        ChannelLayout layout = ChannelLayout::Mono,
        PortSide side = PortSide::Right,
        ConnectionKind connectionKind = ConnectionKind::Signal,
        AttachmentType attachmentType = AttachmentType::None) {
    return {
            std::move(id), std::move(label), domain, layout, PortPurpose::Signal, false, side,
            connectionKind, attachmentType
    };
}

ParameterDefinition boolean(
        String id,
        String label,
        bool defaultValue,
        ParameterImpact impacts) {
    return {
            std::move(id),
            std::move(label),
            ParameterType::Boolean,
            defaultValue ? "1" : "0",
            {},
            impacts
    };
}

ParameterDefinition integer(
        String id,
        String label,
        int defaultValue,
        int minimum,
        int maximum,
        ParameterImpact impacts) {
    return {
            std::move(id),
            std::move(label),
            ParameterType::Integer,
            String(defaultValue),
            { (double) minimum, (double) maximum, {} },
            impacts
    };
}

ParameterDefinition number(
        String id,
        String label,
        float defaultValue,
        float minimum,
        float maximum,
        ParameterImpact impacts) {
    return {
            std::move(id),
            std::move(label),
            ParameterType::Float,
            String(defaultValue),
            { (double) minimum, (double) maximum, {} },
            impacts
    };
}

template<typename Forward>
ParameterDefinition physical(
        ParameterDefinition parameter,
        const char* id,
        const char* unit,
        Forward forward) {
    parameter.physicalMapping = ParameterPhysicalMapping {
            id, unit,
            [forward](double value, const ParameterMappingContext&) { return forward(value); },
            {}, std::is_integral_v<decltype(forward(0.0))>
    };
    return parameter;
}

template<typename Forward, typename Inverse>
ParameterDefinition physical(
        ParameterDefinition parameter,
        const char* id,
        const char* unit,
        Forward forward,
        Inverse inverse) {
    parameter = physical(std::move(parameter), id, unit, forward);
    parameter.physicalMapping->toStored =
            [inverse](double value, const ParameterMappingContext&) { return inverse(value); };
    return parameter;
}

ParameterDefinition timing(ParameterDefinition parameter, ControlTiming adoption) {
    parameter.controlTiming = adoption;
    return parameter;
}

ParameterDefinition delayTime() {
    auto parameter = number("time", "Time", 0.5f, 0.f, 1.f, dsp | presentation);
    parameter.physicalMapping = ParameterPhysicalMapping {
            "delayBeats", "beats",
            [](double value, const ParameterMappingContext& context) {
                return CycleDsp::delayBeats((float) value, context.beatsPerMeasure);
            },
            [](double value, const ParameterMappingContext& context) {
                return CycleDsp::delayUnitValueForBeats(value, context.beatsPerMeasure);
            }
    };
    return parameter;
}

ParameterDefinition reverbSize() {
    auto parameter = number("size", "Size", 0.5f, 0.f, 1.f, dsp | presentation);
    parameter.physicalMapping = ParameterPhysicalMapping {
            "reverbKernelSeconds", "seconds",
            [](double value, const ParameterMappingContext& context) {
                return CycleDsp::reverbKernelSeconds((float) value, context.sampleRate);
            }, {}
    };
    return parameter;
}

ParameterDefinition impulseHighPass() {
    auto parameter = number("highPass", "HighPass", 0.5f, 0.f, 1.f, dsp | presentation);
    parameter.physicalMapping = ParameterPhysicalMapping {
            "irPrefilterFrequency", "Hz",
            [](double value, const ParameterMappingContext& context) {
                return CycleDsp::irPrefilterFrequency(value, context.sampleRate);
            },
            [](double value, const ParameterMappingContext& context) {
                return CycleDsp::irPrefilterValueForFrequency((float) value, context.sampleRate);
            }
    };
    return parameter;
}

ParameterDefinition unit(ParameterDefinition parameter, const char* unitName) {
    const auto identity = [](double value) { return value; };
    return physical(std::move(parameter), "identity", unitName, identity, identity);
}

ParameterDefinition impulseLength() {
    auto result = number(
            "size", "Size", 0.5f, 0.f, 1.f,
            dsp | preview | presentation);
    result.normalizer = [](const String& value) {
        const int length = CycleDsp::irImpulseLength(value.getDoubleValue());
        return String(CycleDsp::irImpulseLengthValue(length), 9);
    };
    result.defaultValue = result.normalized(result.defaultValue);
    return physical(std::move(result), "irImpulseLength", "samples",
            CycleDsp::irImpulseLength, CycleDsp::irImpulseLengthValue);
}

ParameterDefinition choice(
        String id,
        String label,
        String defaultValue,
        std::initializer_list<const char*> choices,
        ParameterImpact impacts) {
    StringArray values;
    for (const auto* value : choices) {
        values.add(value);
    }
    return {
            std::move(id),
            std::move(label),
            ParameterType::Choice,
            std::move(defaultValue),
            { {}, {}, std::move(values) },
            impacts
    };
}

NodeDefinition definition(
        String typeId,
        NodeKind kind,
        String displayName,
        String subtitle,
        String prefix,
        std::vector<Port> inputs,
        std::vector<Port> outputs,
        std::vector<ParameterDefinition> parameters = {},
        bool allowsDynamicParameters = false) {
    return {
            std::move(typeId),
            1,
            kind,
            std::move(displayName),
            std::move(subtitle),
            {},
            std::move(prefix),
            std::move(inputs),
            std::move(outputs),
            std::move(parameters),
            nullptr,
            allowsDynamicParameters
    };
}

class DefinitionBuilder {
public:
    explicit DefinitionBuilder(NodeDefinition definitionToBuild) : value(std::move(definitionToBuild)) {}

    DefinitionBuilder& runtime(
            AudioModuleRole audioRole,
            PreviewModuleRole previewRole,
            String cycle1Reference = {}) {
        value.audioRole = audioRole;
        value.previewRole = previewRole;
        value.previewContract = previewRole == PreviewModuleRole::None
                ? PreviewContract::None
                : (previewRole == PreviewModuleRole::MeshSurface
                        ? PreviewContract::AuthoritativeModel
                        : (previewRole == PreviewModuleRole::SignalSpy
                                ? PreviewContract::RuntimeTap
                                : PreviewContract::Qualitative));
        value.executable = audioRole != AudioModuleRole::None;
        value.previewable = previewRole != PreviewModuleRole::None;
        value.cycle1Reference = std::move(cycle1Reference);
        return *this;
    }

    DefinitionBuilder& model(std::shared_ptr<const NodeModelCodec> codec) {
        value.modelCodec = std::move(codec);
        return *this;
    }

    DefinitionBuilder& help(String text) {
        value.helpText = std::move(text);
        return *this;
    }

    DefinitionBuilder& execution(NodeExecutionTrait trait) {
        value.executionTrait = trait;
        return *this;
    }

    DefinitionBuilder& globalProcessing() {
        value.processingScope = AudioProcessingScope::Global;
        value.processingCapability = AudioProcessingCapability::GlobalOnly;
        return *this;
    }

    DefinitionBuilder& selectableProcessing() {
        value.processingCapability = AudioProcessingCapability::Selectable;
        return *this;
    }

    DefinitionBuilder& domainNeutralProcessing() {
        value.processingCapability = AudioProcessingCapability::DomainNeutral;
        return *this;
    }

    DefinitionBuilder& requiredSingleton() {
        value.requiredSingleton = true;
        value.removable = false;
        return *this;
    }

    DefinitionBuilder& disablePreview() {
        value.previewable = false;
        return *this;
    }

    DefinitionBuilder& presentation(
            NodeNaturalSize minimumPreviewSize,
            NodeNaturalSize fixedNaturalSize = {}) {
        value.minimumPreviewSize = minimumPreviewSize;
        value.fixedNaturalSize = fixedNaturalSize;
        return *this;
    }

    NodeDefinition finish() { return std::move(value); }

private:
    NodeDefinition value;
};

DefinitionBuilder buildDefinition(NodeDefinition value) {
    return DefinitionBuilder(std::move(value));
}

bool isBooleanText(const String& value) {
    const String normalized = value.trim().toLowerCase();
    return normalized == "0" || normalized == "1"
            || normalized == "false" || normalized == "true"
            || normalized == "off" || normalized == "on"
            || normalized == "no" || normalized == "yes";
}

}

ParameterImpact operator|(ParameterImpact left, ParameterImpact right) {
    return (ParameterImpact) ((uint32_t) left | (uint32_t) right);
}

bool hasImpact(ParameterImpact impacts, ParameterImpact impact) {
    return ((uint32_t) impacts & (uint32_t) impact) != 0;
}

bool ParameterMappingContext::isValid() const {
    return std::isfinite(sampleRate) && sampleRate > 0.0 && beatsPerMeasure > 0;
}

NodeModelStatePtr NodeModelCodec::readAuthoringJSON(const var&, String& error) const {
    error = "This model codec does not support authored replacements";
    return nullptr;
}

bool ParameterDefinition::acceptsAuthoringValue(const String& value) const {
    if (type == ParameterType::Integer || type == ParameterType::Float) {
        const String trimmed = value.trim();
        if (!trimmed.containsOnly("0123456789+-.eE")) {
            return false;
        }
        const char* start = trimmed.toRawUTF8();
        char* end = nullptr;
        const double parsed = std::strtod(start, &end);
        if (start == end || *end != '\0' || !std::isfinite(parsed)
                || (type == ParameterType::Integer
                        && (std::floor(parsed) != parsed || parsed != trimmed.getIntValue()))) {
            return false;
        }
    }
    return accepts(value);
}

bool ParameterDefinition::accepts(const String& value) const {
    if (type == ParameterType::Boolean) {
        return isBooleanText(value);
    }

    if (type == ParameterType::Choice) {
        return constraint.choices.contains(value);
    }

    if (type == ParameterType::Integer || type == ParameterType::Float) {
        const double parsed = value.getDoubleValue();
        if (!std::isfinite(parsed)) {
            return false;
        }
        if (constraint.minimum.has_value() && parsed < *constraint.minimum) {
            return false;
        }
        if (constraint.maximum.has_value() && parsed > *constraint.maximum) {
            return false;
        }
    }

    return true;
}

String ParameterDefinition::normalized(const String& value) const {
    if (normalizer) {
        return normalizer(value);
    }
    if (type == ParameterType::Boolean) {
        const String normalizedValue = value.trim().toLowerCase();
        return normalizedValue == "1" || normalizedValue == "true"
                || normalizedValue == "on" || normalizedValue == "yes"
                ? "1"
                : "0";
    }

    if (type == ParameterType::Integer) {
        return String(value.getIntValue());
    }

    return value;
}

const NodeDefinitionRegistry& NodeDefinitionRegistry::instance() {
    static const NodeDefinitionRegistry registry;
    return registry;
}

NodeDefinitionRegistry::NodeDefinitionRegistry() {
    nodeDefinitions = {
            buildDefinition(definition("genericProcessor", NodeKind::GenericProcessor, "Processor", "generic", "processor",
                    { input("in", "In", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("out", "Out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {}, true))
                    .help("Processes the incoming signal.")
                    .domainNeutralProcessing()
                    .runtime(AudioModuleRole::GenericProcessor, PreviewModuleRole::Generic)
                    .finish(),
            buildDefinition(definition("voiceContext", NodeKind::VoiceContext, "Voice Context", "waveform start", "voice", {
                    input("modulation", "Modulation", PortDomain::VoiceControlSignal,
                            ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                            ConnectionKind::ConfigurationAttachment, AttachmentType::ModulationTriple),
                    input("unison", "Unison", PortDomain::VoiceControlSignal,
                            ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                            ConnectionKind::ConfigurationAttachment, AttachmentType::Unison),
                    input("pitch", "Pitch", PortDomain::PitchSignal),
                    input("scratch", "Scratch", PortDomain::EnvelopeSignal,
                            ChannelLayout::Mono, PortPurpose::ScratchAttachment)
                    },
                    { output("context", "Context", PortDomain::DomainContext) }, {
                            integer("octave", "Octave", 0, -2, 2, dsp | presentation),
                            physical(number("voiceLength", "Voice Length",
                                    CycleDsp::voiceLengthUnitValue(1.0), 0.f, 1.f,
                                    dsp | preview | presentation),
                                    "voiceLengthSeconds", "seconds",
                                    CycleDsp::voiceLengthSeconds, CycleDsp::voiceLengthUnitValue),
                            unit(number("pitch", "Pitch", 0.f, -48.f, 48.f, dsp | presentation), "semitones"),
                            choice("noteMode", "Note Mode", "polyphonic",
                                    { "polyphonic", "legato" }, graph | dsp | reset | presentation),
                            boolean("portamento", "Portamento", false, graph | dsp | presentation),
                            unit(number("portamentoSeconds", "Glide Time", 0.06f, 0.f, 0.5f,
                                    graph | dsp | presentation), "seconds"),
                            choice("envelopeModulation", "Envelope Modulation", "latched",
                                    { "latched", "live" }, graph | dsp | reset | presentation),
                            boolean("pitchIndependentSpectralControl",
                                    "Pitch-independent spectral control", false,
                                    dsp | reset | presentation),
                            choice("oversampling", "Oversampling", "1x",
                                    { "1x", "2x", "4x", "8x" },
                                    dsp | reset | presentation),
                            choice("controlInterval", "Control Interval", "16",
                                    { "16", "64", "256", "1024" },
                                    dsp | reset | presentation),
                            choice("frameInterpolation", "Frame Interpolation", "raisedCosine",
                                    { "raisedCosine", "catmullRom", "cubicBSpline" },
                                    dsp | reset | presentation)
                    }))
                    .help("Sets pitch, timing, and voice behaviour before synthesis.")
                    .execution(NodeExecutionTrait::ConfigurationOnly)
                    .runtime(AudioModuleRole::VoiceContext, PreviewModuleRole::VoiceContext)
                    .disablePreview()
                    .presentation({}, { 280.f, 182.f })
                    .finish(),
            buildDefinition(definition(
                    "scratchDefaultOverride",
                    NodeKind::ScratchDefaultOverride,
                    "Ignore Scratch",
                    "scratch override",
                    "voiceTime",
                    {},
                    { output(
                            "scratch",
                            "Ignore Scratch",
                            PortDomain::EnvelopeSignal,
                            ChannelLayout::Mono,
                            PortSide::Right,
                            ConnectionKind::ProcessingAttachment,
                            AttachmentType::ScratchEnvelope) }))
                    .help("Blocks the Voice Context's default scratch envelope for the connected Trimesh.")
                    .execution(NodeExecutionTrait::ConfigurationOnly)
                    .disablePreview()
                    .presentation({}, { 174.f, 76.f })
                    .finish(),
            buildDefinition(definition("modulationSource", NodeKind::ModulationSource, "Modulation", "performance control", "mod", {},
                    { output("value", "Value", PortDomain::ControlSignal) }, {
                            choice("source", "Source", "modWheel", {
                                    "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, dsp | preview | presentation),
                            integer("controller", "Controller", 1, 0, 127, dsp | preview | presentation),
                            number("constant", "Constant", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                            { "displayName", "Display Name", ParameterType::Text, {}, {}, presentation, true,
                                    [](const String& text) { return text.replaceCharacters("\r\n\t", "   ").trim(); } }
                    }))
                    .help("Uses performance or MIDI data to control another parameter.")
                    .runtime(AudioModuleRole::ModulationSource, PreviewModuleRole::ModulationSource)
                    .presentation({}, { 250.f, 48.f })
                    .finish(),
            buildDefinition(definition("modulationTriple", NodeKind::ModulationTriple, "Modulation Triple", "three-axis control", "modTriple", {},
                    { output("yellow", "Yellow", PortDomain::ControlSignal),
                      output("red", "Red", PortDomain::ControlSignal),
                      output("blue", "Blue", PortDomain::ControlSignal),
                      output("modulation", "Modulation", PortDomain::VoiceControlSignal,
                              ChannelLayout::Mono, PortSide::Right,
                              ConnectionKind::ConfigurationAttachment, AttachmentType::ModulationTriple) }, {
                            choice("yellowSource", "Yellow Source", "voiceTime", {
                                    "unmapped", "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, graph | dsp | presentation),
                            integer("yellowController", "Yellow Controller", 1, 0, 127, graph | dsp | presentation),
                            number("yellowConstant", "Yellow Constant", 0.5f, 0.f, 1.f, graph | dsp | presentation),
                            choice("redSource", "Red Source", "keyScale", {
                                    "unmapped", "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, graph | dsp | presentation),
                            integer("redController", "Red Controller", 1, 0, 127, graph | dsp | presentation),
                            number("redConstant", "Red Constant", 0.5f, 0.f, 1.f, graph | dsp | presentation),
                            choice("blueSource", "Blue Source", "modWheel", {
                                    "unmapped", "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, graph | dsp | presentation),
                            integer("blueController", "Blue Controller", 1, 0, 127, graph | dsp | presentation),
                            number("blueConstant", "Blue Constant", 0.5f, 0.f, 1.f, graph | dsp | presentation),
                            choice("envelopeYellowSource", "Envelope Yellow Source", "unmapped", {
                                    "unmapped", "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, graph | dsp | presentation),
                            integer("envelopeYellowController", "Envelope Yellow Controller", 1, 0, 127, graph | dsp | presentation),
                            number("envelopeYellowConstant", "Envelope Yellow Constant", 0.5f, 0.f, 1.f, graph | dsp | presentation),
                            choice("envelopeRedSource", "Envelope Red Source", "keyScale", {
                                    "unmapped", "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, graph | dsp | presentation),
                            integer("envelopeRedController", "Envelope Red Controller", 1, 0, 127, graph | dsp | presentation),
                            number("envelopeRedConstant", "Envelope Red Constant", 0.5f, 0.f, 1.f, graph | dsp | presentation),
                            choice("envelopeBlueSource", "Envelope Blue Source", "modWheel", {
                                    "unmapped", "voiceTime", "velocity", "inverseVelocity", "keyScale",
                                    "modWheel", "channelPressure", "midiCC", "constant"
                            }, graph | dsp | presentation),
                            integer("envelopeBlueController", "Envelope Blue Controller", 1, 0, 127, graph | dsp | presentation),
                            number("envelopeBlueConstant", "Envelope Blue Constant", 0.5f, 0.f, 1.f, graph | dsp | presentation)
                    }))
                    .help("Maps three performance controls to the mesh axes.")
                    .runtime(AudioModuleRole::ModulationTriple, PreviewModuleRole::None)
                    .disablePreview()
                    .presentation({}, { 280.f, 126.f })
                    .finish(),
            buildDefinition(definition("waveSource", NodeKind::WaveSource, "Wave", "time source", "wave",
                    { input("context", "Context", PortDomain::DomainContext) },
                    { output("out", "Time", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            number("level", "Level", 1.f, 0.f, 1.f, dsp | preview),
                            number("amplitude", "Amplitude", 1.f, 0.f, 1.f, preview)
                    }))
                    .help("Generates a waveform for the current voice.")
                    .execution(NodeExecutionTrait::CycleGenerator)
                    .runtime(AudioModuleRole::WaveSource, PreviewModuleRole::Waveform)
                    .presentation({ 220.f, 90.f })
                    .finish(),
            buildDefinition(definition("imageSource", NodeKind::ImageSource, "Image", "raster source", "image",
                    { input("context", "Context", PortDomain::DomainContext) },
                    { output("out", "Out", PortDomain::ControlSignal, ChannelLayout::LinkedStereo) }, {
                            number("level", "Level", 1.f, 0.f, 1.f, dsp | preview)
                    }))
                    .help("Uses an image as a control source.")
                    .runtime(AudioModuleRole::ImageSource, PreviewModuleRole::Image)
                    .presentation({ 220.f, 90.f })
                    .finish(),
            buildDefinition(definition("trilinearMesh", NodeKind::TrilinearMesh, "Trilinear Mesh", "mesh operand", "mesh",
                    { input("context", "Context", PortDomain::DomainContext,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Bottom),
                      input("scratch", "Scratch", PortDomain::EnvelopeSignal, ChannelLayout::Mono, PortPurpose::ScratchAttachment),
                      input("yellow", "Yellow Morph", PortDomain::ControlSignal,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                              ConnectionKind::Signal, AttachmentType::None, DefaultModulationSlot::Yellow,
                              ControlTiming::Continuous),
                      input("red", "Red Morph", PortDomain::ControlSignal,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                              ConnectionKind::Signal, AttachmentType::None, DefaultModulationSlot::Red,
                              ControlTiming::Continuous),
                      input("blue", "Blue Morph", PortDomain::ControlSignal,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                              ConnectionKind::Signal, AttachmentType::None, DefaultModulationSlot::Blue,
                              ControlTiming::Continuous) },
                    { output("out", "Out", PortDomain::ControlSignal, ChannelLayout::LinkedStereo) }, {
                            integer("dimensionCount", "Curve morphing", 0, 0, 3, graph | dsp | preview | presentation),
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            physical(number("gain", "Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "outputGain", "linear gain",
                                    CycleDsp::outputGain, CycleDsp::outputGainUnitValue),
                            number("range", "Range", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                            choice("signalType", "Signal Type", "time",
                                    { "time", "spectralMagnitude", "spectralPhase" },
                                    graph | dsp | preview | presentation),
                            choice("magnitudeMode", "Magnitude Mode", "spectrum",
                                    { "spectrum", "filter" },
                                    dsp | preview | presentation),
                            choice("phaseMode", "Phase Mode", "absolute",
                                    { "absolute", "velocity" },
                                    dsp | preview | presentation),
                            choice("polarity", "Polarity", "unipolar",
                                    { "unipolar", "bipolar" },
                                    graph | dsp | preview | presentation),
                            timing(number("yellow", "Yellow", 0.f, 0.f, 1.f, dsp | preview | presentation),
                                    ControlTiming::Continuous),
                            timing(number("red", "Red", defaultTrimeshKeyPosition(), 0.f, 1.f, dsp | preview | presentation),
                                    ControlTiming::Continuous),
                            timing(number("blue", "Blue", 0.f, 0.f, 1.f, dsp | preview | presentation),
                                    ControlTiming::Continuous),
                            choice("primaryAxis", "Primary Axis", "yellow", { "yellow", "red", "blue" }, preview | presentation),
                            boolean("link.yellow", "Link Yellow", true, presentation),
                            boolean("link.red", "Link Red", true, presentation),
                            boolean("link.blue", "Link Blue", true, presentation)
                    }))
                    .help("Shapes a sound by moving through a morphable mesh.")
                    .model(std::make_shared<TrimeshNodeModelCodec>())
                    .execution(NodeExecutionTrait::CycleGenerator)
                    .runtime(AudioModuleRole::MeshSource, PreviewModuleRole::MeshSurface,
                            "cycle/src/Curve/Rasterization/Rasterizer/VoiceMeshRasterizer.cpp")
                    .presentation({ 260.f, 130.f }, { 286.f, 215.f })
                    .finish(),
            buildDefinition(definition("spectralLayer", NodeKind::SpectralLayer,
                    "Pan", "stereo placement", "pan",
                    { input("in", "Layer", PortDomain::ControlSignal, ChannelLayout::Mono) },
                    { output("out", "Stereo", PortDomain::ControlSignal, ChannelLayout::StereoPair) }, {
                            number("pan", "Pan", 0.5f, 0.f, 1.f, dsp | preview | presentation)
                    }))
                    .help("Places a signal in the stereo field.")
                    .execution(NodeExecutionTrait::CoordinateTransform)
                    .runtime(AudioModuleRole::SpectralLayer, PreviewModuleRole::None,
                            "cycle/src/Audio/Voices/SynthFilterVoice.cpp")
                    .presentation({}, { 80.f, 80.f })
                    .finish(),
            buildDefinition(definition("fft", NodeKind::Fft, String::fromUTF8("Time → Freq"), "cycle chunks", "fft",
                    { input("time", "Time", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("mag", "Mag", PortDomain::SpectralMagnitudeSignal, ChannelLayout::StereoPair),
                      output("phase", "Phase", PortDomain::SpectralPhaseSignal, ChannelLayout::StereoPair) }, {
                            integer("cycleFrames", "Cycle Frames", 2048, 1, 65536, dsp | reset),
                            choice("mode", "Mode", "cycle", { "cycle", "fixedWindow" }, graph | dsp | presentation)
                    }))
                    .help("Opens a waveform into magnitude and phase for spectral editing.")
                    .execution(NodeExecutionTrait::SpectralTransform)
                    .runtime(AudioModuleRole::Fft, PreviewModuleRole::None)
                    .presentation({}, { 144.f, 142.f })
                    .finish(),
            buildDefinition(definition("ifft", NodeKind::Ifft, String::fromUTF8("Freq → Time"), "cyclic overlap", "ifft",
                    { input("mag", "Mag", PortDomain::SpectralMagnitudeSignal, ChannelLayout::StereoPair),
                      input("phase", "Phase", PortDomain::SpectralPhaseSignal, ChannelLayout::StereoPair) },
                    { output("time", "Time", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            integer("cycleFrames", "Cycle Frames", 2048, 1, 65536, dsp | reset),
                            choice("mode", "Mode", "cyclic", { "cyclic", "acyclicCarry" }, graph | dsp | presentation)
                    }))
                    .help("Rebuilds a waveform from its magnitude and phase.")
                    .execution(NodeExecutionTrait::OscillatorMaterializer)
                    .runtime(AudioModuleRole::Ifft, PreviewModuleRole::None)
                    .presentation({}, { 144.f, 142.f })
                    .finish(),
            buildDefinition(definition("envelope", NodeKind::Envelope, "Envelope", "control curve", "env",
                    { input("red", "Red Morph", PortDomain::ControlSignal,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                              ConnectionKind::Signal, AttachmentType::None, DefaultModulationSlot::Red,
                              ControlTiming::NoteOnLatched),
                      input("blue", "Blue Morph", PortDomain::ControlSignal,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                              ConnectionKind::Signal, AttachmentType::None, DefaultModulationSlot::Blue,
                              ControlTiming::NoteOnLatched),
                      input("yellow", "Yellow Morph", PortDomain::ControlSignal,
                              ChannelLayout::Mono, PortPurpose::Signal, PortSide::Left,
                              ConnectionKind::Signal, AttachmentType::None, DefaultModulationSlot::Yellow,
                              ControlTiming::NoteOnLatched) },
                    { output("env", "Control", PortDomain::ControlSignal) }, {
                            integer("dimensionCount", "Curve morphing", 0, 0, 3, graph | dsp | preview | presentation),
                            timing(number("yellow", "Yellow", 0.f, 0.f, 1.f, dsp | preview | presentation),
                                    ControlTiming::NoteOnLatched),
                            boolean("enabled", "Enabled", true, dsp | preview | presentation),
                            choice("purpose", "Purpose", "control",
                                    { "control", "volume", "pitch", "scratch" },
                                    graph | dsp | preview | presentation),
                            boolean("logarithmic", "Logarithmic", false, dsp | preview | presentation),
                            boolean("declick", "Declick", false, dsp),
                            timing(number("red", "Red", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    ControlTiming::NoteOnLatched),
                            timing(number("blue", "Blue", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    ControlTiming::NoteOnLatched),
                            number("level", "Level", 1.f, 0.f, 1.f, dsp)
                    }))
                    .help("Draw a curve to control how the sound changes over time.")
                    .model(std::make_shared<CurveNodeDomainCodec>(NodeKind::Envelope))
                    .execution(NodeExecutionTrait::ControlProducer)
                    .runtime(AudioModuleRole::Envelope, PreviewModuleRole::Envelope,
                            "cycle/src/Inter/EnvelopeInter2D.cpp")
                    .presentation({ wideCompactPreviewWidth, 72.f }, { wideCompactPreviewWidth + 26.f, 222.f })
                    .finish(),
            buildDefinition(definition("add", NodeKind::Add, "Add", "combine", "add",
                    { input("left", "A", PortDomain::ControlSignal), input("right", "B", PortDomain::ControlSignal) },
                    { output("out", "Out", PortDomain::ControlSignal) }))
                    .help("Adds two signals together.")
                    .domainNeutralProcessing()
                    .execution(NodeExecutionTrait::CoordinateTransform)
                    .runtime(AudioModuleRole::Add, PreviewModuleRole::None)
                    .presentation({ 58.f, 44.f }, { 150.f, 118.f })
                    .finish(),
            buildDefinition(definition("multiply", NodeKind::Multiply, "Multiply", "operation", "multiply",
                    { input("left", "A", PortDomain::ControlSignal), input("right", "B", PortDomain::ControlSignal) },
                    { output("out", "Out", PortDomain::ControlSignal) }))
                    .help("Multiplies two signals to shape one with the other.")
                    .domainNeutralProcessing()
                    .execution(NodeExecutionTrait::CoordinateTransform)
                    .runtime(AudioModuleRole::Multiply, PreviewModuleRole::None)
                    .presentation({ 58.f, 44.f }, { 150.f, 118.f })
                    .finish(),
            buildDefinition(definition("impulseResponse", NodeKind::ImpulseResponse, "IR", "convolution", "ir",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            choice("processingScope", "Processing", "voice", { "voice", "global" }, graph | presentation),
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            impulseLength(),
                            physical(number("post", "Post", 0.5f, 0.f, 1.f, dsp | presentation),
                                    "irPostGainDecibels", "dB", CycleDsp::irPostGainDecibels,
                                    CycleDsp::irPostGainValueForDecibels),
                            impulseHighPass()
                    }))
                    .help("Applies the drawn impulse response to the sound.")
                    .model(std::make_shared<CurveNodeDomainCodec>(NodeKind::ImpulseResponse))
                    .selectableProcessing()
                    .runtime(AudioModuleRole::ImpulseResponse, PreviewModuleRole::ImpulseResponse,
                            "cycle/src/Audio/Effects/IrModeller.cpp")
                    .presentation({ 230.f, 92.f })
                    .finish(),
            buildDefinition(definition("waveshaper", NodeKind::Waveshaper, "Waveshaper", "transfer curve", "waveshaper",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            choice("processingScope", "Processing", "voice", { "voice", "global" }, graph | presentation),
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            physical(number("pre", "Pre", 0.5f, 0.f, 1.f, dsp | presentation),
                                    "waveshaperGainDecibels", "dB",
                                    CycleDsp::waveshaperGainDecibels, CycleDsp::waveshaperGainUnitValue),
                            physical(number("post", "Post", 0.5f, 0.f, 1.f, dsp | presentation),
                                    "waveshaperGainDecibels", "dB",
                                    CycleDsp::waveshaperGainDecibels, CycleDsp::waveshaperGainUnitValue),
                            choice("aaFactor", "AA Factor", "1", { "1", "2", "4", "8" }, dsp | reset | presentation)
                    }))
                    .help("Shapes the waveform with a custom transfer curve.")
                    .model(std::make_shared<CurveNodeDomainCodec>(NodeKind::Waveshaper))
                    .selectableProcessing()
                    .runtime(AudioModuleRole::Waveshaper, PreviewModuleRole::Waveshaper,
                            "cycle/src/Audio/Effects/WaveShaper.cpp")
                    .presentation({ 154.f, 174.f })
                    .finish(),
            buildDefinition(definition("unison", NodeKind::Unison, "Unison", "voice spread", "unison", {},
                    { output("unison", "Unison", PortDomain::VoiceControlSignal,
                            ChannelLayout::Mono, PortSide::Right,
                            ConnectionKind::ConfigurationAttachment, AttachmentType::Unison) }, {
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            choice("mode", "Mode", "group", { "group", "individual" },
                                    dsp | preview | presentation),
                            integer("order", "Voices", 1, 1, CycleDsp::maximumUnisonOrder,
                                    dsp | preview | presentation),
                            unit(number("width", "Detune", 35.f, 0.f,
                                    CycleDsp::maximumUnisonDetuneCents,
                                    dsp | preview | presentation), "cents"),
                            number("panSpread", "Pan Spread", 1.f, 0.f, 1.f,
                                    dsp | presentation),
                            number("phase", "Phase", 0.5f, 0.f, 1.f,
                                    dsp | preview | presentation),
                            number("jitter", "Jitter", 0.5f, 0.f, 1.f,
                                    dsp | preview | presentation)
                    }))
                    .help("Spreads copies of each voice across pitch and stereo space.")
                    .model(std::make_shared<UnisonNodeModelCodec>())
                    .execution(NodeExecutionTrait::ConfigurationOnly)
                    .runtime(AudioModuleRole::None, PreviewModuleRole::None,
                            "cycle/src/Audio/Effects/Unison.cpp")
                    .presentation({ wideCompactPreviewWidth, 43.f })
                    .finish(),
            buildDefinition(definition("reverb", NodeKind::Reverb, "Reverb", "space", "reverb",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            reverbSize(),
                            physical(number("damp", "Damp", 0.2f, 0.f, 1.f, dsp | presentation),
                                    "reverbDamping", "coefficient", CycleDsp::reverbDamping),
                            number("width", "Width", 1.f, 0.f, 1.f, dsp | presentation),
                            physical(number("wet", "Wet", 0.4f, 0.f, 1.f, dsp | presentation),
                                    "reverbWetLevel", "linear gain", CycleDsp::reverbWetLevel),
                            number("highPass", "High Pass", 0.05f, 0.f, 1.f, dsp | presentation)
                    }))
                    .help("Adds a sense of space and room around the sound.")
                    .globalProcessing()
                    .runtime(AudioModuleRole::Reverb, PreviewModuleRole::ReverbSpectrogram,
                            "cycle/src/Audio/Effects/Reverb.cpp")
                    .finish(),
            buildDefinition(definition("delay", NodeKind::Delay, "Delay", "echo", "delay",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            delayTime(),
                            number("feedback", "Feedback", 0.5f, 0.f, 1.f, dsp | presentation),
                            number("wet", "Wet", 0.5f, 0.f, 1.f, dsp | presentation),
                            number("spin", "Pan Amount", 0.5f, 0.f, 1.f, dsp | presentation),
                            physical(number("spinIters", "Pan Cycle", 0.f, 0.f, 1.f, dsp | presentation),
                                    "delaySpinIterations", "iterations",
                                    CycleDsp::delaySpinIterations, CycleDsp::delaySpinUnitValueForIterations)
                    }))
                    .help("Creates tempo-synced echoes that move across the stereo field.")
                    .globalProcessing()
                    .runtime(AudioModuleRole::Delay, PreviewModuleRole::None,
                            "cycle/src/Audio/Effects/Delay.cpp")
                    .finish(),
            buildDefinition(definition("compressor", NodeKind::Compressor, "Compressor", "dynamics", "compressor",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            number("threshold", "Threshold", -18.f, -60.f, 0.f, dsp | presentation),
                            number("ratio", "Ratio", 4.f, 1.f, 20.f, dsp | presentation),
                            number("attack", "Attack", 10.f, 0.1f, 100.f, dsp | presentation),
                            number("release", "Release", 150.f, 10.f, 1000.f, dsp | presentation),
                            number("makeup", "Makeup", 0.f, 0.f, 24.f, dsp | presentation)
                    }))
                    .help("Controls global dynamics with linked stereo detection. Place before Global Out.")
                    .globalProcessing()
                    .runtime(AudioModuleRole::Compressor, PreviewModuleRole::None)
                    .finish(),
            buildDefinition(definition("equalizer", NodeKind::Equalizer, "EQ", "five band", "eq",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            choice("processingScope", "Processing", "voice", { "voice", "global" }, graph | presentation),
                            boolean("enabled", "Enabled", true, dsp | presentation),
                            physical(number("band1Gain", "Band 1 Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerGainDecibels", "dB",
                                    CycleDsp::equalizerGainDecibels, CycleDsp::equalizerGainUnitValue),
                            physical(number("band2Gain", "Band 2 Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerGainDecibels", "dB",
                                    CycleDsp::equalizerGainDecibels, CycleDsp::equalizerGainUnitValue),
                            physical(number("band3Gain", "Band 3 Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerGainDecibels", "dB",
                                    CycleDsp::equalizerGainDecibels, CycleDsp::equalizerGainUnitValue),
                            physical(number("band4Gain", "Band 4 Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerGainDecibels", "dB",
                                    CycleDsp::equalizerGainDecibels, CycleDsp::equalizerGainUnitValue),
                            physical(number("band5Gain", "Band 5 Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerGainDecibels", "dB",
                                    CycleDsp::equalizerGainDecibels, CycleDsp::equalizerGainUnitValue),
                            physical(number("band1Frequency", "Band 1 Frequency", 0.0437075f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerFrequency", "Hz",
                                    CycleDsp::equalizerFrequency, CycleDsp::equalizerFrequencyUnitValue),
                            physical(number("band2Frequency", "Band 2 Frequency", 0.1468314f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerFrequency", "Hz",
                                    CycleDsp::equalizerFrequency, CycleDsp::equalizerFrequencyUnitValue),
                            physical(number("band3Frequency", "Band 3 Frequency", 0.3962904f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerFrequency", "Hz",
                                    CycleDsp::equalizerFrequency, CycleDsp::equalizerFrequencyUnitValue),
                            physical(number("band4Frequency", "Band 4 Frequency", 0.6619545f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerFrequency", "Hz",
                                    CycleDsp::equalizerFrequency, CycleDsp::equalizerFrequencyUnitValue),
                            physical(number("band5Frequency", "Band 5 Frequency", 0.8286473f, 0.f, 1.f, dsp | preview | presentation),
                                    "equalizerFrequency", "Hz",
                                    CycleDsp::equalizerFrequency, CycleDsp::equalizerFrequencyUnitValue)
                    }))
                    .help("Shapes the tone with five adjustable frequency bands.")
                    .selectableProcessing()
                    .runtime(AudioModuleRole::Equalizer, PreviewModuleRole::EqualizerResponse,
                            "cycle/src/Audio/Effects/Equalizer.cpp")
                    .presentation({ 230.f, 112.f })
                    .finish(),
            buildDefinition(definition("stereoSplit", NodeKind::StereoSplit, "Stereo Split", "L/R breakout", "split",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("left", "Left", PortDomain::TimeSignal, ChannelLayout::Left), output("right", "Right", PortDomain::TimeSignal, ChannelLayout::Right) }))
                    .help("Separates a stereo signal into left and right channels.")
                    .domainNeutralProcessing()
                    .runtime(AudioModuleRole::StereoSplit, PreviewModuleRole::None)
                    .finish(),
            buildDefinition(definition("stereoJoin", NodeKind::StereoJoin, "Stereo Join", "L/R combine", "join",
                    { input("left", "Left", PortDomain::TimeSignal, ChannelLayout::Left), input("right", "Right", PortDomain::TimeSignal, ChannelLayout::Right) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }))
                    .help("Combines left and right channels into a stereo signal.")
                    .domainNeutralProcessing()
                    .runtime(AudioModuleRole::StereoJoin, PreviewModuleRole::None)
                    .finish(),
            buildDefinition(definition("voiceOutput", NodeKind::VoiceOutput, "Voice Output", "voice mix", "voiceOut",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {}))
                    .help("Terminates each voice before the signals are mixed for global processing.")
                    .requiredSingleton()
                    .disablePreview()
                    .presentation({}, { 116.f, 116.f })
                    .finish(),
            buildDefinition(definition("globalInput", NodeKind::GlobalInput, "Global Input", "voice mix", "globalIn", {},
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }))
                    .help("Supplies the mixed stereo voice signal to global processing.")
                    .globalProcessing()
                    .requiredSingleton()
                    .runtime(AudioModuleRole::GlobalInput, PreviewModuleRole::None)
                    .disablePreview()
                    .presentation({}, { 116.f, 116.f })
                    .finish(),
            buildDefinition(definition("gain", NodeKind::Gain, "Gain", "level", "gain",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) },
                    { output("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {
                            physical(number("gain", "Gain", 0.5f, 0.f, 1.f, dsp | preview | presentation),
                                    "outputGain", "linear gain",
                                    CycleDsp::outputGain, CycleDsp::outputGainUnitValue)
                    }))
                    .help("Sets the signal level. Put Gain before wet effects to leave their tails audible.")
                    .globalProcessing()
                    .runtime(AudioModuleRole::Gain, PreviewModuleRole::OutputMeters)
                    .presentation({}, { 190.f, 194.f })
                    .finish(),
            buildDefinition(definition("globalOutput", NodeKind::GlobalOutput, "Global Out", "audio output", "globalOutput",
                    { input("time", "Time L/R", PortDomain::TimeSignal, ChannelLayout::LinkedStereo) }, {}))
                    .help("Sends the global signal to the audio device.")
                    .globalProcessing()
                    .requiredSingleton()
                    .disablePreview()
                    .runtime(AudioModuleRole::GlobalOutput, PreviewModuleRole::None)
                    .presentation({}, { 116.f, 116.f })
                    .finish()
    };
}

const NodeDefinition* NodeDefinitionRegistry::find(NodeKind kind) const {
    for (const auto& definitionToCheck : nodeDefinitions) {
        if (definitionToCheck.kind == kind) {
            return &definitionToCheck;
        }
    }
    return nullptr;
}
const NodeDefinition* NodeDefinitionRegistry::find(const String& typeId) const {
    if (typeId == "output") {
        return find(NodeKind::GlobalOutput);
    }

    for (const auto& definitionToCheck : nodeDefinitions) {
        if (definitionToCheck.typeId == typeId) {
            return &definitionToCheck;
        }
    }
    return nullptr;
}

const ParameterDefinition* NodeDefinitionRegistry::findParameter(
        NodeKind kind,
        const String& parameterId) const {
    const auto* definitionToSearch = find(kind);
    if (definitionToSearch == nullptr) {
        return nullptr;
    }
    for (const auto& parameter : definitionToSearch->parameters) {
        if (parameter.id == parameterId) {
            return &parameter;
        }
    }
    return nullptr;
}

String NodeDefinitionRegistry::typeIdFor(NodeKind kind) const {
    const auto* definitionToUse = find(kind);
    return definitionToUse != nullptr ? definitionToUse->typeId : "genericProcessor";
}

NodeKind NodeDefinitionRegistry::kindForTypeId(const String& typeId) const {
    const auto* definitionToUse = find(typeId);
    return definitionToUse != nullptr ? definitionToUse->kind : NodeKind::GenericProcessor;
}

void NodeDefinitionRegistry::normalize(Node& node) const {
    const auto* definitionToUse = find(node.kind);
    if (definitionToUse == nullptr) {
        return;
    }

    if (node.subtitle.isEmpty()) {
        node.subtitle = definitionToUse->subtitle;
    }
    if (node.kind == NodeKind::VoiceContext
            && node.bounds.getWidth() < definitionToUse->fixedNaturalSize.width) {
        node.bounds.setWidth(definitionToUse->fixedNaturalSize.width);
    }
    if ((node.kind == NodeKind::Fft || node.kind == NodeKind::Ifft)
            && node.bounds.getWidth() == 278.f) {
        node.bounds.setWidth(definitionToUse->fixedNaturalSize.width);
    }
    for (const auto& canonicalInput : definitionToUse->inputs) {
        auto existing = std::find_if(node.inputs.begin(), node.inputs.end(), [&](const auto& input) {
            return input.id == canonicalInput.id;
        });
        if (existing == node.inputs.end()) {
            node.inputs.push_back(canonicalInput);
        } else if (node.kind == NodeKind::TrilinearMesh && canonicalInput.id == "context") {
            existing->side = canonicalInput.side;
        } else if ((node.kind == NodeKind::Envelope || node.kind == NodeKind::TrilinearMesh)
                && (canonicalInput.id == "yellow" || canonicalInput.id == "red" || canonicalInput.id == "blue")) {
            existing->side = canonicalInput.side;
        }
    }
    if (node.outputs.empty() && !definitionToUse->outputs.empty()) {
        node.outputs = definitionToUse->outputs;
    }

    for (const auto& parameterDefinition : definitionToUse->parameters) {
        auto found = std::find_if(node.parameters.begin(), node.parameters.end(), [&](const auto& parameter) {
            return parameter.id == parameterDefinition.id;
        });
        if (found == node.parameters.end()) {
            node.parameters.push_back({
                    parameterDefinition.id,
                    parameterDefinition.label,
                    parameterDefinition.defaultValue
            });
            continue;
        }
        found->label = parameterDefinition.label;
        if (parameterDefinition.accepts(found->value)) {
            found->value = parameterDefinition.normalized(found->value);
        }
    }
    applyEnvelopePurpose(node);
}

}
