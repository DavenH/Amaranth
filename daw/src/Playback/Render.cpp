#include "Playback/Render.h"
#include "Project/AudioAsset.h"
#include "Array/ScopedAlloc.h"

namespace Daw {

using namespace juce;

Render::Render(Tree snapshot, const var& options) :
        Thread("DAW bounce")
    ,   project(snapshot)
    ,   target(options["path"].toString())
    ,   start(options.getProperty("startBeat", 0.0))
    ,   end(options.getProperty("endBeat", endBeat(snapshot)))
    ,   tail(options.getProperty("tailSeconds", 2.0))
    ,   engine(std::make_shared<Engine>(options.getProperty("sampleRate", 48000),
                options.getProperty("blockSize", 512), true)) {}

Render::~Render() {
    signalThreadShouldExit();
    waitForThreadToExit(-1);
}

void Render::begin(Catalog& catalog) {
    if (!(start >= 0 && end > start && end <= 1000000 && tail >= 0 && tail <= 600
            && engine->sampleRate() >= 8000 && engine->sampleRate() <= 192000
            && engine->blockSize() >= 16 && engine->blockSize() <= 8192)
            || !target.hasFileExtension("wav")) {
        failure = "Invalid WAV path, range, sample rate, block size or tail";
        complete = true;
        return;
    }
    for (auto track : project) {
        for (auto clip : track) {
            if (clip.hasProperty("audioPath") && File(clip["audioPath"].toString()) == target) {
                failure = "Choose an output path different from the source recording";
                complete = true;
                return;
            }
        }
    }
    engine->load(project, catalog, [this] {
        if (engine->errors.contains(AudioAsset::memoryError)) {
            failure = AudioAsset::memoryError;
            complete = true;
        } else if (cancelled || !startThread()) {
            failure = "Render did not start";
            complete = true;
        }
    });
}

var Render::status() const {
    if (!complete) {
        return object({ { "status", "running" } });
    }
    return object({ { "status", cancelled ? "cancelled" : failure.isEmpty() ? "done" : "failed" },
            { "error", failure }, { "report", report } });
}

void Render::run() {
    failure = write();
    complete = true;
}

String Render::write() {
    const double began = Time::getMillisecondCounterHiRes();
    const double rate = engine->sampleRate();
    const double perBeat = rate * 60 / (double) project["tempo"];
    const int64 music = std::llround(end * perBeat) - std::llround(start * perBeat);
    const int64 latency = engine->latency();
    const int64 total = music + std::llround(rate * tail) + latency;
    if (music <= 0 || total > 536870000) {
        return "Invalid duration or WAV exceeds 4 GiB";
    }
    TemporaryFile tmp(target);
    auto stream = tmp.getFile().createOutputStream();
    if (!stream) {
        return "Cannot open WAV output";
    }
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(), rate, 2, 32, {}, 0));
    if (!writer) {
        return "Cannot create WAV writer";
    }
    stream.release();
    AudioBuffer<float> audio(2, engine->blockSize());
    ScopedAlloc<double> scratch(engine->blockSize());
    float peak = 0;
    double squares = 0;
    int64 clipped = 0;
    int64 invalid = 0;
    engine->seek(start, true);
    for (int64 cursor = 0; cursor < total;) {
        if (threadShouldExit() || cancelled) {
            cancelled = true;
            return {};
        }
        if (cursor == music) {
            engine->seek(end, false);
        }
        const int count = (int) jmin<int64>(engine->blockSize(), (cursor < music ? music : total) - cursor);
        audio.setSize(2, count, false, false, true);
        engine->process(audio);
        const int trim = (int) jlimit<int64>(0, count, latency - cursor);
        for (int ch = 0; ch < 2 && trim < count; ++ch) {
            Buffer<float> samples(audio.getWritePointer(ch) + trim, count - trim);
            auto wide = scratch.withSize(samples.size());
            const auto energy = [&] {
                VecOps::convert(samples, wide);
                return wide.dot(wide);
            };
            // A finite float block cannot overflow a double dot product.
            double sum = energy();
            if (!std::isfinite(sum)) {
                for (int i = 0; i < samples.size(); ++i) {
                    if (!std::isfinite(samples[i])) {
                        ++invalid;
                        samples[i] = 0.f;
                    }
                }
                sum = energy();
            }
            squares += sum;
            const float magnitude = audio.getMagnitude(ch, trim, samples.size());
            peak = jmax(peak, magnitude);
            if (magnitude > 1.f) {
                for (int i = 0; i < samples.size(); ++i) {
                    clipped += samples[i] > 1.f || samples[i] < -1.f;
                }
            }
        }
        if (trim < count && !writer->writeFromAudioSampleBuffer(audio, trim, count - trim)) {
            return "WAV write failed";
        }
        cursor += count;
    }
    if (!writer->flush()) {
        return "WAV flush failed";
    }
    writer.reset();
    if (!tmp.overwriteTargetFileWithTemporary()) {
        return "Cannot replace output";
    }
    Array<var> plugins;
    for (auto track : project) {
        for (auto child : track) {
            if (child.hasProperty("plugin")) {
                plugins.add(child["plugin"]);
            }
        }
    }
    report = object({ { "duration", (total - latency) / rate }, { "peak", peak },
            { "rms", std::sqrt(squares / (2.0 * (total - latency))) }, { "clipped", clipped },
            { "nonFinite", invalid }, { "plugins", plugins }, { "errors", engine->errors },
            { "milliseconds", Time::getMillisecondCounterHiRes() - began } });
    return {};
}

}
