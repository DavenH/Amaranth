#include "Playback/StudioKit.h"

namespace Daw {
using namespace juce;

StudioKit::StudioKit(const Timeline& timeline, bool taps) :
        InternalNode(BusesProperties().withOutput("Output", taps ? AudioChannelSet::discreteChannels(2 + 2 * Kit::size)
                : AudioChannelSet::stereo(), true))
    ,   clock(timeline) {}

static StudioKit::Sounds generateKit() {
    constexpr double rate = 48000.;
    StudioKit::Sounds result;
    struct Sound {
        double seconds, frequency, bend, tone, noise, brightness;
    };
    static constexpr Sound sounds[Kit::size] {
        { .48, 47, 130, .85, .07, .8 },
        { .28, 174, 62, .34, .68, .3 },
        { .25, 0, 0, 0, .65, .35 },
        { .09, 0, 0, 0, .32, .98 },
        { .56, 0, 0, 0, .34, .96 },
        { .44, 91, 65, .65, .05, .4 },
        { .08, 539, 88, .38, .28, .65 },
        { .17, 0, 0, 0, .31, .83 }
    };
    Random random(0x5484);
    for (int lane = 0; lane < Kit::size; ++lane) {
        const auto& sound = sounds[lane];
        const int count = roundToInt(rate * sound.seconds);
        result[lane] = AudioAsset::generated(count, rate);
        auto* data = result[lane]->samples->getWritePointer(0);
        const auto decay = std::exp(-8. / count);
        const auto sweep = std::exp(-60. / rate);
        double phase = 0., amplitude = 1., bend = sound.bend, previous = 0.;
        const int burst = roundToInt(.012 * rate);
        for (int i = 0; i < count; ++i) {
            if (lane == 2 && (i == burst || i == burst * 2)) {
                amplitude = 1.;
            }
            const double white = random.nextDouble() - .5;
            const double noise = white - previous * sound.brightness;
            previous = white;
            // Parabolic oscillator with a short falling pitch envelope.
            phase += (sound.frequency + bend) / rate;
            if (phase >= 1.) {
                phase -= 1.;
            }
            const double x = phase * 2. - 1.;
            const double wave = x * (1. - std::abs(x)) * 4.;
            data[i] = (float) (amplitude * (sound.tone * wave + sound.noise * noise));
            amplitude *= decay;
            bend *= sweep;
        }
    }
    return result;
}

const StudioKit::Sounds& StudioKit::defaults() {
    static const auto sounds = generateKit();
    return sounds;
}

bool StudioKit::updateSamples(Tree track, double rate, SpinLock& lock, StringArray& errors) {
    std::array<Voice, Kit::size> prepared;
    for (int lane = 0; lane < Kit::size; ++lane) {
        const auto slot = track.getChildWithProperty("kitLane", lane);
        const auto asset = slot.isValid() ? AudioAsset::from(slot) : defaults()[lane];
        if (!asset) {
            errors.addIfNotAlreadyThere("Missing or changed sample " + slot["audioPath"].toString());
            continue;
        }
        auto& voice = prepared[lane];
        voice.sample = asset->atRate(rate);
        if (!voice.sample) {
            return false;
        }
        const double ratio = rate / asset->rate;
        const int offset = slot["offsetFrames"];
        const int count = slot.getProperty("durationFrames", asset->samples->getNumSamples());
        voice.start = jmin(voice.sample->getNumSamples() - 1, roundToInt(offset * ratio));
        voice.end = jlimit(voice.start + 1, voice.sample->getNumSamples(), roundToInt((offset + count) * ratio));
        voice.position = voice.end;
    }
    const SpinLock::ScopedLockType guard(lock);
    for (int lane = 0; lane < Kit::size; ++lane) {
        auto& old = voices[lane];
        auto& next = prepared[lane];
        if (old.sample != next.sample || old.start != next.start || old.end != next.end) {
            std::swap(old, next);
        }
    }
    return true;
}

void StudioKit::mix(AudioBuffer<float>& buffer, int start, int length) {
    for (auto& voice : voices) {
        const int count = jmin(length, voice.end - voice.position);
        if (count > 0) {
            mixSamples(buffer, start, *voice.sample, voice.position, count, voice.gain);
            if (buffer.getNumChannels() > 2) {
                const auto lane = &voice - voices.data();
                AudioBuffer<float> tap(buffer.getArrayOfWritePointers() + 2 + 2 * lane, 2, buffer.getNumSamples());
                mixSamples(tap, start, *voice.sample, voice.position, count, voice.gain);
            }
            voice.position += count;
        }
    }
}

void StudioKit::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) {
    buffer.clear();
    if (clock.reset) {
        for (auto& voice : voices) {
            voice.position = voice.end;
        }
    }
    int start = 0;
    for (const auto event : midi) {
        const auto message = event.getMessage();
        // One-shots ring through note releases, including schedule refreshes.
        if (!message.isNoteOn() && !message.isAllSoundOff()) {
            continue;
        }
        mix(buffer, start, event.samplePosition - start);
        start = event.samplePosition;
        if (!message.isNoteOn()) {
            for (auto& voice : voices) {
                voice.gain = 0.f;
            }
            continue;
        }
        const int lane = Kit::lane(message.getNoteNumber());
        if (lane >= 0) {
            if (lane == 3) {
                voices[4].gain = 0.f;
            }
            voices[lane].position = voices[lane].start;
            voices[lane].gain = message.getFloatVelocity();
        }
    }
    mix(buffer, start, buffer.getNumSamples() - start);
}

}
