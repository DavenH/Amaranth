#include <cmath>
#include <cstdlib>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../../Audio/ModulationService.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

class OscillatorLayerProofAccess {
public:
    static void render(VisualDsp& visual) {
        visual.rasterizeAllEnvs(4);
        visual.prepareStage(VisualDsp::TimeStage, { 4 });
        visual.prepareStage(VisualDsp::EnvStage, { 4 });
        visual.prepareStage(VisualDsp::FFTStage, { 4 });
    }
};

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;
    using juce::Array;
    using juce::String;
    using juce::var;
    constexpr int timeGroup = LayerGroups::GroupTime;
    constexpr int magnGroup = LayerGroups::GroupSpect;
    constexpr int phaseGroup = LayerGroups::GroupPhase;
    constexpr int blockSize = 256;

    struct Fixture {
        Fixture() :
                repo        (harness.getRepo())
            ,   suppression (repo)
            ,   library     (repo.get<MeshLibrary>("MeshLibrary"))
            ,   source      (repo.get<SynthAudioSource>("SynthAudioSource"))
            ,   waveform    (repo.get<Waveform3D>("Waveform3D"))
            ,   spectrum    (repo.get<Spectrum3D>("Spectrum3D"))
            ,   visual      (repo.get<VisualDsp>("VisualDsp"))
            ,   settings    (repo.get<Settings>("Settings")) {
        }

        void load() {
            const juce::File file(String(CYCLE_SOURCE_DIR) + "/content/presets/AcidStab.cyc");
            REQUIRE(repo.get<Document>("Document").open(file.getFullPathName()));
            for (int group : { timeGroup, magnGroup, phaseGroup }) {
                while (library.getLayerGroup(group).size() > 1) {
                    library.removeLayerKeepingOne(group, library.getLayerGroup(group).size() - 1);
                }
                auto& layer = library.getLayer(group, 0);
                if (!layer.mesh->hasEnoughCubesForCrossSection()) {
                    // Reuse the preset's actual cyclic geometry as an authored spectral operand.
                    layer.mesh->deepCopy(library.getMesh(timeGroup, 0));
                }
                REQUIRE(layer.mesh->hasEnoughCubesForCrossSection());
                layer.props->active = group == timeGroup;
                layer.props->scratchChan = CommonEnums::Null;
                layer.props->pan.setValueDirect(0.5f);
                layer.props->range = 0.5f;
                layer.props->mode = 0;
                for (auto& position : layer.props->pos) {
                    position = MorphPosition(0.f, 0.5f, 0.5f);
                }
            }
            for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
                for (auto& layer : library.getLayerGroup(group).layers) {
                    layer.props->active = false;
                }
            }
            settings.getDocumentSetting(DocSettings::Declick) = 0;
            settings.getDocumentSetting(DocSettings::OversampleFactorRltm) = 1;
            settings.getDocumentSetting(DocSettings::OversampleFactorRend) = 1;
            settings.getGlobalSetting(AppSettings::DrawWave) = false;
            settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = Vertex::Time;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostSpectrum;
            REQUIRE(repo.get<ModulationService>("ModulationService").readJSON(juce::JSON::parse(
                    R"({"inputs":[200],"outputs":[400],"mappings":[],"utilities":[]})")));
            source.getUnison().resetParameters();
            source.unisonOrderChanged();
            source.controlFreqChanged();
            source.publishVoiceLengthSeconds(0.25f);
            source.setEnvelopeMeshes(true);
            source.updateGlobality();
            source.enablementChanged();
            source.prepNewVoice();
            repo.get<AudioHub>("AudioHub").prepareToPlay(blockSize, 44100.0);
            source.prepareToPlay(blockSize, 44100.0);
            source.doAudioThreadUpdates();
            for (int index = 0; index < source.synth.getNumVoices(); ++index) {
                source.synth.getVoice(index)->controllerMoved(Synthesizer::OctaveParam, 0);
            }
            source.setRandomSeedForTesting(9321);
        }

        CycleTestHarness harness;
        SingletonRepo& repo;
        ScopedPresetLoadSuppression suppression;
        MeshLibrary& library;
        SynthAudioSource& source;
        Waveform3D& waveform;
        Spectrum3D& spectrum;
        VisualDsp& visual;
        Settings& settings;
    };

    var samples(Buffer<float> values) {
        REQUIRE(std::isfinite(values.normL2()));
        Array<var> result;
        for (float value : values) {
            result.add(double(value));
        }
        return var(result);
    }

    var columns(const std::vector<Column>& values) {
        Array<var> result;
        for (const auto& column : values) {
            auto record = PresetJson::object();
            record->setProperty("key", column.midiKey);
            record->setProperty("x", double(column.x));
            record->setProperty("samples", samples(column));
            result.add(PresetJson::toVar(record));
        }
        return var(result);
    }

    var decisions(Fixture& fixture) {
        const auto available = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
        Array<var> result {
                available.time,
                available.magnitude,
                available.phase,
                fixture.waveform.getNumActiveLayers()
        };
        for (bool magnitude : { true, false }) {
            fixture.settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) = magnitude;
            result.add(fixture.spectrum.getNumActiveLayers());
        }
        for (int stage : { ViewStages::PreProcessing, ViewStages::PostEnvelopes,
                           ViewStages::PostSpectrum, ViewStages::PostFX }) {
            fixture.settings.getGlobalSetting(AppSettings::ViewStage) = stage;
            result.add(fixture.waveform.shouldDrawGrid());
        }
        fixture.settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostSpectrum;
        fixture.settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) = true;
        return var(result);
    }

    var decisionMatrix() {
        Fixture fixture;
        Array<var> result;
        for (int geometry = 0; geometry < 27; ++geometry) {
            int counts = geometry;
            for (int group : { timeGroup, magnGroup, phaseGroup }) {
                auto* mesh = fixture.library.getMesh(group, 0);
                REQUIRE(mesh->getNumCubes() <= 2);
                // These slots are cardinality facts only; no renderer sees the matrix meshes.
                mesh->getCubes().resize(counts % 3, nullptr);
                counts /= 3;
            }
            for (int active = 0; active < 8; ++active) {
                fixture.library.getProps(timeGroup, 0)->active = (active & 1) != 0;
                fixture.library.getProps(magnGroup, 0)->active = (active & 2) != 0;
                fixture.library.getProps(phaseGroup, 0)->active = (active & 4) != 0;
                for (int mode : { -1, 0, 1, 7 }) {
                    fixture.library.getProps(magnGroup, 0)->mode = mode;
                    result.add(decisions(fixture));
                }
            }
        }
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            fixture.library.getMesh(group, 0)->getCubes().clear();
        }
        return var(result);
    }

    void capture(PresetJson::Object& phases, const String& name, Fixture& fixture) {
        INFO("Oscillator layer phase=" << name.toStdString());
        auto phase = PresetJson::object();
        phase->setProperty("decisions", decisions(fixture));
        // The original post-envelope path retains uninitialized/stale time columns when time is absent.
        // Inspect its defined pre-processing product instead; do not repair production rendering here.
        const int stage = fixture.library.hasAnyValidLayers(timeGroup)
                ? ViewStages::PostSpectrum : ViewStages::PreProcessing;
        fixture.settings.getGlobalSetting(AppSettings::ViewStage) = stage;
        phase->setProperty("viewStage", stage);
        OscillatorLayerProofAccess::render(fixture.visual);
        phase->setProperty("time", columns(fixture.visual.getTimeColumns()));
        phase->setProperty("magnitude", columns(fixture.visual.getFreqColumns()));
        fixture.settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) = false;
        phase->setProperty("phase", columns(fixture.visual.getFreqColumns()));
        fixture.settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) = true;
        Array<var> blocks;
        CycleDsp::SpectralStageCaptureRecorder recorder;
        REQUIRE(recorder.prepare(8192, 0));
        fixture.source.setSpectralStageCaptureForTesting(&recorder);
        for (int block = 0; block < 4; ++block) {
            juce::AudioSampleBuffer audio(2, blockSize);
            audio.clear();
            juce::MidiBuffer midi;
            fixture.source.synth.renderNextBlock(audio, midi, 0, blockSize);
            for (int channel = 0; channel < 2; ++channel) {
                blocks.add(samples(Buffer<float>(audio, channel)));
            }
        }
        fixture.source.setSpectralStageCaptureForTesting(nullptr);
        phase->setProperty("audio", var(blocks));
        Array<var> stages;
        for (int stage = 0; stage < CycleDsp::SpectralStageCaptureRecorder::stageCount; ++stage) {
            const auto* record = recorder.record(static_cast<CycleDsp::SpectralStage>(stage), 0);
            if (record != nullptr && record->captured) {
                auto data = PresetJson::object();
                data->setProperty("stage", stage);
                data->setProperty("primary", samples(record->primary));
                data->setProperty("secondary", samples(record->secondary));
                stages.add(PresetJson::toVar(data));
            }
        }
        phase->setProperty("stages", var(stages));
        int activeVoices = 0;
        for (int index = 0; index < fixture.source.synth.getNumVoices(); ++index) {
            activeVoices += fixture.source.synth.getVoice(index)->isVoiceActive() ? 1 : 0;
        }
        phase->setProperty("activeVoices", activeVoices);
        phases->setProperty(name, PresetJson::toVar(phase));
    }

    void captureTransitions(PresetJson::Object& phases) {
        Fixture fixture;
        fixture.load();
        fixture.source.synth.noteOn(1, 60, 0.75f);
        capture(phases, "time/note-on", fixture);
        fixture.spectrum.triggerButton(CycleTour::IdBttnEnable);
        capture(phases, "magnitude/additive-while-held", fixture);
        fixture.spectrum.triggerButton(CycleTour::IdBttnModeFilter);
        capture(phases, "magnitude/filter-while-held", fixture);
        fixture.spectrum.triggerButton(CycleTour::IdBttnModeAdditive);
        capture(phases, "magnitude/additive-return", fixture);
        fixture.waveform.triggerButton(CycleTour::IdBttnEnable);
        capture(phases, "magnitude/additive-without-time", fixture);
        fixture.spectrum.modeChanged(false, false);
        fixture.spectrum.triggerButton(CycleTour::IdBttnEnable);
        capture(phases, "phase/with-additive", fixture);
        fixture.spectrum.modeChanged(true, false);
        fixture.spectrum.triggerButton(CycleTour::IdBttnModeFilter);
        capture(phases, "phase/alone-stops-note", fixture);
        fixture.waveform.triggerButton(CycleTour::IdBttnEnable);
        fixture.source.synth.noteOn(1, 60, 0.75f);
        capture(phases, "time/restart-with-filter-and-phase", fixture);
        fixture.spectrum.triggerButton(CycleTour::IdBttnEnable);
        fixture.spectrum.modeChanged(false, false);
        fixture.spectrum.triggerButton(CycleTour::IdBttnEnable);
        fixture.spectrum.modeChanged(true, false);
        capture(phases, "time/return-to-unison", fixture);
        fixture.source.allNotesOff();
    }

    void captureFreshNotes(PresetJson::Object& phases) {
        for (int configuration = 0; configuration < 8; ++configuration) {
            // Original fresh additive/no-time audio is nondeterministic (see the layer TDD).
            // Its eligibility remains in the complete matrix; do not freeze undefined sample bytes.
            if (configuration == 2 || configuration == 6) {
                continue;
            }
            Fixture fixture;
            fixture.load();
            fixture.library.getProps(timeGroup, 0)->active = (configuration & 1) != 0;
            fixture.library.getProps(magnGroup, 0)->active = (configuration & 2) != 0;
            fixture.library.getProps(phaseGroup, 0)->active = (configuration & 4) != 0;
            fixture.source.enablementChanged();
            fixture.source.synth.noteOn(1, 60, 0.75f);
            capture(phases, "fresh/additive-" + String(configuration), fixture);
            fixture.source.allNotesOff();
        }
        Fixture fixture;
        fixture.load();
        fixture.library.getProps(magnGroup, 0)->active = true;
        fixture.library.getProps(magnGroup, 0)->mode = 1;
        fixture.source.enablementChanged();
        fixture.source.synth.noteOn(1, 60, 0.75f);
        capture(phases, "fresh/filter-with-time", fixture);
        fixture.source.allNotesOff();
    }

    bool audible(const var& phase) {
        const auto blocks = PresetJson::property(phase, "audio");
        for (const auto& block : *blocks.getArray()) {
            for (const auto& sample : *block.getArray()) {
                const double value = double(sample);
                if (value > 0.0001 || value < -0.0001) {
                    return true;
                }
            }
        }
        return false;
    }

    void requireObservableProducts(const var& proof) {
        const auto time = PresetJson::property(proof, "time/note-on");
        const auto filtered = PresetJson::property(proof, "magnitude/additive-while-held");
        const auto restart = PresetJson::property(proof, "time/restart-with-filter-and-phase");
        const auto stopped = PresetJson::property(proof, "phase/alone-stops-note");
        REQUIRE(audible(time));
        REQUIRE(audible(filtered));
        REQUIRE(audible(restart));
        REQUIRE_FALSE(audible(stopped));
        REQUIRE(int(PresetJson::property(stopped, "activeVoices")) == 0);
        REQUIRE(PresetJson::property(time, "stages").getArray()->isEmpty());
        REQUIRE_FALSE(PresetJson::property(filtered, "stages").getArray()->isEmpty());
        REQUIRE(PresetJson::property(proof, "time/return-to-unison")
                        .getDynamicObject()->getProperty("stages").getArray()->isEmpty());
        REQUIRE(PresetJson::property(time, "time").getArray()->size() == 4);
        REQUIRE(PresetJson::property(time, "magnitude").getArray()->size() == 4);
        REQUIRE(JSON::toString(PresetJson::property(time, "audio"))
                != JSON::toString(PresetJson::property(filtered, "audio")));
        REQUIRE(JSON::toString(PresetJson::property(time, "magnitude"))
                != JSON::toString(PresetJson::property(filtered, "magnitude")));
        REQUIRE(PresetJson::property(proof, "magnitude/additive-without-time")
                        .getDynamicObject()->getProperty("time").getArray()->isEmpty());
    }

    var captureProof() {
        auto phases = PresetJson::object();
        phases->setProperty("decision-matrix", decisionMatrix());
        captureTransitions(phases);
        captureFreshNotes(phases);
        return PresetJson::toVar(phases);
    }

    void compareAndWriteProof(const var& proof, const char* referencePath) {
        const juce::File referenceFile(String::fromUTF8(referencePath));
        REQUIRE(referenceFile.existsAsFile());
        const auto reference = juce::JSON::parse(referenceFile);
        REQUIRE(reference.getDynamicObject() != nullptr);
        const auto& phases = proof.getDynamicObject()->getProperties();
        REQUIRE(reference.getDynamicObject()->getProperties().size() == phases.size());
        for (int index = 0; index < phases.size(); ++index) {
            const auto name = phases.getName(index);
            INFO("Frozen layer phase=" << name.toString().toStdString());
            REQUIRE(juce::JSON::toString(PresetJson::property(reference, name))
                    == juce::JSON::toString(phases.getValueAt(index)));
        }
        if (const char* path = std::getenv("AMARANTH_LAYER_PROOF")) {
            const juce::File file(String::fromUTF8(path));
            REQUIRE_FALSE(file.existsAsFile());
            REQUIRE(file.replaceWithText(juce::JSON::toString(proof)));
        }
    }
}

TEST_CASE("Layer decisions and held-note audio column transitions preserve observable products",
          "[cycle][oscillator-layer][oscillator-layer-semantic]") {
    requireObservableProducts(captureProof());
}

TEST_CASE("Original layer decisions and held-note audio column transitions match the frozen oracle",
          "[cycle][oscillator-layer-proof][parity]") {
    const char* referencePath = std::getenv("AMARANTH_LAYER_REFERENCE");
    if (referencePath == nullptr || referencePath[0] == '\0') {
        SKIP("Exact layer parity requires AMARANTH_LAYER_REFERENCE pointing to the frozen original artifact");
    }
    compareAndWriteProof(captureProof(), referencePath);
}

TEST_CASE("Engine layer commands update real columns and recreated control state without guide preparation",
          "[cycle][oscillator-layer][integration][complexity]") {
    for (int unrelated : { 0, 64 }) {
        Fixture fixture;
        fixture.load();
        for (int index = 0; index < unrelated; ++index) {
            fixture.library.addLayer(LayerGroups::GroupGuideCurve);
        }
        auto& owner = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState");
        auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        auto* enable = dynamic_cast<IconButton*>(fixture.waveform.getComponent(CycleTour::TargLayerEnable));
        REQUIRE(enable != nullptr);
        const auto fills = guides.preparationCount();
        const auto bakes = guides.waveformPreparationCount();
        auto* layers = fixture.library.getLayerGroup(timeGroup).layers.data();
        auto* mesh = fixture.library.getMesh(timeGroup, 0);
        OscillatorLayerProofAccess::render(fixture.visual);
        const auto original = columns(fixture.visual.getTimeColumns());
        for (int update = 0; update < 2; ++update) {
            REQUIRE(owner.setActive(timeGroup, 0, false));
            fixture.source.enablementChanged();
            fixture.settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PreProcessing;
            OscillatorLayerProofAccess::render(fixture.visual);
            CHECK(fixture.visual.getTimeColumns().empty());
            fixture.waveform.reconcileLoadedState();
            CHECK_FALSE(enable->isHighlit());
            REQUIRE(owner.setActive(timeGroup, 0, true));
            fixture.source.enablementChanged();
            fixture.settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostSpectrum;
            OscillatorLayerProofAccess::render(fixture.visual);
            CHECK(JSON::toString(columns(fixture.visual.getTimeColumns())) == JSON::toString(original));
            fixture.waveform.reconcileLoadedState();
            CHECK(enable->isHighlit());
        }
        CHECK(fixture.library.getLayerGroup(timeGroup).layers.data() == layers);
        CHECK(fixture.library.getMesh(timeGroup, 0) == mesh);
        CHECK(guides.preparationCount() == fills);
        CHECK(guides.waveformPreparationCount() == bakes);
    }
}
