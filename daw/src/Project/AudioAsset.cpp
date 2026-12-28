#include "Project/AudioAsset.h"
#include "Project/Kit.h"

namespace Daw {

using namespace juce;

AudioAsset::Ptr AudioAsset::from(Tree clip) {
    return dynamic_cast<AudioAsset*>(clip["decodedAudio"].getObject());
}

AudioAsset::Ptr AudioAsset::inProject(Tree project, const File& file) {
    for (auto track : project) {
        if (auto source = from(track.getChildWithProperty("audioPath", file.getFullPathName()))) {
            return source;
        }
    }
    return {};
}

bool AudioAsset::accepts(const File& file) {
    static const WildcardFileFilter audio(extensions, {}, {});
    return audio.isFileSuitable(file);
}

static std::unique_ptr<AudioFormatReader> openReader(const File& file) {
    if (!AudioAsset::accepts(file) || !file.existsAsFile()) {
        return {};
    }
    AudioFormatManager formats;
    formats.registerFormat(new WavAudioFormat(), true);
    formats.registerFormat(new AiffAudioFormat(), false);
    // Some sample libraries use WAV filenames for native Ogg or FLAC streams.
  #if JUCE_USE_OGGVORBIS
    formats.registerFormat(new OggVorbisAudioFormat(), false);
  #endif
  #if JUCE_USE_FLAC
    formats.registerFormat(new FlacAudioFormat(), false);
  #endif
    return std::unique_ptr<AudioFormatReader>(formats.createReaderFor(file.createInputStream()));
}

String AudioAsset::formatName(const File& file) {
    if (const auto reader = openReader(file)) {
        const auto name = reader->getFormatName().upToFirstOccurrenceOf(" ", false, false);
        return name.upToFirstOccurrenceOf("-", false, false).toUpperCase();
    }
    return "Unknown";
}

std::shared_ptr<AudioAsset::Samples> AudioAsset::allocate(int channels, int frames) const {
    if (!budget) {
        return std::make_shared<Samples>(channels, frames);
    }
    const int64 size = (int64) channels * frames * sizeof(float);
    // The schedule or cue can outlive the asset that prepared its buffer.
    auto data = std::shared_ptr<Samples>(new Samples(), [pool = budget, size](Samples* buffer) {
        delete buffer;
        pool->remaining += size;
    });
    if (budget->remaining.fetch_sub(size) < size) {
        return {};
    }
    data->setSize(channels, frames);
    return data;
}

bool AudioAsset::matches(const File& file) const {
    return file == path && bytes == file.getSize() && modified == file.getLastModificationTime();
}

AudioAsset::Ptr AudioAsset::generated(int frames, double rate) {
    Ptr asset = new AudioAsset();
    asset->rate = rate;
    asset->samples = std::make_shared<Samples>(1, frames);
    return asset;
}

AudioAsset::Ptr AudioAsset::read(const File& file, String* failure, std::shared_ptr<Budget> pool) {
    static const auto sharedBudget = std::make_shared<Budget>(1024LL * 1024 * 1024);
    if (failure) {
        failure->clear();
    }
    const auto reader = openReader(file);
    if (!reader || reader->numChannels < 1 || reader->numChannels > 2
            || !(reader->sampleRate >= 8000 && reader->sampleRate <= 192000)
            || reader->lengthInSamples < 1 || reader->lengthInSamples > 32000000
            || reader->lengthInSamples > reader->sampleRate * 600.) {
        return {};
    }
    Ptr asset = new AudioAsset();
    asset->rate = reader->sampleRate;
    asset->path = file;
    asset->bytes = file.getSize();
    asset->modified = file.getLastModificationTime();
    asset->budget = pool ? std::move(pool) : sharedBudget;
    asset->samples = asset->allocate((int) reader->numChannels, (int) reader->lengthInSamples);
    if (!asset->samples) {
        if (failure) {
            *failure = memoryError;
        }
        return {};
    }
    if (!reader->read(asset->samples.get(), 0, asset->samples->getNumSamples(), 0, true, true)) {
        return {};
    }
    for (int ch = 0; ch < asset->samples->getNumChannels(); ++ch) {
        if (!std::isfinite(asset->samples->getRMSLevel(ch, 0, asset->samples->getNumSamples()))) {
            return {};
        }
    }
    return asset;
}

// Preview and schedule preparation may share the same immutable recording.
std::shared_ptr<const AudioAsset::Samples> AudioAsset::atRate(double hz) {
    if (hz == rate) {
        return samples;
    }
    const ScopedLock guard(cacheLock);
    if (auto ready = converted[hz].lock()) {
        return ready;
    }
    const int channels = samples->getNumChannels();
    const int frames = jmax(1, roundToInt(samples->getNumSamples() * hz / rate));
    auto output = allocate(channels, frames);
    if (!output) {
        return {};
    }
    MemoryAudioSource input(*samples, false);
    ResamplingAudioSource resampler(&input, false, channels);
    resampler.setResamplingRatio(rate / hz);
    constexpr int block = 4096;
    resampler.prepareToPlay(block, hz);
    for (int start = 0; start < frames; start += block) {
        resampler.getNextAudioBlock({ output.get(), start, jmin(block, frames - start) });
    }
    converted[hz] = output;
    return output;
}

Result AudioAsset::restore(Tree project) {
    std::map<String, Ptr> sources;
    for (auto track : project) {
        for (auto clip : track) {
            if (!isAudioClip(clip) && !clip.hasType("kitSample")) {
                continue;
            }
            const String path = clip["audioPath"];
            auto [it, fresh] = sources.try_emplace(path);
            if (fresh) {
                String failure;
                it->second = read(File(path), &failure);
                if (failure.isNotEmpty()) {
                    return Result::fail(failure);
                }
            }
            auto asset = it->second;
            if (asset && asset->rate == (double) clip["sourceRate"]
                    && asset->samples->getNumSamples() == (int) clip["sourceFrames"]
                    && asset->samples->getNumChannels() == (int) clip["sourceChannels"]) {
                clip.setProperty("decodedAudio", var(asset.get()), nullptr);
            }
        }
    }
    return Result::ok();
}

void mixSamples(AudioAsset::Samples& output, int destination, const AudioAsset::Samples& input,
        int offset, int length, float gain) {
    for (int channel = 0; channel < 2; ++channel) {
        const int source = jmin(channel, input.getNumChannels() - 1);
        output.addFrom(channel, destination, input, source, offset, length, gain);
    }
}

double framesPerBeat(Tree clip, double tempo) {
    return (double) clip["sourceRate"] * 60. / tempo;
}

void setAudioWindow(Tree clip, double tempo, int offset, int frames, UndoManager* undo) {
    const auto scale = framesPerBeat(clip, tempo);
    clip.setProperty("offsetFrames", offset, undo);
    clip.setProperty("durationFrames", frames, undo);
    clip.setProperty("offset", offset / scale, undo);
    clip.setProperty("lengthBeats", frames / scale, undo);
}

static Result attachRecording(Tree track, Tree clip, const var& cmd) {
    const String path = cmd["path"];
    if (!File::isAbsolutePath(path) || !track.hasType("track")) {
        return Result::fail("Expected a track and absolute audio path");
    }
    const File file(path);
    auto source = AudioAsset::inProject(track.getParent(), file);
    auto* preview = dynamic_cast<AudioAsset*>(cmd["preparedAudio"].getObject());
    if (preview && !preview->matches(file)) {
        return Result::fail("Recording changed. Refresh the sample browser.");
    }
    if (preview && source && source.get() != preview && !source->matches(file)) {
        return Result::fail("Recording changed. Reopen the project to reload it.");
    }
    if (!source) {
        source = preview;
    }
    if (!source) {
        String failure;
        source = AudioAsset::read(file, &failure);
        if (failure.isNotEmpty()) {
            return Result::fail(failure);
        }
    }
    if (!source) {
        return Result::fail("Use mono or stereo audio at 8 to 192 kHz, up to 10 min and 32 million smp");
    }
    const int total = source->samples->getNumSamples();
    clip.setProperty("audioPath", file.getFullPathName(), nullptr);
    clip.setProperty("name", cmd.getProperty("name", file.getFileNameWithoutExtension()), nullptr);
    clip.setProperty("decodedAudio", var(source.get()), nullptr);
    clip.setProperty("sourceRate", source->rate, nullptr);
    clip.setProperty("sourceFrames", total, nullptr);
    clip.setProperty("sourceChannels", source->samples->getNumChannels(), nullptr);
    return Result::ok();
}

Result importAudio(Tree track, Tree clip, const var& cmd, UndoManager& undo) {
    if (auto result = attachRecording(track, clip, cmd); result.failed()) {
        return result;
    }
    track.setProperty("audio", true, &undo);
    const int total = clip["sourceFrames"];
    clip.setProperty("gain", cmd.getProperty("gain", 0.), nullptr);
    clip.setProperty("rootNote", cmd.getProperty("rootNote", 60), nullptr);
    setAudioWindow(clip, track.getParent()["tempo"], 0, total, nullptr);
    track.appendChild(clip, &undo);
    return editAudio(clip, cmd, undo);
}

Result assignSample(Tree track, const var& cmd, UndoManager& undo) {
    const auto lane = cmd["lane"];
    if (!track.hasType("track") || !(bool) track["studioKit"] || (bool) track["audio"]
            || track.getChildWithName("instrument").isValid() || !lane.isInt() || !isPositiveAndBelow((int) lane, Kit::size)) {
        return Result::fail("Choose a Studio kit lane");
    }
    auto old = track.getChildWithProperty("kitLane", lane);
    if ((bool) cmd["reset"]) {
        if (!old.isValid()) {
            return Result::fail("Lane already uses the default sample");
        }
        track.removeChild(old, &undo);
        return Result::ok();
    }
    Tree sample("kitSample", { { "id", Uuid().toString() }, { "kitLane", lane } });
    if (auto result = attachRecording(track, sample, cmd); result.failed()) {
        return result;
    }
    const auto offset = cmd.getProperty("offsetFrames", 0);
    const int total = sample["sourceFrames"];
    if (!offset.isInt() || !isPositiveAndBelow((int) offset, total)) {
        return Result::fail("Invalid sample start");
    }
    sample.setProperty("offsetFrames", offset, nullptr);
    sample.setProperty("durationFrames", cmd.getProperty("durationFrames", total - (int) offset), nullptr);
    if (old.isValid()) {
        track.removeChild(old, &undo);
    }
    track.appendChild(sample, &undo);
    return Result::ok();
}

Result editAudio(Tree clip, const var& cmd, UndoManager& undo) {
    const double tempo = clip.getParent().getParent()["tempo"];
    const double scale = framesPerBeat(clip, tempo);
    const int total = clip["sourceFrames"];
    auto frames = [&](Identifier key, Identifier beats, int fallback) {
        if (!cmd.hasProperty(key) && !cmd.hasProperty(beats)) {
            return fallback;
        }
        const bool exact = cmd.hasProperty(key);
        const auto& value = cmd[exact ? key : beats];
        if (!value.isInt() && !value.isInt64() && !value.isDouble()) {
            return -1;
        }
        const double count = (double) value * (exact ? 1. : scale);
        if (!(count >= -0.00001 && count <= total + 0.00001) || (exact && count != (int) count)) {
            return -1;
        }
        return roundToInt(count);
    };
    const int offset = frames("offsetFrames", "offset", clip["offsetFrames"]);
    const int length = frames("durationFrames", "lengthBeats", cmd.hasProperty("path")
            ? total - offset : (int) clip["durationFrames"]);
    if (offset < 0 || length <= 0 || length > total - offset) {
        return Result::fail("Audio range outside recording");
    }
    setAudioWindow(clip, tempo, offset, length, &undo);
    for (auto key : { "gain", "rootNote", "startBeat" }) {
        if (cmd.hasProperty(key)) {
            clip.setProperty(key, cmd[key], &undo);
        }
    }
    return Result::ok();
}

}
