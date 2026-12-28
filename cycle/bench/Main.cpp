#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>

#include <App/SingletonRepo.h>
#include <App/Settings.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>

#include "App/FileManager.h"
#include "App/Initializer.h"
#include "Audio/SynthAudioSource.h"
#include "RealtimeDiagnostics.h"
#include "PresetLevelProbe.h"
#include "UI/Effects/GuilessEffect.h"
#include "UI/Effects/WaveshaperUI.h"
#include "UI/Effects/IrModellerUI.h"

namespace {
using Clock = std::chrono::steady_clock;
constexpr double rate = 48000;
constexpr int idle = 16;
constexpr int sustain = 256;
constexpr int interval = 8;
constexpr int blocks = sustain + 64 * interval;

struct Counters : public CycleDsp::SpectralStageCaptureSink {
    void capture(const CycleDsp::SpectralStageFrame& frame) noexcept override {
        if (frame.channel == 0) {
            frames += frame.stage == CycleDsp::SpectralStage::ReconstructedFrame;
            rasters += frame.stage == CycleDsp::SpectralStage::MagnitudeRaster
                    || frame.stage == CycleDsp::SpectralStage::PhaseRaster;
        }
    }

    int frames {};
    int rasters {};
};

struct Measurement {
    double micros {};
    Counters counts;
    CycleV2::RealtimeOperations operations;
    const char* phase { "sustain" };
};

const char* schedule(int index, int voices, SynthAudioSource& source, MidiBuffer& midi) {
    if (index < 0) {
        return "idle";
    }
    if (index != 0 && (index < sustain || index % interval != 0)) {
        return "sustain";
    }

    const int onset = (index - sustain) / interval;
    const int root = onset < 16 ? 37 : 37 + ((onset - 15) * 5) % 12;
    if (index > 0) {
        source.allNotesOff();
    }
    for (int i = 0; i < voices; ++i) {
        midi.addEvent(MidiMessage::noteOn(1, root + i, 0.8f), 0);
    }
    return index == 0 ? "cold" : onset < 16 ? "repeat" : "change";
}

void render(SynthAudioSource& source, AudioSampleBuffer& block, MidiBuffer& midi,
            Measurement& result, bool probe) {
    source.setSpectralStageCaptureForTesting(probe ? &result.counts : nullptr);
    const auto start = Clock::now();
    if (probe) {
        CycleV2::ScopedRealtimeDiagnostics scope;
        source.processBlock(block, midi);
        result.operations = scope.operations;
    } else {
        source.processBlock(block, midi);
    }
    result.micros = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    source.setSpectralStageCaptureForTesting(nullptr);
}

bool replay(SingletonRepo& repo, int size, int voices, bool probe, bool usePresetMix,
        const File& pcm, const MidiBuffer* performance = nullptr) {
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& hub = repo.get<AudioHub>("AudioHub");
    hub.prepareToPlay(size, rate);
    if (hub.getAudioSourceProcessor() != &source) {
        return false;
    }
    if (!usePresetMix) {
        repo.get<IrModellerUI>("IrModellerUI").setEffectEnabled(false);
        repo.get<WaveshaperUI>("WaveshaperUI").setEffectEnabled(false);
        for (auto name : { "DelayUI", "ReverbUI", "EqualizerUI" }) {
            repo.get<GuilessEffect>(name).setEffectEnabled(false, false, false);
        }
    }
    source.updateParametersToTargetForTesting();
    if (!usePresetMix) {
        source.setOutputGainForTesting(0.1f);
    }
    source.setRandomSeedForTesting(PresetLevelProbe::seed);
    static_assert(idle == PresetLevelProbe::warmup && blocks == PresetLevelProbe::blocks
            && rate == PresetLevelProbe::rate);

    AudioSampleBuffer block(2, size);
    AudioSampleBuffer capture(2, blocks * size);
    std::vector<Measurement> results(blocks);
    MidiBuffer midi;
    midi.ensureSize(512);
    for (int i = -idle; i < blocks; ++i) {
        midi.clear();
        const char* phase = "levels";
        if (performance != nullptr) {
            const int start = (i + idle) * size;
            midi.addEvents(*performance, start, size, -start);
        } else {
            phase = schedule(i, voices, source, midi);
        }
        if (i < 0) {
            source.processBlock(block, midi);
            continue;
        }
        results[i].phase = phase;
        render(source, block, midi, results[i], probe);
        for (int channel = 0; channel < 2; ++channel) {
            capture.copyFrom(channel, i * size, block, channel, 0, size);
        }
    }

    MemoryBlock audio;
    for (int channel = 0; channel < 2; ++channel) {
        audio.append(capture.getReadPointer(channel), blocks * size * sizeof(float));
    }
    for (int channel = 0; channel < 2; ++channel) {
        const float* samples = capture.getReadPointer(channel);
        if (!std::all_of(samples, samples + capture.getNumSamples(), [](float x) { return std::isfinite(x); })) {
            return false;
        }
    }
    if (performance != nullptr) {
        return pcm.replaceWithData(audio.getData(), audio.getSize());
    }
    if (!(capture.getMagnitude(0, blocks * size) > 0) || !pcm.replaceWithData(audio.getData(), audio.getSize())) {
        return false;
    }
    std::cout << "phase,us,frames,rasters,allocations,frees,locks,waits\n";
    for (const auto& row : results) {
        const auto& ops = row.operations;
        std::cout << row.phase << ',' << row.micros << ',' << row.counts.frames << ','
                  << row.counts.rasters << ',' << ops.allocations << ',' << ops.deallocations
                  << ',' << ops.locks << ',' << ops.waits << '\n';
    }
    return true;
}
}

int main(int argc, char** argv) {
    const bool levels = argc == 5 && String(argv[1]) == "levels";
    if (!levels && argc != 6) {
        std::cerr << "Cycle1Bench preset.cyc blockSize voices timing|probe|mix output.f32\n"
                  << "Cycle1Bench levels preset.cyc midiNotes output.f32\n";
        return 2;
    }
    const int size = levels ? PresetLevelProbe::block : String(argv[2]).getIntValue();
    const int voices = levels ? 0 : String(argv[3]).getIntValue();
    const String mode = levels ? "levels" : argv[4];
    const auto preset = File::getCurrentWorkingDirectory().getChildFile(argv[levels ? 2 : 1]);
    MidiBuffer performance;
    if (levels) {
        performance = PresetLevelProbe::events(argv[3], PresetLevelProbe::legacyOffset);
        if (performance.isEmpty()) {
            return 2;
        }
    } else if (size < 16 || size > 512 || voices < 1 || voices > 12
            || (mode != "timing" && mode != "probe" && mode != "mix")) {
        return 2;
    }
    if (!preset.existsAsFile()) {
        return 2;
    }

    ScopedJuceInitialiser_GUI gui;
    ScopedNoDenormals noDenormals;
    Initializer initializer;
    auto& repo = *initializer.getSingletonRepo();
    repo.setSuppressAudioDeviceInit(true);
    repo.instantiate();
    repo.get<Settings>("Settings").useInMemorySettings();
    initializer.init();
    auto& files = repo.get<FileManager>("FileManager");
    files.setCurrentPresetName(preset.getFullPathName());
    const bool ok = files.openCurrentPreset()
            && replay(repo, size, voices, mode == "probe", levels || mode == "mix",
                    File::getCurrentWorkingDirectory().getChildFile(argv[argc - 1]),
                    levels ? &performance : nullptr);
    initializer.freeUIResources();
    return ok ? 0 : 1;
}
