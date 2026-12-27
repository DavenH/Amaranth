#include "Project/AudioAsset.h"

namespace Daw {

using namespace juce;

AudioAsset::Ptr AudioAsset::from(Tree clip) {
    return dynamic_cast<AudioAsset*>(clip["decodedAudio"].getObject());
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

AudioAsset::Ptr AudioAsset::read(const File& file) {
    const auto reader = openReader(file);
    if (!reader || reader->numChannels < 1 || reader->numChannels > 2
            || !(reader->sampleRate >= 8000 && reader->sampleRate <= 192000)
            || reader->lengthInSamples < 1 || reader->lengthInSamples > 32000000
            || reader->lengthInSamples > reader->sampleRate * 600.) {
        return {};
    }
    Ptr asset = new AudioAsset();
    asset->rate = reader->sampleRate;
    asset->samples->setSize((int) reader->numChannels, (int) reader->lengthInSamples);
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

// Prepare on the asset owner thread before publication. Schedules retain the prepared rate for as long as it is audible.
std::shared_ptr<const AudioAsset::Samples> AudioAsset::atRate(double hz) {
    if (hz == rate) {
        return samples;
    }
    if (auto ready = converted[hz].lock()) {
        return ready;
    }
    const int channels = samples->getNumChannels();
    const int frames = jmax(1, roundToInt(samples->getNumSamples() * hz / rate));
    auto output = std::make_shared<Samples>(channels, frames);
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

void AudioAsset::restore(Tree project) {
    std::map<String, Ptr> sources;
    for (auto track : project) {
        for (auto clip : track) {
            if (!isAudioClip(clip)) {
                continue;
            }
            const String path = clip["audioPath"];
            auto [it, fresh] = sources.try_emplace(path);
            if (fresh) {
                it->second = read(File(path));
            }
            auto asset = it->second;
            if (asset && asset->rate == (double) clip["sourceRate"]
                    && asset->samples->getNumSamples() == (int) clip["sourceFrames"]
                    && asset->samples->getNumChannels() == (int) clip["sourceChannels"]) {
                clip.setProperty("decodedAudio", var(asset.get()), nullptr);
            }
        }
    }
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

Result importAudio(Tree track, Tree clip, const var& cmd, UndoManager& undo) {
    const String path = cmd["path"];
    if (!File::isAbsolutePath(path) || !track.hasType("track")) {
        return Result::fail("Expected a track and absolute audio path");
    }
    const File file(path);
    AudioAsset::Ptr source;
    for (auto lane : track.getParent()) {
        auto existing = lane.getChildWithProperty("audioPath", file.getFullPathName());
        source = AudioAsset::from(existing);
        if (source) {
            break;
        }
    }
    if (!source) {
        source = AudioAsset::read(file);
    }
    if (!source) {
        return Result::fail("Use mono or stereo audio at 8 to 192 kHz, up to 10 min and 32 million smp");
    }
    const int total = source->samples->getNumSamples();
    track.setProperty("audio", true, &undo);
    clip.setProperty("audioPath", file.getFullPathName(), nullptr);
    clip.setProperty("name", cmd.getProperty("name", file.getFileNameWithoutExtension()), nullptr);
    clip.setProperty("decodedAudio", var(source.get()), nullptr);
    clip.setProperty("sourceRate", source->rate, nullptr);
    clip.setProperty("sourceFrames", total, nullptr);
    clip.setProperty("sourceChannels", source->samples->getNumChannels(), nullptr);
    clip.setProperty("gain", cmd.getProperty("gain", 0.), nullptr);
    clip.setProperty("rootNote", cmd.getProperty("rootNote", 60), nullptr);
    setAudioWindow(clip, track.getParent()["tempo"], 0, total, nullptr);
    track.appendChild(clip, &undo);
    return editAudio(clip, cmd, undo);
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
