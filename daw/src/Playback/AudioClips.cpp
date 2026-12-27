#include "Playback/AudioClips.h"

namespace Daw {

using namespace juce;

AudioClips::AudioClips(const Timeline& timeline) :
        InternalNode(BusesProperties().withOutput("Audio", AudioChannelSet::stereo(), true))
    ,   clock(timeline) {}

// Each midpoint stores its subtree's latest end so seeking past a long
// recording skips whole groups of shorter, already finished clips.
int64 AudioClips::index(std::vector<Span>& spans, int begin, int end) {
    if (begin == end) {
        return 0;
    }
    const int mid = (begin + end) / 2;
    auto& span = spans[mid];
    span.latest = jmax(span.end, index(spans, begin, mid), index(spans, mid + 1, end));
    return span.latest;
}

void AudioClips::schedule(Tree track, double tempo, double rate, SpinLock& lock) {
    std::vector<Span> prepared;
    for (auto clip : track) {
        auto asset = AudioAsset::from(clip);
        if (!asset) {
            continue;
        }
        auto audio = asset->atRate(rate);
        const double ratio = rate / asset->rate;
        // Quantise both boundaries against the same timeline so a cut never
        // adds a silent frame or sums two frames at a fractional sample rate.
        const double position = (double) clip["startBeat"] * 60. * rate / tempo;
        const int64 start = std::llround(position);
        const int64 end = std::llround(position + (int) clip["durationFrames"] * ratio);
        const int offset = (int) (start - std::llround(position - (int) clip["offsetFrames"] * ratio));
        const auto until = jmin(end, start + audio->getNumSamples() - offset);
        prepared.push_back({ audio, start, until, offset, Decibels::decibelsToGain((float) clip["gain"]) });
    }
    std::stable_sort(prepared.begin(), prepared.end(), [](const Span& a, const Span& b) {
        return a.start < b.start;
    });
    index(prepared, 0, (int) prepared.size());
    const SpinLock::ScopedLockType guard(lock);
    clips.swap(prepared);
}

void AudioClips::processBlock(AudioBuffer<float>& output, MidiBuffer&) {
    output.clear();
    if (clock.playing) {
        mix(output, 0, (int) clips.size());
    }
}

void AudioClips::mix(AudioBuffer<float>& output, int begin, int end) const {
    const int mid = (begin + end) / 2;
    const int64 until = clock.sample + output.getNumSamples();
    if (begin == end || clips[mid].latest <= clock.sample || clips[begin].start >= until) {
        return;
    }
    mix(output, begin, mid);
    const auto& span = clips[mid];
    const auto first = jmax(clock.sample, span.start);
    const auto last = jmin(until, span.end);
    if (last > first) {
        for (int channel = 0; channel < 2; ++channel) {
            const int source = jmin(channel, span.audio->getNumChannels() - 1);
            output.addFrom(channel, (int) (first - clock.sample), *span.audio, source,
                    span.offset + (int) (first - span.start), (int) (last - first), span.gain);
        }
    }
    mix(output, mid + 1, end);
}

}
