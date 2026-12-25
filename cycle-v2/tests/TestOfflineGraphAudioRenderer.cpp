#include <algorithm>
#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Array/Buffer.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Util/LogRegionMapping.h>

#include "App/Automation/OfflineAudioCaptureAutomation.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphSerializer.h"
#include "Runtime/OfflineGraphAudioRenderer.h"
#include "TrimeshAuthoringTestSupport.h"

using namespace CycleV2;
using namespace juce;

namespace {

GraphExecutionPlan spectralReferencePlan() {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("spectral-reference.cyclegraph");
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            preset.loadFileAsString());
    REQUIRE(loaded.succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    return compiled.plan;
#else
    return {};
#endif
}

GraphExecutionPlan subbassParityPlan() {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("subbass-parity.cyclegraph");
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            preset.loadFileAsString());
    String issueMessages;
    for (const auto& issue : loaded.issues) {
        issueMessages += issue.message + "\n";
    }
    INFO(issueMessages);
    REQUIRE(loaded.succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    return compiled.plan;
#else
    return {};
#endif
}

GraphExecutionPlan filterSawPlan() {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("filter-saw.cyclegraph");
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            preset.loadFileAsString());
    REQUIRE(loaded.succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    return compiled.plan;
#else
    return {};
#endif
}

GraphExecutionPlan flutePlan() {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("flute.cyclegraph");
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            preset.loadFileAsString());
    REQUIRE(loaded.succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    return compiled.plan;
#else
    return {};
#endif
}

GraphExecutionPlan sitarPlan() {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content")
            .getChildFile("presets")
            .getChildFile("sitar.cyclegraph");
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            preset.loadFileAsString());
    REQUIRE(loaded.succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    return compiled.plan;
#else
    return {};
#endif
}

OfflineGraphAudioRequest renderRequest(int blockSize, int midiNote = 72) {
    OfflineGraphAudioRequest request;
    request.sampleRate = 48000.0;
    request.blockSize = blockSize;
    request.channelCount = 2;
    request.sampleCount = 4096;
    request.events = {
            { 37, MidiMessage::noteOn(1, midiNote, (uint8) 96) },
            { 3073, MidiMessage::noteOff(1, midiNote) }
    };
    return request;
}

}

TEST_CASE("Offline graph renderer follows the realtime MIDI path across blocks",
        "[cycle-v2][runtime][offline-audio][spectral]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = spectralReferencePlan();
    const auto regular = OfflineGraphAudioRenderer::render(
            plan,
            7,
            renderRequest(256));
    const auto partitioned = OfflineGraphAudioRenderer::render(
            plan,
            7,
            renderRequest(173));

    REQUIRE(regular.succeeded);
    REQUIRE(partitioned.succeeded);
    REQUIRE(regular.channels[0].size() == 4096);
    REQUIRE(regular.channels[1].size() == 4096);
    REQUIRE(std::all_of(
            regular.channels[0].begin(),
            regular.channels[0].begin() + 37,
            [](float sample) {
                return sample == 0.f;
            }));
    REQUIRE(Buffer<float>(
            const_cast<float*>(regular.channels[0].data()),
            (int) regular.channels[0].size()).normL2() > 0.01f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(regular.channels[0].data()),
            (int) regular.channels[0].size()).normDiffL2({
                    const_cast<float*>(partitioned.channels[0].data()),
                    (int) partitioned.channels[0].size()
            }) < 1.0e-6f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(regular.channels[1].data()),
            (int) regular.channels[1].size()).normDiffL2({
                    const_cast<float*>(partitioned.channels[1].data()),
                    (int) partitioned.channels[1].size()
            }) < 1.0e-6f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Offline guide seed controls chained oscillator noise deterministically",
        "[cycle-v2][runtime][offline-audio][guide-noise][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    auto firstRequest = renderRequest(256, 60);
    firstRequest.randomSeed = 1129927500;
    firstRequest.hasRandomSeed = true;
    auto repeatedRequest = firstRequest;
    auto differentRequest = firstRequest;
    differentRequest.randomSeed += 1;

    const auto plan = flutePlan();
    const auto first = OfflineGraphAudioRenderer::render(plan, 8, firstRequest);
    const auto repeated = OfflineGraphAudioRenderer::render(plan, 8, repeatedRequest);
    const auto different = OfflineGraphAudioRenderer::render(plan, 8, differentRequest);

    REQUIRE(first.succeeded);
    REQUIRE(repeated.succeeded);
    REQUIRE(different.succeeded);
    REQUIRE(first.channels == repeated.channels);
    REQUIRE(first.channels != different.channels);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Offline guide seed controls spectral oscillator noise deterministically",
        "[cycle-v2][runtime][offline-audio][guide-noise][spectral][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    auto firstRequest = renderRequest(256, 60);
    firstRequest.randomSeed = 1129927500;
    firstRequest.hasRandomSeed = true;
    auto repeatedRequest = firstRequest;
    auto differentRequest = firstRequest;
    differentRequest.randomSeed += 1;

    const auto plan = sitarPlan();
    const auto first = OfflineGraphAudioRenderer::render(plan, 8, firstRequest);
    const auto repeated = OfflineGraphAudioRenderer::render(plan, 8, repeatedRequest);
    const auto different = OfflineGraphAudioRenderer::render(plan, 8, differentRequest);

    REQUIRE(first.succeeded);
    REQUIRE(repeated.succeeded);
    REQUIRE(different.succeeded);
    REQUIRE(first.channels == repeated.channels);
    REQUIRE(first.channels != different.channels);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Offline graph renderer applies the requested output gain",
        "[cycle-v2][runtime][offline-audio][output-gain]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    auto fullGainRequest = renderRequest(256);
    fullGainRequest.outputGain = 0.125f;
    auto halfGainRequest = fullGainRequest;
    halfGainRequest.outputGain = 0.0625f;

    const auto plan = spectralReferencePlan();
    const auto fullGain = OfflineGraphAudioRenderer::render(
            plan,
            7,
            fullGainRequest);
    const auto halfGain = OfflineGraphAudioRenderer::render(
            plan,
            7,
            halfGainRequest);

    REQUIRE(fullGain.succeeded);
    REQUIRE(halfGain.succeeded);
    std::vector<float> expected = fullGain.channels[0];
    Buffer<float>(expected.data(), (int) expected.size()).mul(0.5f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(halfGain.channels[0].data()),
            (int) halfGain.channels[0].size()).normDiffL2({
                    expected.data(),
                    (int) expected.size()
            }) < 1.0e-7f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Legacy-rate offline rendering is deterministic and distinct from native rate",
        "[cycle-v2][runtime][offline-audio][internal-rate][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    auto legacyRequest = renderRequest(256, 48);
    legacyRequest.ratePolicy = OfflineGraphAudioRatePolicy::LegacyInternal44100;
    auto nativeRequest = legacyRequest;
    nativeRequest.ratePolicy = OfflineGraphAudioRatePolicy::Native;

    const auto plan = filterSawPlan();
    const auto legacy = OfflineGraphAudioRenderer::render(
            plan,
            12,
            legacyRequest);
    const auto repeated = OfflineGraphAudioRenderer::render(
            plan,
            12,
            legacyRequest);
    const auto native = OfflineGraphAudioRenderer::render(
            plan,
            12,
            nativeRequest);

    REQUIRE(legacy.succeeded);
    REQUIRE(repeated.succeeded);
    REQUIRE(native.succeeded);
    REQUIRE(Buffer<float>(
            const_cast<float*>(legacy.channels[0].data()),
            (int) legacy.channels[0].size()).normDiffL2({
                    const_cast<float*>(repeated.channels[0].data()),
                    (int) repeated.channels[0].size()
            }) < 1.0e-6f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(legacy.channels[0].data()),
            (int) legacy.channels[0].size()).normDiffL2({
                    const_cast<float*>(native.channels[0].data()),
                    (int) native.channels[0].size()
            }) > 0.01f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Offline spectral capture records equivalent harmonic boundaries",
        "[cycle-v2][runtime][offline-audio][spectral][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    CycleDsp::SpectralStageCaptureRecorder recorder;
    REQUIRE(recorder.prepare(4096, 32));
    auto request = renderRequest(256, 48);
    request.sampleCount = 12000;
    request.events = {
            { 0, MidiMessage::noteOn(1, 48, (uint8) 96) },
            { 11999, MidiMessage::noteOff(1, 48) }
    };
    request.voiceDurationSeconds = 0.47689543975042176f;
    request.controlNoteOffset = 12;
    request.ratePolicy = OfflineGraphAudioRatePolicy::LegacyInternal44100;
    request.spectralStageCapture = &recorder;
    const auto plan = filterSawPlan();
    const auto magnitudeStep = std::find_if(
            plan.steps.begin(),
            plan.steps.end(),
            [](const GraphExecutionStep& step) {
                return step.nodeId == "magnitudeLayer1";
            });
    REQUIRE(magnitudeStep != plan.steps.end());
    REQUIRE(std::count_if(
            magnitudeStep->inputs.begin(),
            magnitudeStep->inputs.end(),
            [](const GraphStepInput& input) {
                return input.destPortId == "yellow"
                        || input.destPortId == "red"
                        || input.destPortId == "blue";
            }) == 3);
    REQUIRE(std::all_of(
            magnitudeStep->inputs.begin(),
            magnitudeStep->inputs.end(),
            [](const GraphStepInput& input) {
                return input.destPortId == "context"
                        || input.sourceBufferIndex >= 0;
            }));

    const auto result = OfflineGraphAudioRenderer::render(
            plan,
            12,
            request);

    REQUIRE(result.succeeded);
    const auto* timeRaster = recorder.record(
            CycleDsp::SpectralStage::TimeRaster,
            0);
    const auto* time = recorder.record(
            CycleDsp::SpectralStage::TimeFrame,
            0);
    const auto* forward = recorder.record(
            CycleDsp::SpectralStage::ForwardFft,
            0);
    const auto* magnitudeRaster = recorder.record(
            CycleDsp::SpectralStage::MagnitudeRaster,
            0);
    const auto* magnitudeOperand = recorder.record(
            CycleDsp::SpectralStage::MagnitudeOperand,
            0);
    const auto* postLayer = recorder.record(
            CycleDsp::SpectralStage::PostLayerSpectrum,
            0);
    const auto* reconstructed = recorder.record(
            CycleDsp::SpectralStage::ReconstructedFrame,
            0);
    const auto* pitchClocked = recorder.record(
            CycleDsp::SpectralStage::PitchClockedCycle,
            0);
    REQUIRE(time != nullptr);
    REQUIRE(timeRaster != nullptr);
    REQUIRE(timeRaster->secondary.size() == 3);
    REQUIRE(timeRaster->secondary[0] == Catch::Approx(0.7148094f));
    REQUIRE(timeRaster->secondary[1] == Catch::Approx(40.f / 107.f));
    REQUIRE(forward != nullptr);
    REQUIRE(magnitudeRaster != nullptr);
    REQUIRE(magnitudeOperand != nullptr);
    REQUIRE(postLayer != nullptr);
    REQUIRE(reconstructed != nullptr);
    REQUIRE(pitchClocked != nullptr);
    REQUIRE(time->primary.size() == reconstructed->primary.size());
    REQUIRE(forward->primary.size()
            == LogRegionMapping(
                    48 + LogRegionMapping::legacyMidiNoteBias).regionSize());
    REQUIRE(forward->secondary.size() == forward->primary.size());
    REQUIRE(magnitudeRaster->primary.size() == forward->primary.size());
    REQUIRE(magnitudeRaster->secondary.size() == 3);
    REQUIRE(magnitudeRaster->secondary[1]
            == Catch::Approx(40.f / 107.f));
    REQUIRE(magnitudeRaster->secondary[2]
            == Catch::Approx(1.f - 96.f / 127.f));
    REQUIRE(magnitudeOperand->primary.size() == forward->primary.size());
    REQUIRE(postLayer->primary.size() == forward->primary.size());
    REQUIRE(postLayer->secondary.size() == forward->secondary.size());
    REQUIRE(time->frontier == forward->frontier);
    REQUIRE(forward->frontier == magnitudeRaster->frontier);
    REQUIRE(magnitudeRaster->frontier == magnitudeOperand->frontier);
    REQUIRE(magnitudeOperand->frontier == postLayer->frontier);
    REQUIRE(postLayer->frontier == reconstructed->frontier);
    REQUIRE_FALSE(pitchClocked->primary.empty());
    REQUIRE(pitchClocked->frontier < reconstructed->frontier);
    REQUIRE(reconstructed->frontier - pitchClocked->frontier
            == pitchClocked->primary.size());
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Offline graph renderer rejects invalid render contracts",
        "[cycle-v2][runtime][offline-audio]") {
    OfflineGraphAudioRequest request;
    request.sampleCount = 64;
    request.channelCount = 3;

    const auto result = OfflineGraphAudioRenderer::render({}, 1, request);

    REQUIRE_FALSE(result.succeeded);
    REQUIRE(result.error == "Channel count must be one or two");
}

TEST_CASE("Compiled Voice Context octave reaches the oscillator region",
        "[cycle-v2][runtime][offline-audio][voice-context]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    auto shiftedPlan = spectralReferencePlan();
    REQUIRE(shiftedPlan.voiceContexts.size() == 1);
    shiftedPlan.voiceContexts.front().octave = -1;
    const auto shifted = OfflineGraphAudioRenderer::render(
            shiftedPlan,
            8,
            renderRequest(256, 72));
    const auto reference = OfflineGraphAudioRenderer::render(
            spectralReferencePlan(),
            8,
            renderRequest(256, 60));

    REQUIRE(shifted.succeeded);
    REQUIRE(reference.succeeded);
    REQUIRE(Buffer<float>(
            const_cast<float*>(shifted.channels[0].data()),
            (int) shifted.channels[0].size()).normDiffL2({
                    const_cast<float*>(reference.channels[0].data()),
                    (int) reference.channels[0].size()
            }) < 1.0e-6f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Scheduled audio automation shares the Cycle capture contract",
        "[cycle-v2][automation][offline-audio]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    var command = new DynamicObject();
    DynamicObject* object = command.getDynamicObject();
    object->setProperty("sampleRate", 48000.0);
    object->setProperty("blockSize", 173);
    object->setProperty("channels", 2);
    object->setProperty("durationMs", 100.0);
    object->setProperty("voiceDurationSeconds", 1.25);
    object->setProperty("controlNoteOffset", 12);
    object->setProperty("randomSeed", (int64) 1129927500);
    object->setProperty("ratePolicy", "legacyInternal44100");

    Array<var> events;
    var noteOn = new DynamicObject();
    noteOn.getDynamicObject()->setProperty("type", "noteOn");
    noteOn.getDynamicObject()->setProperty("sample", 37);
    noteOn.getDynamicObject()->setProperty("note", 72);
    events.add(noteOn);
    object->setProperty("events", events);

    var data;
    String error;
    REQUIRE(OfflineAudioCaptureAutomation::isScheduledCapture(command));
    REQUIRE(OfflineAudioCaptureAutomation::capture(
            command,
            {},
            spectralReferencePlan(),
            9,
            data,
            error));
    REQUIRE((double) data.getProperty("sampleRate", 0.0) == 48000.0);
    REQUIRE((int) data.getProperty("channels", 0) == 2);
    REQUIRE((int64) data.getProperty("samples", 0) == 4800);
    REQUIRE((int) data.getProperty("events", 0) == 1);
    REQUIRE((double) data.getProperty("voiceDurationSeconds", 0.0) == 1.25);
    REQUIRE((int) data.getProperty("controlNoteOffset", 0) == 12);
    REQUIRE((int64) data.getProperty("randomSeed", 0) == 1129927500);
    REQUIRE(data.getProperty("ratePolicy", {}).toString() == "legacyInternal44100");
    REQUIRE((double) data.getProperty("rms", 0.0) > 0.0);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Legacy diagnostic capture is not mistaken for scheduled capture",
        "[cycle-v2][automation][offline-audio]") {
    var command = new DynamicObject();
    command.getDynamicObject()->setProperty("frames", 1024);

    REQUIRE_FALSE(OfflineAudioCaptureAutomation::isScheduledCapture(command));
}

TEST_CASE("Scheduled audio capture replaces existing WAV and raw recordings",
        "[cycle-v2][automation][offline-audio][capture-replacement]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    TemporaryFile reusedWav(".wav");
    TemporaryFile freshWav(".wav");
    TemporaryFile reusedRaw(".f32");
    TemporaryFile freshRaw(".f32");
    auto graph = TestSupport::authoredTrimeshGraph(0);
    graph.addNode(GraphNodeFactory().createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({ "mesh", "out", "out", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    const auto& plan = compiled.plan;
    var command = new DynamicObject();
    auto* object = command.getDynamicObject();
    object->setProperty("sampleRate", 48000.0);
    object->setProperty("channels", 2);
    object->setProperty("randomSeed", (int64) 193157);
    object->setProperty("durationMs", 100.0);
    object->setProperty("note", 60);
    object->setProperty("rawPath", reusedRaw.getFile().getFullPathName());
    const auto capture = [&](const File& path) {
        var data;
        String error;
        const bool succeeded = OfflineAudioCaptureAutomation::capture(
                command, path, plan, 1, data, error);
        INFO(error);
        REQUIRE(succeeded);
    };
    capture(reusedWav.getFile());
    const int64 originalWavSize = reusedWav.getFile().getSize();
    object->setProperty("durationMs", 30.0);
    object->setProperty("note", 72);
    capture(reusedWav.getFile());
    object->setProperty("rawPath", freshRaw.getFile().getFullPathName());
    capture(freshWav.getFile());

    REQUIRE(reusedWav.getFile().getSize() < originalWavSize);
    REQUIRE(reusedWav.getFile().getSize() == freshWav.getFile().getSize());
    AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> replaced(formats.createReaderFor(reusedWav.getFile()));
    std::unique_ptr<AudioFormatReader> fresh(formats.createReaderFor(freshWav.getFile()));
    REQUIRE(replaced != nullptr);
    REQUIRE(fresh != nullptr);
    REQUIRE(replaced->lengthInSamples == 1440);
    REQUIRE(replaced->lengthInSamples == fresh->lengthInSamples);
    REQUIRE(replaced->numChannels == 2);
    REQUIRE(replaced->sampleRate == 48000.0);
    AudioBuffer<float> replacedSamples(2, 1440);
    AudioBuffer<float> freshSamples(2, 1440);
    REQUIRE(replaced->read(&replacedSamples, 0, 1440, 0, true, true));
    REQUIRE(fresh->read(&freshSamples, 0, 1440, 0, true, true));
    REQUIRE(replacedSamples.getMagnitude(0, 1440) > 0.f);
    for (int channel = 0; channel < 2; ++channel) {
        REQUIRE(std::equal(replacedSamples.getReadPointer(channel),
                replacedSamples.getReadPointer(channel) + 1440,
                freshSamples.getReadPointer(channel)));
    }
    MemoryBlock replacedBytes;
    MemoryBlock freshBytes;
    REQUIRE(reusedRaw.getFile().loadFileAsData(replacedBytes));
    REQUIRE(freshRaw.getFile().loadFileAsData(freshBytes));
    REQUIRE(replacedBytes.getSize() == 2 * 1440 * sizeof(float));
    REQUIRE(replacedBytes == freshBytes);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Strictly ported subbass fixture renders through the realtime path",
        "[cycle-v2][runtime][offline-audio][parity-fixture]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = subbassParityPlan();
    REQUIRE(plan.voiceContexts.size() == 1);
    REQUIRE(plan.voiceContexts.front().octave == -1);
    const auto capture = OfflineGraphAudioRenderer::render(
            plan,
            11,
            renderRequest(256));

    REQUIRE(capture.succeeded);
    REQUIRE(Buffer<float>(
            const_cast<float*>(capture.channels[0].data()),
            (int) capture.channels[0].size()).normL2() > 0.01f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Offline movie snapshots follow native sample voice allocation without changing PCM",
        "[cycle-v2][offline-audio][spy-movie]") {
    auto graph = TestSupport::authoredTrimeshGraph(0);
    graph.addNode(GraphNodeFactory().createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({ "mesh", "out", "out", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    const auto& plan = compiled.plan;
    auto request = renderRequest(256, 60);
    request.sampleCount = 96000;
    request.voiceDurationSeconds = 0.f;
    request.keyScaleNoteOverride = 60;
    request.hasRandomSeed = true;
    request.randomSeed = 1729;
    request.events = {
            { 37, MidiMessage::noteOn(1, 60, (uint8) 96) },
            { 12029, MidiMessage::noteOn(1, 67, (uint8) 80) },
            { 24037, MidiMessage::noteOff(1, 60) },
            { 36073, MidiMessage::noteOff(1, 67) }
    };
    const auto plain = OfflineGraphAudioRenderer::render(plan, 1, request);
    REQUIRE(plain.succeeded);
    request.playbackSamples = { 0, 37, 1000, 12029, 24038, 36074, 95999 };
    const auto captured = OfflineGraphAudioRenderer::render(plan, 1, request);
    REQUIRE(captured.succeeded);
    REQUIRE(captured.playbackFrames.size() == request.playbackSamples.size());
    CHECK(captured.playbackFrames[0].count == 0);
    REQUIRE(captured.playbackFrames[1].count == 1);
    CHECK(captured.playbackFrames[1].voices[0].ageSeconds == Catch::Approx(0.));
    CHECK(captured.playbackFrames[2].voices[0].ageSeconds == Catch::Approx(963. / 48000.));
    REQUIRE(captured.playbackFrames[3].count == 2);
    CHECK(captured.playbackFrames[3].voices[0].midiNote == 60);
    CHECK(captured.playbackFrames[3].voices[1].midiNote == 67);
    CHECK(captured.playbackFrames[3].voices[0].voiceId != captured.playbackFrames[3].voices[1].voiceId);
    CHECK(captured.playbackFrames[3].voices[1].ageSeconds == Catch::Approx(0.));
    CHECK(captured.playbackFrames.back().count == 0);
    for (int channel = 0; channel < 2; ++channel) {
        CHECK(Buffer<float>(const_cast<float*>(plain.channels[(size_t) channel].data()), 96000)
                .normDiffL2({ const_cast<float*>(captured.channels[(size_t) channel].data()), 96000 }) < 1.e-5f);
    }
    request.events = {
            { 37, MidiMessage::noteOn(1, 60, (uint8) 90) },
            { 500, MidiMessage::noteOn(1, 60, (uint8) 80) },
            { 1000, MidiMessage::noteOff(1, 60) },
            { 2000, MidiMessage::noteOff(1, 60) }
    };
    request.playbackSamples = { 37, 500, 1000, 1024, 2048 };
    const auto repeated = OfflineGraphAudioRenderer::render(plan, 1, request);
    REQUIRE(repeated.succeeded);
    REQUIRE(repeated.playbackFrames[1].count == 2);
    const auto oldest = repeated.playbackFrames[1].voices[0].voiceId;
    const auto newest = repeated.playbackFrames[1].voices[1].voiceId;
    REQUIRE(repeated.playbackFrames[2].count == 2);
    CHECK(repeated.playbackFrames[2].voices[0].voiceId == oldest);
    CHECK(repeated.playbackFrames[2].voices[0].released);
    CHECK_FALSE(repeated.playbackFrames[2].voices[1].released);
    REQUIRE(repeated.playbackFrames[3].count == 1);
    CHECK(repeated.playbackFrames[3].voices[0].voiceId == newest);
    CHECK(repeated.playbackFrames[4].count == 0);
    request.playbackSamples = { request.sampleCount };
    CHECK_FALSE(OfflineGraphAudioRenderer::render(plan, 1, request).succeeded);
    request.playbackSamples = { 500, 37 };
    CHECK_FALSE(OfflineGraphAudioRenderer::render(plan, 1, request).succeeded);
    request.playbackSamples = { 37 };
    request.ratePolicy = OfflineGraphAudioRatePolicy::LegacyInternal44100;
    CHECK_FALSE(OfflineGraphAudioRenderer::render(plan, 1, request).succeeded);
}

TEST_CASE("Initial score controllers reach the first note without a preroll",
        "[cycle-v2][offline-audio][initial-controller]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto loaded = GraphSerializer().loadJsonString(File(String(CYCLE_V2_SOURCE_DIR))
            .getChildFile("content/presets/bright-lead-7.cyclegraph").loadFileAsString());
    REQUIRE(loaded.succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    OfflineGraphAudioRequest request;
    request.sampleCount = 4096;
    request.voiceDurationSeconds = 0.f;
    request.hasRandomSeed = true;
    request.randomSeed = 1729;
    request.events = {{0, MidiMessage::controllerEvent(1, 1, 107)},
                      {0, MidiMessage::controllerEvent(1, 73, 51)},
                      {512, MidiMessage::noteOn(1, 60, (uint8) 100)}};
    const auto preloaded = OfflineGraphAudioRenderer::render(compiled.plan, 1, request);
    REQUIRE(preloaded.succeeded);
    request.events[0].sampleOffset = 512;
    request.events[1].sampleOffset = 512;
    const auto simultaneous = OfflineGraphAudioRenderer::render(compiled.plan, 1, request);
    REQUIRE(simultaneous.succeeded);
    for (int channel = 0; channel < 2; ++channel) {
        REQUIRE(simultaneous.channels[channel] == preloaded.channels[channel]);
    }
    request.events[0].message = MidiMessage::controllerEvent(1, 1, 0);
    request.events[1].message = MidiMessage::controllerEvent(1, 73, 0);
    const auto zero = OfflineGraphAudioRenderer::render(compiled.plan, 1, request);
    REQUIRE(zero.succeeded);
    REQUIRE(zero.channels[0] != simultaneous.channels[0]);
#endif
}

TEST_CASE("Large individual Unison factory presets compile every voice and render stereo audio",
        "[cycle-v2][offline-audio][unison][factory-unison]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File directory = File(CYCLE_V2_SOURCE_DIR).getChildFile("content/presets");
    const std::pair<const char*, int> presets[] {
        { "angry-lead", 36 }, { "octave-lead", 12 }, { "saw-lead-3", 13 },
        { "silver", 19 }, { "silver-2", 26 }, { "snappy-saw", 12 },
        { "squishy-saw", 12 }, { "string", 18 }, { "string-2", 18 }, { "supersaw", 11 }
    };
    for (const auto& [name, order] : presets) {
        INFO(name);
        const auto file = directory.getChildFile(String(name) + ".cyclegraph");
        const auto loaded = GraphSerializer().loadJsonString(file.loadFileAsString());
        REQUIRE(loaded.succeeded());
        auto compiled = GraphCompiler().compile(loaded.graph);
        REQUIRE(compiled.succeeded());
        REQUIRE(compiled.plan.voiceContexts.size() == 1);
        REQUIRE(compiled.plan.voiceContexts.front().lanes.order == order);

        auto request = renderRequest(256, 60);
        request.voiceDurationSeconds = 0.f;
        const auto rendered = OfflineGraphAudioRenderer::render(std::move(compiled.plan), 1, request);
        REQUIRE(rendered.succeeded);
        for (const auto& channel : rendered.channels) {
            REQUIRE(std::all_of(channel.begin(), channel.end(), [](float sample) {
                return std::isfinite(sample);
            }));
            REQUIRE(std::any_of(channel.begin(), channel.end(), [](float sample) {
                return std::abs(sample) > 1.e-6f;
            }));
        }
    }
  #endif
}
