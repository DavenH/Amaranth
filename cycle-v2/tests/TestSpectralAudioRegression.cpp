#include <algorithm>
#include <cmath>
#include <future>
#include <limits>
#include <stdexcept>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Algo/FFT.h>
#include <Algo/Resampling.h>
#include <Audio/CycleDsp/OscillatorLaneCore.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Util/Arithmetic.h>
#include <Util/LogRegionMapping.h>

#include "AudioPresetFixture.h"
#include "NodeGraphTestAccess.h"

#include "Graph/GraphCommandDispatcher.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphDocument.h"
#include "Graph/GraphSerializer.h"
#include "Runtime/GraphAudioExecutor.h"
#include "Runtime/SpectralFrameSourceRenderer.h"
#include "Runtime/SpectralOscillatorFrameRenderer.h"

using namespace CycleV2;

namespace {

constexpr double sampleRate = 48000.0;
constexpr int blockSize = 256;
constexpr int renderedSamples = 33792;
constexpr int startupSamples = 1024;
constexpr int reconstructionLatencySamples = 0;
constexpr int hermitePhaseDelaySamples = 3;

struct FoldConsistency {
    float maximumNormalizedError {};
    float meanNormalizedError {};
};

GraphExecutionPlan compilePresetGraph(const NodeGraph& graph) {
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.oscillatorRegions.size() == 1);
    REQUIRE(compiled.plan.oscillatorRegions.front().strategy
            == OscillatorExecutionStrategy::SharedSpectralFrame);
    return compiled.plan;
}

GraphExecutionPlan loadPresetPlan(const String& name) {
    return compilePresetGraph(loadAudioPreset(name));
}

GraphExecutionPlan loadSpectralReferencePlan() {
    return loadPresetPlan("spectral-reference");
}

std::vector<float> renderPreparedNote(
        const GraphAudioExecutor& executor,
        const GraphExecutionPlan& plan,
        int midiNote) {
    AudioVoiceContext voice;
    voice.controls.noteNumber = midiNote;
    voice.controls.velocity = 1.f;
    voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    std::vector<float> result;
    result.reserve(renderedSamples);
    for (int start = 0; start < renderedSamples; start += blockSize) {
        const auto output = executor.processRealtime(
                plan,
                blockSize,
                {},
                voice);
        if (!output.isValid()) {
            throw std::runtime_error("Realtime spectral render did not produce an output block");
        }
        result.insert(
                result.end(),
                output.payload->block.samples.begin(),
                output.payload->block.samples.end());
        voice.events.clear();
    }
    return result;
}

std::vector<float> renderNote(
        const GraphExecutionPlan& plan,
        int midiNote) {
    AudioExecutionSpec spec;
    spec.maximumFrameCount = blockSize;
    spec.sampleRate = sampleRate;
    GraphAudioExecutor executor;
    executor.prepareExecution(plan, spec);

    return renderPreparedNote(executor, plan, midiNote);
}

float amplitudeAt(
        const std::vector<float>& samples,
        double frequency) {
    const double radians = 2.0 * MathConstants<double>::pi * frequency / sampleRate;
    const double rotationReal = std::cos(radians);
    const double rotationImaginary = -std::sin(radians);
    double oscillatorReal = 1.0;
    double oscillatorImaginary = 0.0;
    double projectionReal = 0.0;
    double projectionImaginary = 0.0;
    for (int index = startupSamples; index < (int) samples.size(); ++index) {
        projectionReal += samples[(size_t) index] * oscillatorReal;
        projectionImaginary += samples[(size_t) index] * oscillatorImaginary;
        const double nextReal = oscillatorReal * rotationReal
                - oscillatorImaginary * rotationImaginary;
        oscillatorImaginary = oscillatorReal * rotationImaginary
                + oscillatorImaginary * rotationReal;
        oscillatorReal = nextReal;
    }
    const double count = (double) samples.size() - startupSamples;
    return (float) (2.0 * std::sqrt(
            projectionReal * projectionReal
            + projectionImaginary * projectionImaginary) / count);
}

float pitchUnitForFrequency(int midiNote, double frequency) {
    const double midiPitch = 69.0 + 12.0 * std::log2(frequency / 440.0);
    const double semitoneOffset = midiPitch - (double) midiNote;
    REQUIRE(semitoneOffset > -12.0);
    REQUIRE(semitoneOffset < 12.0);
    return (float) (0.5 + semitoneOffset / 24.0);
}

std::vector<std::vector<float>> phaseFold(
        const std::vector<float>& samples,
        double angleDelta,
        int phaseBinCount,
        int discardedCycleCount,
        int retainedCycleCount) {
    CycleDsp::ChainedCycleState clock;
    int cycleStart = reconstructionLatencySamples;
    std::vector<std::vector<float>> rows;
    rows.reserve((size_t) retainedCycleCount);

    for (int cycle = 0; cycle < discardedCycleCount + retainedCycleCount; ++cycle) {
        CycleDsp::OscillatorLaneCore::advanceChainedCycle(clock, angleDelta);
        const int cycleSampleCount = clock.samplesThisCycle;
        REQUIRE(cycleSampleCount > 0);
        REQUIRE(cycleStart + cycleSampleCount < (int) samples.size());

        if (cycle >= discardedCycleCount) {
            std::vector<float> row((size_t) phaseBinCount);
            for (int bin = 0; bin < phaseBinCount; ++bin) {
                const double position = (double) bin * cycleSampleCount / phaseBinCount;
                const int lower = (int) position;
                const float fraction = (float) (position - lower);
                const float a = samples[(size_t) (cycleStart + lower)];
                const float b = samples[(size_t) (cycleStart + lower + 1)];
                row[(size_t) bin] = Resampling::lerp(a, b, fraction);
            }
            rows.push_back(std::move(row));
        }
        cycleStart += cycleSampleCount;
    }
    return rows;
}

float normalizedDifference(
        const std::vector<float>& reference,
        const std::vector<float>& row) {
    REQUIRE(row.size() == reference.size());
    double referenceEnergy = 0.0;
    double errorEnergy = 0.0;
    for (size_t sampleIndex = 0; sampleIndex < reference.size(); ++sampleIndex) {
        const double sample = reference[sampleIndex];
        const double difference = row[sampleIndex] - sample;
        referenceEnergy += sample * sample;
        errorEnergy += difference * difference;
    }
    REQUIRE(referenceEnergy > std::numeric_limits<double>::epsilon());
    return (float) std::sqrt(errorEnergy / referenceEnergy);
}

FoldConsistency measureFoldConsistency(const std::vector<std::vector<float>>& rows) {
    REQUIRE(rows.size() > 1);
    const auto& reference = rows.front();
    REQUIRE(!reference.empty());

    double totalError = 0.0;
    float maximumError = 0.f;
    for (size_t rowIndex = 1; rowIndex < rows.size(); ++rowIndex) {
        const float normalizedError = normalizedDifference(reference, rows[rowIndex]);
        maximumError = std::max(maximumError, normalizedError);
        totalError += normalizedError;
    }

    return {
            maximumError,
            (float) (totalError / (double) (rows.size() - 1))
    };
}

std::vector<float> renderFixedFrame(
        const GraphExecutionPlan& plan,
        int midiNote) {
    REQUIRE(plan.oscillatorRegions.size() == 1);
    const int frameSize = Arithmetic::getNextPow2((float) (
            1.0 / CycleDsp::OscillatorLaneCore::angleDelta(
                    midiNote,
                    0.f,
                    sampleRate)));
    SpectralFrameTransformStage rendererTransforms;
    SpectralOscillatorFrameRenderer renderer(rendererTransforms);
    REQUIRE(renderer.prepare(plan, plan.oscillatorRegions.front(), 16384));
    std::vector<float> frame((size_t) frameSize);
    std::vector<float> right((size_t) frameSize);
    REQUIRE(renderer.renderFrame(
            frameSize,
            midiNote,
            { frame.data(), frameSize },
            { right.data(), frameSize }));
    return frame;
}

std::vector<float> fixedFrameMagnitudes(
        const GraphExecutionPlan& plan,
        int midiNote) {
    auto frame = renderFixedFrame(plan, midiNote);

    Transform transform;
    transform.allocate((int) frame.size(), Transform::DivFwdByN, true);
    transform.forward({ frame.data(), (int) frame.size() });
    std::vector<float> magnitude(frame.size() / 2 + 1);
    std::vector<float> phase(magnitude.size());
    transform.copyFullPolarSpectrumTo(
            { magnitude.data(), (int) magnitude.size() },
            { phase.data(), (int) phase.size() });
    return magnitude;
}

}

TEST_CASE("Spectral reference content remains harmonic after realtime reconstruction",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][audio-regression]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadSpectralReferencePlan();

    for (const int midiNote : { 36, 48, 60, 72 }) {
        DYNAMIC_SECTION("MIDI note " << midiNote) {
            const auto expected = fixedFrameMagnitudes(plan, midiNote);
            const auto audio = renderNote(plan, midiNote);
            const double fundamentalFrequency = MidiMessage::getMidiNoteInHertz(midiNote);
            const float actualFundamental = amplitudeAt(audio, fundamentalFrequency);

            INFO("fixed-frame fundamental: " << expected[1]);
            INFO("rendered fundamental: " << actualFundamental);
            REQUIRE(expected[0] < 1.0e-5f);
            REQUIRE(expected[1] > 1.0e-3f);
            REQUIRE(expected[1] == *std::max_element(
                    expected.begin() + 1,
                    expected.end()));
            REQUIRE(actualFundamental > 1.0e-3f);

            for (int harmonic = 2; harmonic <= 4; ++harmonic) {
                const float expectedRatio = expected[(size_t) harmonic] / expected[1];
                const float actualRatio = amplitudeAt(
                        audio,
                        fundamentalFrequency * harmonic) / actualFundamental;
                INFO("harmonic " << harmonic << " expected ratio: " << expectedRatio);
                INFO("harmonic " << harmonic << " actual ratio: " << actualRatio);
                REQUIRE(actualRatio == Catch::Approx(expectedRatio).margin(0.06f));
            }

            const float betweenHarmonics = amplitudeAt(audio, fundamentalFrequency * 1.5);
            INFO("between-harmonic ratio: " << betweenHarmonics / actualFundamental);
            REQUIRE(betweenHarmonics / actualFundamental < 0.03f);
        }
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("A held time raster restores both channels without another random draw",
        "[cycle-v2][runtime][spectral-frame][held-frame]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadPresetPlan("filter-saw");
    const auto step = std::find_if(plan.steps.begin(), plan.steps.end(), [](const auto& candidate) {
        return candidate.nodeId == "timeLayer1";
    });
    REQUIRE(step != plan.steps.end());
    auto source = SpectralFrameSourceRenderer::create(plan, *step, 512);
    REQUIRE(source != nullptr);
    Random random(12345);
    const CycleDsp::SpectralFrameCapture capture(nullptr, 0, 0, 60);
    SpectralFrameSourceRenderRequest request;
    request.frameSize = 512;
    request.midiNote = 60;
    request.random = &random;
    request.capture = &capture;
    std::vector<float> left(512), right(512);
    const auto render = [&] {
        return source->render(request, { left.data(), request.frameSize }, { right.data(), request.frameSize });
    };
    REQUIRE(render() == SpectralFrameSourceRenderer::FrameResult::Rendered);
    const auto initial = left;
    REQUIRE(initial == right);
    REQUIRE(std::any_of(initial.begin(), initial.end(), [](float value) { return value != 0.f; }));
    const auto seed = random.getSeed();
    std::fill(left.begin(), left.end(), -2.f);
    std::fill(right.begin(), right.end(), 2.f);
    request.refreshTimeSource = false;
    REQUIRE(render() == SpectralFrameSourceRenderer::FrameResult::Held);
    REQUIRE(left == initial);
    REQUIRE(right == initial);
    REQUIRE(random.getSeed() == seed);

    source->reset();
    REQUIRE(render() == SpectralFrameSourceRenderer::FrameResult::Rendered);
    REQUIRE(random.getSeed() != seed);
    REQUIRE(left == right);

    request.frameSize = 256;
    REQUIRE(render() == SpectralFrameSourceRenderer::FrameResult::Rendered);
    REQUIRE(render() == SpectralFrameSourceRenderer::FrameResult::Held);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Independent spectral executors render concurrently without sharing FFT scratch",
        "[cycle-v2][runtime][spectral-frame][transform]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadSpectralReferencePlan();
    AudioExecutionSpec spec;
    spec.maximumFrameCount = blockSize;
    spec.sampleRate = sampleRate;
    GraphAudioExecutor first;
    GraphAudioExecutor second;
    first.prepareExecution(plan, spec);
    second.prepareExecution(plan, spec);
    const auto expectedFirst = renderNote(plan, 60);
    const auto expectedSecond = renderNote(plan, 61);
    REQUIRE(expectedFirst != expectedSecond);

    auto worker = std::async(std::launch::async, [&] { return renderPreparedNote(first, plan, 60); });
    const auto actualSecond = renderPreparedNote(second, plan, 61);
    const auto actualFirst = worker.get();
    REQUIRE(actualFirst == expectedFirst);
    REQUIRE(actualSecond == expectedSecond);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Shared transforms grow during preparation while renderer limits stay local",
        "[cycle-v2][runtime][spectral-frame][transform]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadPresetPlan("filter-saw");
    SpectralFrameTransformStage transforms;
    REQUIRE(transforms.prepare(4096));
    auto* original = transforms.transformFor(512);
    REQUIRE(original != nullptr);
    REQUIRE(transforms.prepare(8192));
    REQUIRE(transforms.transformFor(512) == original);
    SpectralOscillatorFrameRenderer small(transforms);
    REQUIRE(small.prepare(plan, plan.oscillatorRegions.front(), 512));
    REQUIRE(transforms.transformFor(8192) != nullptr);
    std::vector<float> oversized(2048, 1.f);
    REQUIRE_FALSE(small.renderFrame(
            1024, 60, { oversized.data(), 1024 }, { oversized.data() + 1024, 1024 }));
    REQUIRE(std::all_of(oversized.begin(), oversized.end(), [](float x) { return x == 0.f; }));
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("A held spectrum survives frame changes and other voices using the same transform",
        "[cycle-v2][runtime][spectral-frame][held-frame]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadPresetPlan("filter-saw");
    const auto otherPlan = loadSpectralReferencePlan();
    SpectralFrameTransformStage sharedTransforms;
    SpectralOscillatorFrameRenderer held(sharedTransforms);
    SpectralOscillatorFrameRenderer other(sharedTransforms);
    SpectralFrameTransformStage referenceTransforms;
    SpectralOscillatorFrameRenderer reference(referenceTransforms);
    REQUIRE(held.prepare(plan, plan.oscillatorRegions.front(), 4096));
    REQUIRE(other.prepare(otherPlan, otherPlan.oscillatorRegions.front(), 8192));
    REQUIRE(reference.prepare(plan, plan.oscillatorRegions.front(), 4096));
    AudioVoiceContext voice;
    voice.hasDeterministicRandomSeed = true;
    voice.deterministicRandomSeed = 42;
    PreparedOscillatorProcessContext context;
    context.voice = &voice;
    context.timing.sampleRate = sampleRate;
    int previousSize = 0;
    for (int size : { 512, 512, 4096, 4096, 256, 256 }) {
        CAPTURE(size, previousSize);
        const auto render = [&](SpectralOscillatorFrameRenderer& renderer, bool refresh) {
            std::vector<float> stereo((size_t) size * 2);
            REQUIRE(renderer.renderFrame(
                    size, 60, context, 0, 0., 0,
                    { stereo.data(), size }, { stereo.data() + size, size }, refresh));
            return stereo;
        };
        const auto expected = render(reference, size != previousSize);
        REQUIRE(std::any_of(expected.begin(), expected.end(), [](float sample) {
            return sample != 0.f;
        }));
        // Overwrite the common transform between calls that reuse held polar slots.
        const auto interference = render(other, true);
        REQUIRE(interference != expected);
        const auto actual = render(held, false);
        float peak = 0.f;
        for (size_t i = 0; i < expected.size(); ++i) {
            const float error = std::abs(actual[i] - expected[i]);
            if (!std::isfinite(error)) {
                FAIL("Non-finite spectral frame");
            }
            peak = std::max(peak, error);
        }
        REQUIRE(peak <= 1.e-6f);
        previousSize = size;
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Baroque Flute retains audible output through bipolar magnitude layers",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][audio-regression][preset]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto audio = renderNote(loadPresetPlan("baroque-flute"), 60);
    const auto minimum = std::min_element(audio.begin() + startupSamples, audio.end());
    const auto maximum = std::max_element(audio.begin() + startupSamples, audio.end());
    const float peak = std::max(std::abs(*minimum), std::abs(*maximum));

    REQUIRE(peak > 0.01f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Spectrum mode keeps additive scaling through Multiply and save/load",
        "[cycle-v2][spectral-frame][transfer]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    GraphDocument document(loadAudioPreset("filter-saw"));
    GraphCommandDispatcher commands(document);
    const auto* source = document.graph().findNode("magnitudeLayer1");
    REQUIRE(source != nullptr);
    REQUIRE(parameterValueForNode(*source, "magnitudeMode") == "filter");
    REQUIRE(commands.setNodeParameter(
            "magnitudeLayer1", "polarity", "Polarity", "unipolar").succeeded());
    const auto filter = renderFixedFrame(compilePresetGraph(document.graph()), 60);
    REQUIRE(commands.setNodeParameter(
            "magnitudeLayer1", "magnitudeMode", "Magnitude Mode", "spectrum").succeeded());
    GraphSerializer serializer;
    const auto loaded = serializer.readJSON(serializer.writeJSON(document.graph()));
    REQUIRE(loaded.succeeded());
    const auto spectrum = renderFixedFrame(compilePresetGraph(loaded.graph), 60);
    REQUIRE(spectrum.size() == filter.size());
    const int harmonics = LogRegionMapping(60 + LogRegionMapping::legacyMidiNoteBias).regionSize();
    const float factor = std::exp2(CycleDsp::SpectralLayerCore::magnitudeDynamicRange(0.6f))
            * Arithmetic::calcAdditiveScaling(harmonics);
    REQUIRE(*std::max_element(filter.begin(), filter.end()) > 0.001f);
    for (size_t i = 0; i < filter.size(); ++i) {
        REQUIRE(spectrum[i] == Catch::Approx(filter[i] * factor).margin(1.e-5f));
    }
    REQUIRE(document.undo());
    REQUIRE(renderFixedFrame(compilePresetGraph(document.graph()), 60) == filter);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Prepared spectral reconstruction retains the final active harmonic",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][parity]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    constexpr int midiNote = 48;
    NodeGraph graph = loadAudioPreset("filter-saw");
    Node* magnitude = NodeGraphTestAccess::findNodeForEditing(graph, "magnitudeLayer1");
    REQUIRE(magnitude != nullptr);
    auto polarity = std::find_if(
            magnitude->parameters.begin(),
            magnitude->parameters.end(),
            [](const NodeParameter& parameter) {
                return parameter.id == "polarity";
            });
    REQUIRE(polarity != magnitude->parameters.end());
    polarity->value = "unipolar";
    const auto plan = compilePresetGraph(graph);
    const int frameSize = Arithmetic::getNextPow2((float) (
            1.0 / CycleDsp::OscillatorLaneCore::angleDelta(
                    midiNote,
                    0.f,
                    sampleRate)));
    const int activeHarmonicCount = LogRegionMapping(
            midiNote + LogRegionMapping::legacyMidiNoteBias).regionSize();

    SpectralFrameTransformStage rendererTransforms;
    SpectralOscillatorFrameRenderer renderer(rendererTransforms);
    REQUIRE(renderer.prepare(plan, plan.oscillatorRegions.front(), 16384));
    CycleDsp::SpectralStageCaptureRecorder recorder;
    REQUIRE(recorder.prepare(frameSize, 0));
    std::vector<SignalPayload> signals(plan.buffers.size());
    for (auto& signal : signals) {
        signal.domain = PortDomain::ControlSignal;
        signal.channelLayout = ChannelLayout::Mono;
        signal.block.samples.assign((size_t) frameSize, 0.05f);
    }
    AudioVoiceContext voice;
    voice.hasLifecycleSeed = true;
    voice.lifecycleSeed = 0x43594332u;
    voice.controls.normalizedVoiceTimeIncrement = 1.f / (48000.f * 0.47689545f);
    voice.spectralStageCapture = &recorder;
    PreparedOscillatorProcessContext context;
    context.voice = &voice;
    context.signalBuffers = signals.data();
    context.signalBufferCount = signals.size();
    context.blockFrameCount = (size_t) frameSize;
    context.timing.sampleRate = sampleRate;
    std::vector<float> frame((size_t) frameSize);
    std::vector<float> right((size_t) frameSize);

    renderer.applyLifecycleEvent({ NoteLifecycleType::NoteOn, 0, 0 });
    REQUIRE(renderer.renderFrame(
            frameSize,
            midiNote,
            context,
            0,
            0.0,
            1,
            { frame.data(), frameSize },
            { right.data(), frameSize }));
    const auto* spectrum = recorder.record(
            CycleDsp::SpectralStage::PostLayerSpectrum,
            0);
    REQUIRE(spectrum != nullptr);
    REQUIRE(spectrum->primary.size() == activeHarmonicCount);
    REQUIRE(spectrum->primary.back() > 1.0e-7f);

    Transform transform;
    transform.allocate(frameSize, Transform::DivFwdByN, true);
    transform.forward({ frame.data(), frameSize });
    std::vector<float> magnitudes((size_t) frameSize / 2 + 1);
    std::vector<float> phases(magnitudes.size());
    transform.copyFullPolarSpectrumTo(
            { magnitudes.data(), (int) magnitudes.size() },
            { phases.data(), (int) phases.size() });

    REQUIRE(magnitudes[(size_t) activeHarmonicCount]
            == Catch::Approx(spectrum->primary.back()).epsilon(0.02).margin(1.0e-9));
    REQUIRE(magnitudes[(size_t) activeHarmonicCount + 1] < 1.0e-8f);

    // A faster lane can put the top of the same authored grid above Nyquist.
    CycleDsp::UnisonVoiceLayout lanes;
    lanes.order = 2;
    lanes.voices[1].detuneCents = 200.f;
    context.midiNote = midiNote;
    CycleDsp::SpectralStageCaptureRecorder limited;
    REQUIRE(limited.prepare(frameSize, 1));
    voice.spectralStageCapture = &limited;
    REQUIRE(renderer.renderFrame(frameSize, midiNote, context, 0, 0., 1,
            { frame.data(), frameSize }, { right.data(), frameSize }, true, nullptr, &lanes));
    const auto* filtered = limited.record(CycleDsp::SpectralStage::PostLayerSpectrum, 0);
    REQUIRE(filtered != nullptr);
    REQUIRE(filtered->primary.size() == activeHarmonicCount);
    REQUIRE(filtered->primary.normL2() > 0.f);
    REQUIRE(filtered->primary.back() == 0.f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Exact-period spectral reconstruction repeats one stable cyclogram row",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][cyclogram]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    constexpr int midiNote = 36;
    constexpr int samplesPerCycle = 1024;
    constexpr double frequency = sampleRate / samplesPerCycle;
    auto plan = loadSpectralReferencePlan();
    REQUIRE(plan.voiceContexts.size() == 1);
    plan.voiceContexts.front().pitchEnvelopeUnitValues = {
            pitchUnitForFrequency(midiNote, frequency)
    };

    const auto audio = renderNote(plan, midiNote);
    const auto rows = phaseFold(
            audio,
            1.0 / samplesPerCycle,
            samplesPerCycle,
            4,
            24);
    const auto consistency = measureFoldConsistency(rows);
    auto expectedFrame = renderFixedFrame(plan, midiNote);
    std::rotate(
            expectedFrame.begin(),
            expectedFrame.end() - hermitePhaseDelaySamples,
            expectedFrame.end());
    const float reconstructionError = normalizedDifference(expectedFrame, rows.front());

    INFO("maximum normalized cyclogram-row error: "
            << consistency.maximumNormalizedError);
    INFO("mean normalized cyclogram-row error: "
            << consistency.meanNormalizedError);
    INFO("normalized error against the rendered spectral frame: "
            << reconstructionError);
    REQUIRE(consistency.maximumNormalizedError < 1.0e-4f);
    REQUIRE(consistency.meanNormalizedError < 1.0e-5f);
    REQUIRE(reconstructionError < 1.0e-4f);

    const float fundamental = amplitudeAt(audio, frequency);
    INFO("exact-period fundamental amplitude: " << fundamental);
    REQUIRE(fundamental > 1.0e-3f);
    REQUIRE(amplitudeAt(audio, frequency * 1.5) / fundamental < 0.02f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Fractional-period MIDI spectral reconstruction remains phase-folded",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][cyclogram]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    constexpr int midiNote = 72;
    constexpr int phaseBinCount = 512;
    const auto plan = loadSpectralReferencePlan();
    const auto audio = renderNote(plan, midiNote);
    const double angleDelta = CycleDsp::OscillatorLaneCore::angleDelta(
            midiNote,
            0.f,
            sampleRate);
    const auto rows = phaseFold(audio, angleDelta, phaseBinCount, 12, 64);
    const auto consistency = measureFoldConsistency(rows);

    INFO("MIDI 72 period in samples: " << 1.0 / angleDelta);
    INFO("maximum normalized phase-folded row error across cycle lengths: "
            << consistency.maximumNormalizedError);
    INFO("mean normalized phase-folded row error across cycle lengths: "
            << consistency.meanNormalizedError);
    REQUIRE(consistency.maximumNormalizedError < 0.05f);
    REQUIRE(consistency.meanNormalizedError < 0.025f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Mind Blinding multiplies both bipolar magnitude operands",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][polarity]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadPresetPlan("mind-blinding");
    const auto operation = std::find_if(
            plan.steps.begin(),
            plan.steps.end(),
            [](const GraphExecutionStep& step) {
                return step.nodeId == "magnitudeOp2";
            });
    REQUIRE(operation != plan.steps.end());
    REQUIRE(operation->inputs.size() == 2);
    for (const auto& input : operation->inputs) {
        const auto transfer = resolveSpectralMagnitudeTransfer(plan, input.magnitudeTransfer);
        REQUIRE(transfer.mode == SpectralMagnitudeTransferMode::Filter);
        REQUIRE(transfer.bipolar);
    }

    const auto frame = renderFixedFrame(plan, 60);
    REQUIRE(std::all_of(frame.begin(), frame.end(), [](float sample) {
        return std::isfinite(sample);
    }));
    REQUIRE(*std::max_element(frame.begin(), frame.end()) > 1.0e-4f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Playback padding preserves nonlinear spectral coordinates and complex harmonics",
        "[cycle-v2][runtime][spectral-frame][oversampling]") {
    const auto plan = loadPresetPlan("organ-2");
    constexpr int size = 128;
    const int harmonics = LogRegionMapping(67 + LogRegionMapping::legacyMidiNoteBias).regionSize();
    CycleDsp::SpectralStageCaptureRecorder reference;
    REQUIRE(reference.prepare(512, 0));
    std::array<float, size> base {};
    for (int factor : { 1, 2, 4 }) {
        CAPTURE(factor);
        SpectralFrameTransformStage transforms;
        SpectralOscillatorFrameRenderer renderer(transforms);
        REQUIRE(renderer.prepare(plan, plan.oscillatorRegions.front(), 512));
        CycleDsp::SpectralStageCaptureRecorder padded;
        REQUIRE(padded.prepare(512, 0));
        auto& capture = factor == 1 ? reference : padded;
        AudioVoiceContext voice;
        voice.spectralStageCapture = &capture;
        PreparedOscillatorProcessContext context;
        context.voice = &voice;
        context.timing.sampleRate = sampleRate;
        std::array<float, 512> left {}, right {};
        REQUIRE(renderer.renderFrame(size, 67, context, 0, 0., 1,
                { left.data(), size * factor }, { right.data(), size * factor }));
        for (auto stage : { CycleDsp::SpectralStage::MagnitudeRaster,
                            CycleDsp::SpectralStage::PhaseRaster,
                            CycleDsp::SpectralStage::PostLayerSpectrum }) {
            const auto* expected = reference.record(stage, 0);
            const auto* actual = capture.record(stage, 0);
            REQUIRE(expected != nullptr);
            REQUIRE(actual != nullptr);
            REQUIRE(actual->primary.size() == harmonics);
            REQUIRE(actual->primary.normDiffL2(expected->primary) == 0.f);
            if (stage == CycleDsp::SpectralStage::PostLayerSpectrum) {
                REQUIRE(actual->secondary.size() == harmonics);
                REQUIRE(actual->secondary.normDiffL2(expected->secondary) == 0.f);
                REQUIRE(actual->primary.normL2() > 0.f);
            }
        }
        if (factor == 1) {
            std::copy_n(left.begin(), size, base.begin());
        }
        for (int i = 0; i < size; ++i) {
            REQUIRE(left[(size_t) (i * factor)] == Catch::Approx(base[(size_t) i]).margin(1.e-5));
        }
    }
}
