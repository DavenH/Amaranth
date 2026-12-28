#pragma once

#include <catch2/catch_test_macros.hpp>

#include <memory>

#include <App/AppConstants.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Curve/Curve.h>

#include "../../MeshDefaults.h"
#include "../../../Audio/Effects/IrModeller.h"
#include "../../../Util/CycleEnums.h"

namespace IrModellerTestSupport {
    struct CurveScope {
        CurveScope() : ownsTable(Curve::table == nullptr) {
            if (ownsTable) {
                Curve::calcTable();
            }
        }

        ~CurveScope() {
            if (ownsTable) {
                Curve::deleteTable();
            }
        }

        bool ownsTable;
    };

    struct OwnedMesh : Mesh {
        ~OwnedMesh() override { destroy(); }
    };

    struct HeadlessIrModeller {
        HeadlessIrModeller() {
            repo.addExternal(&constants);
            repo.addExternal(&watcher);
            repo.addExternal(&library);
            constants.setConstant(Constants::IrModellerPadding, CycleDsp::irDomainPadding);
            for (int group = 0; group <= LayerGroups::GroupIrModeller; ++group) {
                library.addGroup(MeshLibrary::TypeMesh);
            }
            library.addLayer(LayerGroups::GroupIrModeller);
            effect.init();
            effect.bufferSizeChanged(blockSize);
        }

        void applyDefaultMesh() {
            auto* mesh = library.getCurrentMesh(LayerGroups::GroupIrModeller);
            MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupIrModeller, mesh);
            effect.setMeshAndUpdate(mesh);
        }

        void applyDisplayedDefaults() {
            REQUIRE(effect.parameters().readJSON(effect.parameters().writeJSON()));
        }

        CurveScope curves;
        SingletonRepo repo;
        AppConstants constants { &repo };
        EditWatcher watcher { &repo };
        MeshLibrary library { &repo };
        IrModeller effect { &repo };
        int blockSize { 128 };
    };

    inline juce::var floatBytes(Buffer<float> values) {
        auto result = PresetJson::object();
        result->setProperty("samples", values.size());
        const juce::MemoryBlock bytes(values.get(), static_cast<size_t>(values.size()) * sizeof(float));
        result->setProperty("nativeFloat32", bytes.toBase64Encoding());
        return PresetJson::toVar(result);
    }

    inline juce::File writeKnownWave(const juce::File& directory, const char* filename, bool stereo) {
        const juce::File file = directory.getChildFile(filename);
        REQUIRE((file.deleteFile() || !file.existsAsFile()));
        juce::AudioSampleBuffer input(stereo ? 2 : 1, stereo ? 2048 : 512);
        input.clear();
        input.setSample(0, 0, 0.25f);
        if (stereo) {
            input.setSample(0, 160, 0.5f);
            input.setSample(0, 399, -0.125f);
            input.setSample(1, 10, -0.25f);
            input.setSample(1, 600, 0.75f);
        } else {
            input.setSample(0, 100, -0.5f);
        }
        juce::WavAudioFormat format;
        std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
        REQUIRE(stream != nullptr);
        std::unique_ptr<juce::AudioFormatWriter> writer(
                format.createWriterFor(stream.release(), 48000.0, input.getNumChannels(), 16, {}, 0));
        REQUIRE(writer != nullptr);
        REQUIRE(writer->writeFromAudioSampleBuffer(input, 0, input.getNumSamples()));
        return file;
    }

    inline juce::File writeShortImpulseWave() {
        const juce::File directory = juce::File(juce::String(CYCLE_SOURCE_DIR))
                .getParentDirectory().getChildFile("build");
        const juce::File file = directory.getChildFile("ir-modeller-short-impulse.wav");
        REQUIRE((file.deleteFile() || !file.existsAsFile()));
        juce::AudioSampleBuffer input(1, 512);
        input.clear();
        input.setSample(0, 0, 0.25f);
        input.setSample(0, 16, -0.5f);
        juce::WavAudioFormat format;
        std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
        REQUIRE(stream != nullptr);
        std::unique_ptr<juce::AudioFormatWriter> writer(
                format.createWriterFor(stream.release(), 48000.0, 1, 16, {}, 0));
        REQUIRE(writer != nullptr);
        REQUIRE(writer->writeFromAudioSampleBuffer(input, 0, input.getNumSamples()));
        return file;
    }

    struct KnownWaves {
        KnownWaves() {
            const juce::File directory = juce::File(juce::String(CYCLE_SOURCE_DIR))
                    .getParentDirectory().getChildFile("build");
            REQUIRE(directory.isDirectory());
            mono = writeKnownWave(directory, "ir-modeller-proof-mono.wav", false);
            stereo = writeKnownWave(directory, "ir-modeller-proof-stereo.wav", true);
            missing = directory.getChildFile("ir-modeller-proof-missing.wav");
            invalid = directory.getChildFile("ir-modeller-proof-invalid.wav");
            REQUIRE_FALSE(missing.existsAsFile());
            REQUIRE(invalid.replaceWithText("This is not a WAV stream."));
        }

        juce::File mono;
        juce::File stereo;
        juce::File missing;
        juce::File invalid;
    };
}

class IrModellerUI;

// One definition of the original effect's existing friend observer in all test TUs.
// Read initialized IR buffers, never FFT scratch that has not been produced yet.
class ConvTest {
public:
    static bool scaleUpdatePending(const IrModellerUI& panel);
    static void clearPendingScaleUpdate(IrModellerUI& panel);
    static void configureSampleAxisTicks(IrModellerUI& panel);
    static juce::Image createScaleImage(IrModellerUI& panel);

    static juce::var pendingState(IrModeller& effect, const Mesh* durable, const Mesh* effective) {
        auto result = PresetJson::object();
        juce::Array<juce::var> actions;
        for (const auto* action : effect.pendingActions) {
            actions.add(juce::Array<juce::var> { action->getId(), action->isPending() });
        }
        result->setProperty("actions", actions);
        result->setProperty("graphicBoundToDurable", effect.graphicRasterizer.getMesh() == durable);
        result->setProperty("graphicBoundToEffective", effect.graphicRasterizer.getMesh() == effective);
        result->setProperty("audioBoundToDurable", effect.audioThdRasterizer.getMesh() == durable);
        result->setProperty("audioBoundToEffective", effect.audioThdRasterizer.getMesh() == effective);
        result->setProperty("audioConvolverBlock", effect.convolvers[0].getBlockSize());
        result->setProperty("graphicConvolverBlock", effect.graphicConv.getBlockSize());
        return PresetJson::toVar(result);
    }

    static juce::var state(IrModeller& effect) {
        using IrModellerTestSupport::floatBytes;
        auto result = PresetJson::object();
        result->setProperty("desiredEnabled", effect.willBeEnabled());
        result->setProperty("appliedEnabled", effect.isEnabled());
        result->setProperty("latency", effect.getLatencySamples());
        result->setProperty("audioBlockSize", effect.audio.blockSize);
        result->setProperty("graphicBlockSize", effect.graphic.blockSize);
        result->setProperty("audioRaw", floatBytes(effect.audio.rawImpulse));
        result->setProperty("audioFiltered", floatBytes(effect.audio.impulse));
        result->setProperty("audioPrefilter", floatBytes(effect.audio.levels));
        result->setProperty("graphicRaw", floatBytes(effect.graphic.rawImpulse));
        result->setProperty("graphicFiltered", floatBytes(effect.graphic.impulse));
        result->setProperty("graphicPrefilter", floatBytes(effect.graphic.levels));
        result->setProperty("postampTarget", double(effect.postamp.getTargetValue()));
        result->setProperty("postampCurrent", double(effect.postamp.getCurrentValue()));
        result->setProperty("highpassTarget", double(effect.prefilt.getTargetValue()));
        result->setProperty("waveLoaded", effect.isWavLoaded());
        result->setProperty("usingWave", effect.isUsingWave());
        result->setProperty("waveSampleRate", effect.wavImpulse.samplerate);
        result->setProperty("loadedPath", effect.wavImpulse.lastLoadedFilePath);
        result->setProperty("waveChannels", effect.wavImpulse.audio.numChannels);
        result->setProperty("waveLeft", floatBytes(effect.wavImpulse.audio.left));
        result->setProperty("waveRight", effect.wavImpulse.audio.numChannels > 1
                ? floatBytes(effect.wavImpulse.audio.right) : juce::var());
        return PresetJson::toVar(result);
    }
};
