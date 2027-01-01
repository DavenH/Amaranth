#pragma once

#include "Midi/VoiceModulation.h"


#include "Graph/NodeGraph.h"
#include "Runtime/PreparedVector.h"
#include "Runtime/PlaybackCursor.h"
#include "Runtime/SignalBuffer.h"
#include "Runtime/SpectralMagnitudeTransfer.h"

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include <App/AppConstants.h>
#include <Array/ScopedAlloc.h>

namespace CycleDsp {
class SpectralStageCaptureSink;
}

namespace CycleV2 {

struct PublishedNodeConfiguration;

struct SignalBlock {
    SignalBuffer samples;
};

using AudioProcessBlock = SignalBlock;

enum class TraversalGridArity {
    Empty,
    Scalar,
    Vector,
    Matrix
};

enum class TraversalGridAxis {
    None,
    Index,
    Time,
    Phase,
    Frequency,
    Morph,
    ImageX,
    ImageY,
    Repeated
};

enum class TraversalGridLayout {
    ColumnsThenRows
};

enum class TraversalGridFrequencySampling {
    LinearBins,
    LogarithmicBins
};

struct TraversalGridAxisResolution {
    double origin {};
    double step { 1.0 };
    // Realtime payloads carry four axes but normally have no grid units.
    std::optional<String> unit;
};

struct TraversalGridMetadata {
    double releaseDuration {};
    double noteOffTime { 1. };
    TraversalGridArity arity { TraversalGridArity::Empty };
    TraversalGridLayout layout { TraversalGridLayout::ColumnsThenRows };
    TraversalGridAxis columnAxis { TraversalGridAxis::None };
    TraversalGridAxis rowAxis { TraversalGridAxis::None };
    TraversalGridFrequencySampling frequencySampling {
            TraversalGridFrequencySampling::LinearBins };
    int frequencyMidiNote { 48 };
    PortDomain valueDomain { PortDomain::ControlSignal };
    TraversalGridAxisResolution columnResolution;
    TraversalGridAxisResolution rowResolution;
};

struct SignalTraversalGrid {
    SignalBuffer values;
    TraversalGridMetadata metadata;
    size_t columns {};
    size_t rows {};

    bool isValid() const {
        return columns > 0 && rows > 0 && values.size() >= columns * rows;
    }
};

struct SignalPayload {
    PortDomain domain { PortDomain::ControlSignal };
    ChannelLayout channelLayout { ChannelLayout::Mono };
    SignalBlock block;
    SignalBlock secondaryBlock;
    SignalTraversalGrid traversalGrid;
    SignalTraversalGrid secondaryTraversalGrid;

    bool declaresStereoChannels() const {
        return channelLayout == ChannelLayout::LinkedStereo
                || channelLayout == ChannelLayout::StereoPair;
    }

    bool isStereo() const {
        return channelLayout == ChannelLayout::StereoPair
                || (channelLayout == ChannelLayout::LinkedStereo
                        && (!secondaryBlock.samples.empty()
                                || secondaryTraversalGrid.isValid()));
    }
};

struct AudioOutputPort {
    String portId;
    PortDomain domain {};
    ChannelLayout channelLayout { ChannelLayout::Mono };
};

struct AudioProcessAttachment {
    String sourceNodeId;
    String sourcePortId;
    String destPortId;
    PortDomain domain {};
    SignalPayload* payload {};
};

struct AudioProcessTiming {
    double sampleRate { 44100.0 };
    double bpm { 120.0 };
    int beatsPerMeasure { 4 };
};

enum class NoteLifecycleType {
    NoteOn,
    NoteOff,
    Reset
};

struct NoteLifecycleEvent {
    NoteLifecycleType type { NoteLifecycleType::NoteOn };
    size_t sampleOffset {};
    int voiceIndex {};
};

enum class ControlEventKind {
    Controller,
    Utility,
    ChannelPressure
};

struct TimedControlEvent {
    ControlEventKind kind { ControlEventKind::Controller };
    size_t sampleOffset {};
    int controller {};
    float value {};
};

struct TimedNoteRetarget {
    size_t sampleOffset {};
    int noteNumber {};
};

struct AudioVoiceControls {
    int noteNumber { 60 };
    int keyScaleNote { -1 };
    int lowestNote { Constants::LowestMidiNote };
    int highestNote { Constants::HighestMidiNote };
    float velocity { 1.f };
    float normalizedVoiceTime {};
    double normalizedVoiceTimeIncrement {};
    double normalizedVolumeEnvelopeTimeIncrement {};
    float channelPressure {};
    std::array<float, 128> controllers {};
    const std::array<float, 128>* controllerSnapshot {};
    const std::array<float, Amaranth::VoiceModulation::slots>* utilityOffsets {};

    float controllerValue(int controller) const {
        const auto& values = controllerSnapshot == nullptr
                ? controllers
                : *controllerSnapshot;
        return values[(size_t) jlimit(0, 127, controller)];
    }
};

struct AudioVoiceContext {
    PlaybackCursorCapture* playbackCursor {};
    int voiceIndex {};
    int oscillatorNoteNumber { -1 };
    Buffer<float> oscillatorPitchOffsets;
    std::vector<TimedNoteRetarget> noteRetargets;
    std::vector<NoteLifecycleEvent> events;
    AudioVoiceControls controls;
    std::vector<TimedControlEvent> controlEvents;
    uint32_t lifecycleSeed {};
    int64_t deterministicRandomSeed {};
    bool hasLifecycleSeed {};
    bool hasDeterministicRandomSeed {};
    CycleDsp::SpectralStageCaptureSink* spectralStageCapture {};
};

struct AudioProcessWorkArena {
    size_t frameCapacity {};
    size_t gridValueCapacity {};
    size_t inputCapacity {};
    size_t outputCapacity {};

    void prepare(
            size_t frames,
            size_t maxInputs,
            size_t maxOutputs,
            size_t maxGridValues) {
        frameCapacity = frames;
        inputCapacity = maxInputs;
        outputCapacity = maxOutputs;
        gridValueCapacity = maxGridValues;
    }

    bool preparePayloadStorage(size_t payloadCount) {
        constexpr size_t maximumAllocation = (size_t) std::numeric_limits<int>::max();
        if (payloadCount > maximumAllocation / 2) {
            return false;
        }

        const size_t channelCount = payloadCount * 2;
        if ((frameCapacity != 0 && channelCount > maximumAllocation / frameCapacity)
                || (gridValueCapacity != 0
                        && channelCount > maximumAllocation / gridValueCapacity)) {
            return false;
        }

        const size_t blockValues = channelCount * frameCapacity;
        const size_t gridValues = channelCount * gridValueCapacity;

        blockMemory.resize((int) blockValues);
        gridMemory.resize((int) gridValues);
        blockMemory.resetPlacement();
        gridMemory.resetPlacement();
        return true;
    }

    void bind(SignalPayload& payload) {
        payload.block.samples.bind(blockMemory.place((int) frameCapacity));
        payload.secondaryBlock.samples.bind(blockMemory.place((int) frameCapacity));
        payload.traversalGrid.values.bind(gridMemory.place((int) gridValueCapacity));
        payload.secondaryTraversalGrid.values.bind(gridMemory.place((int) gridValueCapacity));
    }

    void reserve(SignalPayload& payload) const {
        payload.block.samples.reserve(frameCapacity);
        payload.traversalGrid.values.reserve(gridValueCapacity);
        if (payload.declaresStereoChannels()) {
            payload.secondaryBlock.samples.reserve(frameCapacity);
            payload.secondaryTraversalGrid.values.reserve(gridValueCapacity);
        }
    }

    void reserve(SignalTraversalGrid& grid) const {
        grid.values.reserve(gridValueCapacity);
    }

    void reserve(std::vector<SignalPayload>& payloads) const {
        payloads.reserve(outputCapacity);
    }

    ScopedAlloc<float> blockMemory;
    ScopedAlloc<float> gridMemory;
};

struct AudioProcessContext {
    uint64_t nodeKey {};
    size_t frameCount {};
    bool liveEnvelopeMorph {};
    size_t traversalColumnCount {};
    double traversalDurationSeconds {};
    double previewReleaseDuration { -1. };
    double previewNoteOffTime { 1. };
    AudioProcessTiming timing;
    const AudioVoiceContext* voiceView {};
    AudioVoiceContext voice;
    AudioProcessWorkArena* workArena {};
    const PublishedNodeConfiguration* configuration {};
    bool captureTraversalGrid { true };
    const std::vector<NodeParameter>* parameterView {};
    std::vector<NodeParameter> parameters;
    PreparedVector<SignalPayload*> inputViews;
    PreparedVector<SpectralMagnitudeTransfer> magnitudeTransfers;
    PreparedVector<SignalPayload> inputs;
    PreparedVector<AudioProcessAttachment> attachments;
    PreparedVector<AudioOutputPort> outputPorts;
    PreparedVector<SignalPayload*> outputViews;
    PreparedVector<SignalPayload> outputs;
};

}
