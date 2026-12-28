#include <cmath>

#include <catch2/catch_test_macros.hpp>

#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "OscillatorDocumentTrace.h"
#include "Audio/GuideCurveRuntime.h"

namespace OscillatorDocumentTestSupport {
    void ControllerLog::clear() {
        count = 0;
        block = -1;
    }

    juce::var ControllerLog::writeJSON() const {
        juce::Array<juce::var> result;
        for (int index = 0; index < count; ++index) {
            const auto& event = events[static_cast<size_t>(index)];
            auto item = PresetJson::object();
            item->setProperty("block", event.block);
            item->setProperty("controller", event.controller);
            item->setProperty("value", event.value);
            item->setProperty("lengthAtDispatch", double(event.lengthAtDispatch));
            item->setProperty("gainAtDispatch", double(event.gainAtDispatch));
            result.add(PresetJson::toVar(item));
        }
        return juce::var(result);
    }

    ControllerObservingVoice::ControllerObservingVoice(SingletonRepo& repo, ControllerLog& log) :
            SynthesizerVoice (0, &repo)
        ,   log              (log) {
    }

    void ControllerObservingVoice::controllerMoved(int controller, int value) {
        REQUIRE(log.count < static_cast<int>(log.events.size()));
        auto& source = getSingletonRepo()->get<SynthAudioSource>("SynthAudioSource");
        log.events[static_cast<size_t>(log.count++)] = {
                log.block, controller, value, source.getVoiceLengthSeconds(), source.getOutputGain() };
        SynthesizerVoice::controllerMoved(controller, value);
    }

    juce::var sourceState(SynthAudioSource& source) {
        auto result = PresetJson::object();
        result->setProperty("gain", double(source.getOutputGain()));
        result->setProperty("length", double(source.getVoiceLengthSeconds()));
        result->setProperty("tempoScale", source.getTempoScale());
        result->setProperty("seedSalt", source.getVoiceSeedSalt());
        result->setProperty("unisonOrderTarget", source.getUnison().getOrder(false));
        juce::Array<juce::var> notes;
        for (int index = 0; index < source.synth.getNumVoices(); ++index) {
            notes.add(source.synth.getVoice(index)->getCurrentlyPlayingNote());
        }
        result->setProperty("notes", juce::var(notes));
        return PresetJson::toVar(result);
    }

    namespace {
        void addMidi(juce::MidiBuffer& midi, int block) {
            switch (block) {
                case 0:
                    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.75f), 17);
                    break;
                case 11:
                    midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.5f), 83);
                    break;
                case 20:
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 37);
                    midi.addEvent(juce::MidiMessage::noteOff(1, 64), 121);
                    break;
                case 32:
                    midi.addEvent(juce::MidiMessage::noteOn(1, 67, 0.65f), 19);
                    break;
                case 48:
                    midi.addEvent(juce::MidiMessage::noteOff(1, 67), 77);
                    break;
                default:
                    break;
            }
        }

        juce::var capturedStages(const CycleDsp::SpectralStageCaptureRecorder& recorder) {
            juce::Array<juce::var> result;
            for (int index = 0; index < CycleDsp::SpectralStageCaptureRecorder::stageCount; ++index) {
                const auto* record = recorder.record(static_cast<CycleDsp::SpectralStage>(index), 0);
                if (record != nullptr && record->captured) {
                    const juce::MemoryBlock samples(record->primary.get(),
                            static_cast<size_t>(record->primary.size()) * sizeof(float));
                    result.add(juce::var(juce::Array<juce::var> { index, samples.toBase64Encoding() }));
                }
            }
            return juce::var(result);
        }
    }

    juce::var renderSourceTrace(SingletonRepo& repo, ControllerLog& controllers,
                               const ControllerObservingVoice& observer,
                               const std::function<void(int)>& command,
                               const std::function<juce::var(int)>& checkpoint) {
        using namespace RealSourceTestSupport;
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        CycleDsp::SpectralStageCaptureRecorder recorder;
        REQUIRE(recorder.prepare(8192, 0));
        source.setSpectralStageCaptureForTesting(&recorder);
        const auto before = MeshOperationDiagnostics::counts();
        const auto reads = Mesh::getJsonReadCount();
        const auto fills = guides.preparationCount();
        const auto bakes = guides.waveformPreparationCount();
        juce::AudioSampleBuffer audio(2, blockSize);
        juce::MemoryBlock samples;
        juce::MemoryOutputStream stream(samples, false);
        juce::Array<juce::var> checkpoints;
        double energy {};
        double tailEnergy {};
        for (int block = 0; block < traceBlocks; ++block) {
            controllers.block = block;
            command(block);
            juce::MidiBuffer midi;
            addMidi(midi, block);
            source.processBlock(audio, midi);
            REQUIRE_FALSE(observer.isVoiceActive());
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
            if (block <= 16 || block == 20 || block == 24 || block == 32
                    || block == 48 || block == traceBlocks - 1) {
                checkpoints.add(checkpoint(block));
            }
        }
        stream.flush();
        REQUIRE(samples.getSize() == static_cast<size_t>(traceBlocks * 2 * blockSize) * sizeof(float));
        const auto after = MeshOperationDiagnostics::counts();
        source.setSpectralStageCaptureForTesting(nullptr);
        REQUIRE(energy > 0.01);
        REQUIRE(tailEnergy > 0.000001);
        auto result = PresetJson::object();
        result->setProperty("audio", samples.toBase64Encoding());
        result->setProperty("stages", capturedStages(recorder));
        result->setProperty("checkpoints", juce::var(checkpoints));
        result->setProperty("controllers", controllers.writeJSON());
        result->setProperty("energy", energy);
        result->setProperty("tailEnergy", tailEnergy);
        result->setProperty("meshCopies", static_cast<int64>(after.deepMeshCopies - before.deepMeshCopies));
        result->setProperty("ownerCopies", static_cast<int64>(after.ownerEntriesCopied - before.ownerEntriesCopied));
        result->setProperty("jsonWrites", static_cast<int64>(after.jsonWrites - before.jsonWrites));
        result->setProperty("xmlWrites", static_cast<int64>(after.xmlWrites - before.xmlWrites));
        result->setProperty("jsonReads", static_cast<int64>(Mesh::getJsonReadCount() - reads));
        result->setProperty("guideFills", static_cast<int64>(guides.preparationCount() - fills));
        result->setProperty("guideBakes", static_cast<int64>(guides.waveformPreparationCount() - bakes));
        return PresetJson::toVar(result);
    }
}
