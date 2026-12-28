#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "RealSourceTrace.h"
#include "../../CycleLayerGroups.h"
#include "../../CyclePresetPreparation.h"
#include "../../../Audio/GuideCurveRuntime.h"
#include "../../../Audio/OscillatorLayerState.h"
#include "../../../Util/CycleEnums.h"

namespace RealSourceTestSupport {
    const std::vector<Constant>& integerConstants() {
        using namespace Constants;
        static const std::vector<Constant> values {
                { DocMagicCode, static_cast<int>(0xc0dedbad) },
                { MaxNumVoices, 12 }, { MaxUnisonOrder, 10 }, { MaxDetune, 70 },
                { MaxCyclePeriod, 4096 }, { MaxBufferSize, 8192 },
                { AmpTensionScale, 500 }, { EnvResolution, 128 },
                { ResamplerLatency, 32 }, { FreqTensionScale, 50 },
                { ControllerValueSaturation, 127 } };
        return values;
    }

    const std::vector<Constant>& realConstants() {
        using namespace Constants;
        static const std::vector<Constant> values {
                { WaveshaperPadding, 0.125 }, { IrModellerPadding, 0.0625 },
                { FreqMargin, 0.5 }, { SpectralMargin, 0.05 },
                { GuideCurvePadding, 0.05 }, { MinLineLength, 0.001 },
                { LogFreqTensionScale, 0.5 } };
        return values;
    }

    juce::var captureConfiguration(SingletonRepo& repo) {
        auto result = PresetJson::object();
        const auto& constants = repo.get<AppConstants>("AppConstants");
        juce::Array<juce::var> integers;
        juce::Array<juce::var> reals;
        for (const auto& entry : integerConstants()) {
            const int value = constants.getAppConstant(entry.key);
            REQUIRE(value == static_cast<int>(entry.value));
            integers.add(juce::var(juce::Array<juce::var> { entry.key, value }));
        }
        for (const auto& entry : realConstants()) {
            const double value = constants.getRealAppConstant(entry.key);
            REQUIRE(value == entry.value);
            reals.add(juce::var(juce::Array<juce::var> { entry.key, value }));
        }
        result->setProperty("integers", juce::var(integers));
        result->setProperty("reals", juce::var(reals));
        result->setProperty("settings", repo.get<Settings>("Settings").writeJSON());
        return PresetJson::toVar(result);
    }

    void configureHeadless(SingletonRepo& repo, const juce::var& configuration) {
        auto& constants = repo.get<AppConstants>("AppConstants");
        const auto integers = PresetJson::property(configuration, "integers");
        const auto reals = PresetJson::property(configuration, "reals");
        REQUIRE(integers.getArray() != nullptr);
        REQUIRE(reals.getArray() != nullptr);
        for (const auto& entry : *integers.getArray()) {
            constants.setConstant(static_cast<int>(entry[0]), static_cast<int>(entry[1]));
        }
        for (const auto& entry : *reals.getArray()) {
            constants.setConstant(static_cast<int>(entry[0]), double(entry[1]));
        }
        auto& settings = repo.get<Settings>("Settings");
        settings.initialiseSettings();
        using namespace DocSettings;
        const std::pair<int, const char*> names[] {
                { Declick, "Declick" }, { ControlFreq, "ControlFreq" },
                { SubsampleRend, "SubsampleRend" }, { SubsampleRltm, "SubsampleRltm" },
                { PitchBendRange, "PitchBendRange" }, { DynamicEnvelopes, "DynamicEnvelopes" },
                { ParameterSmoothing, "ParameterSmoothing" },
                { ResamplingAlgoRltm, "ResamplingAlgoRltm" }, { ResamplingAlgoRend, "ResamplingAlgoRend" },
                { OversampleFactorRltm, "OversampleFactorRltm" },
                { OversampleFactorRend, "OversampleFactorRend" }, { TimeSurfaceStyle, "TimeSurfaceStyle" } };
        const auto values = PresetJson::property(configuration, "settings");
        for (const auto& entry : names) {
            settings.addDocumentSetting(entry.first, entry.second,
                                        PresetJson::intProperty(values, entry.second));
        }
        REQUIRE(settings.readJSON(values));
    }

    juce::var section(const juce::var& root, const char* name) {
        return PresetJson::property(PresetJson::property(root, "preset"), name);
    }

    juce::var presetRoot(const char* name) {
        const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(file.existsAsFile());
        return Document::readPresetJSON(file.getFullPathName(), static_cast<int>(0xc0dedbad));
    }

    void prepareSource(SingletonRepo& repo, double sampleRate, int initialModWheelValue) {
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        CyclePresetPreparation preparation(repo);
        preparation.prepareVoices();
        preparation.prepareEffectMeshes(CyclePresetPreparation::MissingEffectMesh::ClearBinding);
        repo.get<AudioHub>("AudioHub").prepareToPlay(blockSize, sampleRate);
        source.prepareToPlay(blockSize, sampleRate);
        source.setRandomSeedForTesting(randomSeed);

        // A genuine initial CC defines the otherwise uninitialized pending ModwRouteAction input.
        REQUIRE(initialModWheelValue >= 0);
        REQUIRE(initialModWheelValue <= 127);
        source.synth.handleController(1, Synthesizer::ModWheel, initialModWheelValue);
        REQUIRE(source.getLastModLevel() == initialModWheelValue / 127.f);
    }

    namespace {
        void addMidi(juce::MidiBuffer& midi, int block) {
            switch (block) {
                case 0: midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.75f), 17); break;
                case 11: midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.5f), 83); break;
                case 20:
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 37);
                    midi.addEvent(juce::MidiMessage::noteOff(1, 64), 121);
                    break;
                case 32: midi.addEvent(juce::MidiMessage::noteOn(1, 67, 0.65f), 19); break;
                case 48: midi.addEvent(juce::MidiMessage::noteOff(1, 67), 77); break;
                default: break;
            }
        }

        void command(SynthAudioSource& source, int block) {
            if (block == 4 || block == 7) {
                source.paramChanged(Synthesizer::SpeedParam, block == 4 ? 0.55f : 0.22f);
                source.paramChanged(Synthesizer::VolumeParam, block == 4 ? 0.35f : 0.65f);
            } else if (block == 9) {
                source.publishVoiceLengthSeconds(0.125f);
            }
        }

        juce::var checkpoint(SynthAudioSource& source, int block) {
            auto result = PresetJson::object();
            result->setProperty("block", block);
            result->setProperty("gain", double(source.getOutputGain()));
            result->setProperty("length", double(source.getVoiceLengthSeconds()));
            result->setProperty("tempoScale", source.getTempoScale());
            result->setProperty("unisonOrder", source.getNumUnisonVoices());
            juce::Array<juce::var> notes;
            for (int index = 0; index < source.synth.getNumVoices(); ++index) {
                notes.add(source.synth.getVoice(index)->getCurrentlyPlayingNote());
            }
            result->setProperty("notes", juce::var(notes));
            return PresetJson::toVar(result);
        }
    }

    juce::var renderTrace(SingletonRepo& repo) {
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        const auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
        const auto availability = layers.availability();
        CycleDsp::SpectralStageCaptureRecorder recorder;
        REQUIRE(recorder.prepare(8192, 0));
        source.setSpectralStageCaptureForTesting(&recorder);
        const auto before = MeshOperationDiagnostics::counts();
        const auto reads = Mesh::getJsonReadCount();
        const auto fills = guides.preparationCount();
        const auto bakes = guides.waveformPreparationCount();
        juce::AudioSampleBuffer audio(2, blockSize);
        juce::MemoryBlock samples;
        samples.ensureSize(static_cast<size_t>(traceBlocks * 2 * blockSize) * sizeof(float));
        juce::MemoryOutputStream stream(samples, false);
        juce::Array<juce::var> checkpoints;
        double energy {};
        double tailEnergy {};
        for (int block = 0; block < traceBlocks; ++block) {
            command(source, block);
            juce::MidiBuffer midi;
            addMidi(midi, block);
            source.processBlock(audio, midi);
            for (int channel = 0; channel < 2; ++channel) {
                const Buffer<float> output(audio, channel);
                const float norm = output.normL2();
                REQUIRE(std::isfinite(norm));
                energy += norm;
                if (block > 48) {
                    tailEnergy += norm;
                }
                REQUIRE(stream.write(output.get(), static_cast<size_t>(blockSize) * sizeof(float)));
            }
            if (block < 12 || block == 20 || block == 32 || block == 48 || block == traceBlocks - 1) {
                checkpoints.add(checkpoint(source, block));
            }
        }
        // Finalize the stream before encoding its external block, not unwritten allocation capacity.
        stream.flush();
        REQUIRE(samples.getSize() == static_cast<size_t>(traceBlocks * 2 * blockSize) * sizeof(float));
        const auto after = MeshOperationDiagnostics::counts();
        source.setSpectralStageCaptureForTesting(nullptr);
        REQUIRE(energy > 0.01);
        REQUIRE(tailEnergy > 0.000001);
        auto result = PresetJson::object();
        juce::Array<juce::var> stages;
        for (int index = 0; index < CycleDsp::SpectralStageCaptureRecorder::stageCount; ++index) {
            const auto* record = recorder.record(static_cast<CycleDsp::SpectralStage>(index), 0);
            if (record != nullptr && record->captured) {
                stages.add(juce::var(juce::Array<juce::var> { index,
                        juce::MemoryBlock(record->primary.get(),
                                static_cast<size_t>(record->primary.size()) * sizeof(float)).toBase64Encoding() }));
            }
        }
        result->setProperty("stages", juce::var(stages));
        result->setProperty("audio", samples.toBase64Encoding());
        result->setProperty("checkpoints", juce::var(checkpoints));
        result->setProperty("energy", energy);
        result->setProperty("tailEnergy", tailEnergy);
        result->setProperty("time", availability.time);
        result->setProperty("magnitude", availability.magnitude);
        result->setProperty("phase", availability.phase);
        result->setProperty("meshCopies", static_cast<int64>(after.deepMeshCopies - before.deepMeshCopies));
        result->setProperty("ownerCopies", static_cast<int64>(after.ownerEntriesCopied - before.ownerEntriesCopied));
        result->setProperty("jsonWrites", static_cast<int64>(after.jsonWrites - before.jsonWrites));
        result->setProperty("xmlWrites", static_cast<int64>(after.xmlWrites - before.xmlWrites));
        result->setProperty("jsonReads", static_cast<int64>(Mesh::getJsonReadCount() - reads));
        result->setProperty("guideFills", static_cast<int64>(guides.preparationCount() - fills));
        result->setProperty("guideBakes", static_cast<int64>(guides.waveformPreparationCount() - bakes));
        return PresetJson::toVar(result);
    }

    juce::var readOracle() {
        const char* path = std::getenv("AMARANTH_REAL_SOURCE_ORACLE");
        if (path == nullptr) {
            SKIP("Set AMARANTH_REAL_SOURCE_ORACLE to the frozen pre-cut full-source oracle");
        }
        const juce::File file(juce::String::fromUTF8(path));
        REQUIRE(file.existsAsFile());
        const auto result = juce::JSON::parse(file);
        REQUIRE(PresetJson::getObject(result) != nullptr);
        return result;
    }

    namespace {
        void requireSameAudio(const juce::var& actual, const juce::var& expected) {
            juce::MemoryBlock actualBytes;
            juce::MemoryBlock expectedBytes;
            REQUIRE(actualBytes.fromBase64Encoding(actual.toString()));
            REQUIRE(expectedBytes.fromBase64Encoding(expected.toString()));
            const auto size = static_cast<size_t>(traceBlocks * 2 * blockSize) * sizeof(float);
            REQUIRE(actualBytes.getSize() == size);
            REQUIRE(expectedBytes.getSize() == size);
            const auto* actualData = static_cast<const unsigned char*>(actualBytes.getData());
            const auto* expectedData = static_cast<const unsigned char*>(expectedBytes.getData());
            const auto mismatch = std::mismatch(actualData, actualData + size, expectedData).first;
            INFO("first differing audio byte=" << mismatch - actualData << " of " << size);
            const bool equal = mismatch == actualData + size;
            REQUIRE(equal);
        }

        bool sameData(const juce::var& actual, const juce::var& expected) {
            if (const auto* entries = actual.getArray()) {
                if (expected.getArray() == nullptr || entries->size() != expected.getArray()->size()) {
                    return false;
                }
                for (int index = 0; index < entries->size(); ++index) {
                    if (!sameData(entries->getReference(index), (*expected.getArray())[index])) {
                        return false;
                    }
                }
                return true;
            }
            if (const auto* object = actual.getDynamicObject()) {
                if (expected.getDynamicObject() == nullptr
                        || object->getProperties().size() != expected.getDynamicObject()->getProperties().size()) {
                    return false;
                }
                const auto& entries = object->getProperties();
                for (int index = 0; index < entries.size(); ++index) {
                    if (!sameData(entries.getValueAt(index), PresetJson::property(expected, entries.getName(index)))) {
                        return false;
                    }
                }
                return true;
            }
            return juce::JSON::toString(actual) == juce::JSON::toString(expected);
        }
    }

    void compareTrace(const juce::var& actual, const juce::var& expected) {
        REQUIRE(PresetJson::getObject(actual) != nullptr);
        REQUIRE(PresetJson::getObject(expected) != nullptr);
        const auto& fields = actual.getDynamicObject()->getProperties();
        REQUIRE(fields.size() == expected.getDynamicObject()->getProperties().size());
        for (int index = 0; index < fields.size(); ++index) {
            const auto name = fields.getName(index);
            INFO("trace field=" << name.toString().toStdString());
            const auto expectedValue = PresetJson::property(expected, name);
            if (name == juce::Identifier("audio")) {
                requireSameAudio(fields.getValueAt(index), expectedValue);
            } else {
                const bool equal = sameData(fields.getValueAt(index), expectedValue);
                REQUIRE(equal);
            }
        }
    }
}
