#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <JuceHeader.h>

#include "Support/CycleTestHarness.h"
#include "../../Audio/ModulationService.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Util/CycleEnums.h"

using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;

namespace {
    using Service = ModulationService;


    struct SourceDelivery {
        float value;
        int voice;
        int output;
        int dimension;
    };

    struct RecordingSourceSink : Service::Sink {
        void deliver(float value, int voice, int output, int dimension) override {
            events.push_back({ value, voice, output, dimension });
            source->deliver(value, voice, output, dimension);
        }

        SynthAudioSource* source {};
        std::vector<SourceDelivery> events;
    };

    void openAuthoredPreset(SingletonRepo& repo, const char* name) {
        const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(preset.existsAsFile());
        REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));
    }

    MeshLibrary::EnvProps& prepareGlobalScratchSource(SingletonRepo& repo) {
        openAuthoredPreset(repo, "31BMI.cyc");
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto* props = library.getEnvProps(LayerGroups::GroupScratch, 0);
        REQUIRE(props != nullptr);
        props->active = true;
        props->global = true;
        props->dynamic = true;
        props->tempoSync = false;
        props->logarithmic = false;
        props->scale = 1;
        source.publishVoiceLengthSeconds(0.25f);
        source.updateGlobality();
        REQUIRE(repo.get<Service>("ModulationService").readJSON(juce::JSON::parse(R"({
            "inputs":[200],"outputs":[500],
            "mappings":[{"in":200,"out":500,"dim":2}],"utilities":[]})")));
        return *props;
    }

    void prepareEnvelopeOracle(EnvRasterizer& oracle, EnvelopeMesh* mesh, bool lowResolution) {
        oracle.setMesh(mesh);
        oracle.setWantOneSamplePerCycle(false);
        oracle.setLowresCurves(lowResolution);
        oracle.renderWaveformOnly(mesh);
        oracle.validateState();
        REQUIRE(oracle.sampler().isSampleable());
        oracle.ensureParamSize(1);
        oracle.setNoteOn();
    }

    void updateEnvelopeOracle(EnvRasterizer& oracle, float blue) {
        oracle.setMorphPosition(MorphPosition(0.0f, 0.0f, blue));
        oracle.renderWaveformOnly(oracle.getCurrentMesh());
        oracle.validateState();
    }

    void prepareLocalEnvelopeAudio(SingletonRepo& repo, int samples) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto& settings = repo.get<Settings>("Settings");
        settings.getDocumentSetting(DocSettings::Declick) = 0;
        settings.getDocumentSetting(DocSettings::OversampleFactorRltm) = 1;
        settings.getDocumentSetting(DocSettings::OversampleFactorRend) = 1;
        for (int groupId : { LayerGroups::GroupPitch, LayerGroups::GroupScratch,
                             LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            for (auto& layer : library.getLayerGroup(groupId).layers) {
                layer.props->active = false;
            }
        }
        for (auto& layer : library.getLayerGroup(LayerGroups::GroupTime).layers) {
            layer.props->active = true;
            layer.props->scratchChan = CommonEnums::Null;
        }
        REQUIRE(library.hasAnyValidLayers(LayerGroups::GroupTime));
        source.getUnison().resetParameters();
        source.unisonOrderChanged();
        source.controlFreqChanged();
        source.publishVoiceLengthSeconds(0.25f);
        source.setEnvelopeMeshes(true);
        source.enablementChanged();
        repo.get<AudioHub>("AudioHub").prepareToPlay(samples, 44100.0);
        source.prepareToPlay(samples, 44100.0);
        REQUIRE(source.getNumUnisonVoices() == 1);
    }

    MeshLibrary::EnvProps& prepareLocalVolumeSource(SingletonRepo& repo, int samples) {
        openAuthoredPreset(repo, "AcidStab.cyc");
        auto* props = repo.get<MeshLibrary>("MeshLibrary").getEnvProps(LayerGroups::GroupVolume, 0);
        REQUIRE(props != nullptr);
        props->active = true;
        props->global = false;
        props->dynamic = true;
        props->tempoSync = false;
        props->logarithmic = false;
        props->scale = 1;
        REQUIRE(repo.get<Service>("ModulationService").readJSON(juce::JSON::parse(R"({
            "inputs":[200],"outputs":[400],
            "mappings":[{"in":200,"out":400,"dim":2}],"utilities":[]})")));
        prepareLocalEnvelopeAudio(repo, samples);
        return *props;
    }

    SynthesizerVoice& startLocalProofVoice(SingletonRepo& repo) {
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto* voice = dynamic_cast<SynthesizerVoice*>(source.synth.getVoice(1));
        REQUIRE(voice != nullptr);
        source.modulationChanged(0.0f, -1, Service::VolEnvId, Service::RedDim);
        source.modulationChanged(0.0f, -1, Service::VolEnvId, Service::BlueDim);
        voice->setRandomSeedForTesting(9321);
        voice->startNote(60, 0.75f, source.synth.getSound(0).get(), 8192);
        return *voice;
    }
}

TEST_CASE("Explicit audio owner advancement renders the authored smoothed envelope without restarting playback",
          "[cycle][modulation][modulation-envelope][envelope-update][envelope-effect][audio]") {
    struct Fixture {
        const char* preset;
        int group;
        bool local;
    };
    const Fixture fixtures[] {
        { "31BMI.cyc", LayerGroups::GroupScratch, false },
        { "AcidStab.cyc", LayerGroups::GroupVolume, true }
    };
    struct Movement {
        float target;
        int sampleDelta;
        float expectedCurrent;
    };
    // Default smoothing has a 128-sample half-life; these coordinates are exact.
    const Movement movements[] {
        { 0.75f, 128, 0.375f },
        { 0.25f, 256, 0.28125f }
    };

    for (const auto& fixture : fixtures) {
        DYNAMIC_SECTION("standalone renderer " << fixture.preset) {
            CycleTestHarness harness;
            auto& repo = harness.getRepo();
            ScopedPresetLoadSuppression suppression(repo);
            openAuthoredPreset(repo, fixture.preset);
            auto& library = repo.get<MeshLibrary>("MeshLibrary");
            auto& provider = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
            auto* mesh = library.getEnvMesh(fixture.group, 0);
            auto* props = library.getEnvProps(fixture.group, 0);
            REQUIRE(mesh != nullptr);
            REQUIRE(props != nullptr);
            props->scale = 1;
            props->tempoSync = false;
            props->logarithmic = false;
            EnvRasterizer actual(&provider, "DirectUpdateValue");
            EnvRasterizer baseline(&provider, "UnchangedDirectEnvelope");
            EnvRasterizer explicitPosition(&provider, "ExplicitMorphPosition");
            for (auto* renderer : { &actual, &baseline, &explicitPosition }) {
                renderer->setCalcDepthDimensions(!fixture.local);
                renderer->setToOverrideDim(fixture.local);
                prepareEnvelopeOracle(*renderer, mesh, !fixture.local);
            }
            constexpr double delta = 1.0 / (44100.0 * 0.25);
            constexpr int voice = EnvRasterizer::headUnisonIndex;
            int samplesPlayed = 0;
            for (const auto& movement : movements) {
                INFO("blue target=" << movement.target << " sample delta=" << movement.sampleDelta
                        << " samples already played=" << samplesPlayed);
                auto& morph = actual.getMorphPosition();
                const float previousCurrent = morph.blue.getCurrentValue();
                actual.updateValue(CycleDsp::ModulationIds::BlueDim, movement.target);
                REQUIRE(morph.blue.getTargetValue() == movement.target);
                REQUIRE(morph.blue.getCurrentValue() == previousCurrent);

                // This explicitly simulates the owner, not source/voice integration advancement.
                morph.update(movement.sampleDelta);
                REQUIRE(morph.blue.getCurrentValue() == movement.expectedCurrent);
                REQUIRE(morph.blue.getTargetValue() == movement.target);
                actual.renderWaveformOnly(mesh);
                actual.validateState();
                REQUIRE(actual.sampler().isSampleable());
                updateEnvelopeOracle(explicitPosition, movement.expectedCurrent);
                REQUIRE(explicitPosition.sampler().isSampleable());

                REQUIRE(actual.renderToBuffer(movement.sampleDelta, delta, voice, *props, 1.0f));
                REQUIRE(baseline.renderToBuffer(movement.sampleDelta, delta, voice, *props, 1.0f));

                // Compare the elapsed-time suffix of a fresh oracle render, not a restarted block.
                explicitPosition.setNoteOn();
                REQUIRE(explicitPosition.renderToBuffer(
                        samplesPlayed + movement.sampleDelta, delta, voice, *props, 1.0f));
                const auto actualBlock = actual.getRenderBuffer();
                const auto expectedBlock = explicitPosition.getRenderBuffer().section(
                        samplesPlayed, movement.sampleDelta);
                const auto baselineBlock = baseline.getRenderBuffer();
                REQUIRE(actualBlock.size() == movement.sampleDelta);
                REQUIRE(baselineBlock.size() == movement.sampleDelta);
                REQUIRE(actualBlock.normL2() > 1.0e-5f);
                REQUIRE(expectedBlock.normL2() > 1.0e-5f);
                INFO("smoothed oracle error=" << actualBlock.normDiffL2(expectedBlock)
                        << " unchanged envelope error=" << actualBlock.normDiffL2(baselineBlock));
                REQUIRE(expectedBlock.normDiffL2(baselineBlock) > 1.0e-3f);
                REQUIRE(actualBlock.normDiffL2(baselineBlock) > 1.0e-3f);
                REQUIRE(actualBlock.normDiffL2(expectedBlock) < 1.0e-5f);
                REQUIRE(morph.blue.getCurrentValue() == movement.expectedCurrent);
                samplesPlayed += movement.sampleDelta;
            }
        }
    }
}

TEST_CASE("Envelope service delivery matches the direct authoritative source for identical sequences",
          "[cycle][modulation][modulation-envelope][envelope-parity][audio]") {
    for (bool globalScratch : { true, false }) {
        DYNAMIC_SECTION((globalScratch ? "global scratch source parity" : "local volume source parity")) {
            RecordingSourceSink sink;
            CycleTestHarness routedHarness;
            CycleTestHarness directHarness;
            auto& routedRepo = routedHarness.getRepo();
            auto& directRepo = directHarness.getRepo();
            ScopedPresetLoadSuppression routedSuppression(routedRepo);
            ScopedPresetLoadSuppression directSuppression(directRepo);
            constexpr int samples = 256;
            for (auto* repo : { &routedRepo, &directRepo }) {
                if (globalScratch) {
                    prepareGlobalScratchSource(*repo);
                } else {
                    prepareLocalVolumeSource(*repo, samples);
                    startLocalProofVoice(*repo);
                }
            }
            auto& routedSource = routedRepo.get<SynthAudioSource>("SynthAudioSource");
            auto& directSource = directRepo.get<SynthAudioSource>("SynthAudioSource");
            auto& service = routedRepo.get<Service>("ModulationService");
            sink.source = &routedSource;
            service.bindSink(sink, routedSource.getLock());
            const int output = globalScratch ? Service::ScratchEnvId : Service::VolEnvId;
            const int targetedVoice = globalScratch ? 0 : 1;
            juce::AudioBuffer<float> routedAudio(2, samples);
            juce::AudioBuffer<float> directAudio(2, samples);

            for (const auto [blue, voice] : { std::pair { 0.0f, targetedVoice },
                                             std::pair { 0.875f, targetedVoice },
                                             std::pair { 0.75f, -1 }, std::pair { 0.25f, -1 } }) {
                INFO("authoritative source parity global=" << globalScratch
                        << " blue=" << blue << " voice=" << voice);
                sink.events.clear();
                REQUIRE(service.route(blue, Service::Utility, voice).deliveries == 1);
                REQUIRE(sink.events.size() == 1);
                REQUIRE(sink.events[0].value == blue);
                REQUIRE(sink.events[0].voice == voice);
                REQUIRE(sink.events[0].output == output);
                REQUIRE(sink.events[0].dimension == Service::BlueDim);
                directSource.modulationChanged(blue, voice, output, Service::BlueDim);
                if (globalScratch) {
                    routedSource.renderGlobalEnvs(samples);
                    directSource.renderGlobalEnvs(samples);
                    const auto actual = routedSource.getScratchBuffer(0);
                    const auto expected = directSource.getScratchBuffer(0);
                    REQUIRE(actual.size() == samples);
                    REQUIRE(expected.size() == samples);
                    REQUIRE(actual.normL2() > 1.0e-5f);
                    REQUIRE(actual.normDiffL2(expected) < 1.0e-5f);
                } else {
                    routedAudio.clear();
                    directAudio.clear();
                    routedSource.synth.getVoice(1)->renderNextBlock(routedAudio, 0, samples);
                    directSource.synth.getVoice(1)->renderNextBlock(directAudio, 0, samples);
                    for (int channel = 0; channel < 2; ++channel) {
                        INFO("source parity audio channel=" << channel);
                        const Buffer<float> actual(routedAudio, channel);
                        const Buffer<float> expected(directAudio, channel);
                        REQUIRE(actual.normL2() > 1.0e-5f);
                        REQUIRE(actual.normDiffL2(expected) < 1.0e-4f);
                    }
                }
            }
            routedSource.allNotesOff();
            directSource.allNotesOff();
        }
    }
}
