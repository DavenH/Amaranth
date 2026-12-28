#include "Playback/StudioKit.h"

namespace Daw {
using namespace juce;

StudioKit::StudioKit() :
        InternalNode(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)) {}

void StudioKit::prepareToPlay(double rate, int) {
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
        auto& voice = voices[lane];
        const int count = roundToInt(rate * sound.seconds);
        voice.sample.setSize(1, count);
        voice.position = count;
        auto* data = voice.sample.getWritePointer(0);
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
}

void StudioKit::mix(AudioBuffer<float>& buffer, int start, int length) {
    for (auto& voice : voices) {
        const int count = jmin(length, voice.sample.getNumSamples() - voice.position);
        if (count > 0) {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
                buffer.addFrom(channel, start, voice.sample, 0, voice.position, count, voice.gain);
            }
            voice.position += count;
        }
    }
}

void StudioKit::processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) {
    buffer.clear();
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
            voices[lane].position = 0;
            voices[lane].gain = message.getFloatVelocity();
        }
    }
    mix(buffer, start, buffer.getNumSamples() - start);
}

}
