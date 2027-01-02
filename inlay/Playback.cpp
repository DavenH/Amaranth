#include "Playback.h"

#include "Algo/Resampling.h"

namespace Inlay {

using namespace juce;

void Playback::reset(double sampleRate) {
    rate = sampleRate;
    auditioning = false;
    playingZone = -1;
    playing = -1;
    for (auto& voice : voices) {
        voice.zone = nullptr;
        voice.envelope.reset();
        voice.envelope.setSampleRate(rate);
    }
}

void Playback::trigger(const Instrument& instrument, const Settings& settings, int channel, int key, int velocity, int frame) {
    const auto* z = instrument.find(key, velocity);
    if (!z || !z->sample->audio.getNumSamples()) {
        return;
    }
    auto& voice = *std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b) {
        return (a.zone ? a.age : 0) < (b.zone ? b.age : 0);
    });
    voice.zone = z;
    voice.age = ++sequence;
    voice.key = key;
    voice.channel = channel;
    voice.volume = velocity / 127.f;
    voice.time = jlimit(z->start, z->end - 1, frame);
    voice.periodIndex = 0;
    voice.phase = 0;
    voice.speed = z->sample->rate / rate;
    voice.shift = std::exp2((key - z->root + .01 * z->tune) / 12.);
    voice.cycles = settings.cycles && !z->sample->periods.empty();
    if (voice.cycles && voice.shift != 1.) {
        const auto& periods = z->sample->periods;
        const auto it = std::upper_bound(periods.begin(), periods.end(), voice.time,
                [](double position, const Period& period) { return position < period.frame; });
        voice.periodIndex = jmax(0, (int) (it - periods.begin()) - 1);
    }
    voice.overlap = settings.overlap;
    voice.envelope.reset();
    voice.envelope.setParameters(settings.envelope);
    voice.envelope.noteOn();
}

void Playback::release(int channel, int key) {
    for (auto& voice : voices) {
        if (voice.zone && voice.channel == channel && (voice.key == key || key < 0)) {
            voice.envelope.noteOff();
        }
    }
}

float Playback::Voice::period() {
    const auto& frames = zone->sample->periods;
    const int last = (int) frames.size() - 1;
    while (periodIndex < last && time >= frames[periodIndex + 1].frame) {
        ++periodIndex;
    }
    const auto& a = frames[periodIndex];
    if (periodIndex == last || time <= a.frame) {
        return a.length;
    }
    const auto& b = frames[periodIndex + 1];
    return jmap((float) ((time - a.frame) / (b.frame - a.frame)), a.length, b.length);
}

static float readSample(const float* data, double position, const Zone& zone) {
    if (position < zone.start || position >= zone.end) {
        return 0.f;
    }
    const int i = (int) position;
    const float fraction = (float) (position - i);
    if (i < zone.start + 2 || i + 3 >= zone.end) {
        return jmap(fraction, data[i], data[jmin(i + 1, zone.end - 1)]);
    }
    return Resampling::hermite6_3(fraction, data[i - 2], data[i - 1], data[i], data[i + 1], data[i + 2], data[i + 3]);
}

void Playback::Voice::render(AudioBuffer<float>& output, int start, int count) {
    const auto& source = zone->sample->audio;
    const auto* inputs = source.getArrayOfReadPointers();
    auto channels = output.getArrayOfWritePointers();
    const double step = cycles ? speed : speed * shift;
    for (int i = start; i < start + count; ++i) {
        if (time >= zone->end || !envelope.isActive()) {
            zone = nullptr;
            return;
        }
        double position = time;
        float mix = 0.f;
        float length = 0.f;
        if (cycles && shift != 1.) {
            // Advance source time normally. Two reads one local period apart
            // share a phase and hand off near the middle of the period.
            length = period();
            position += length * phase;
            mix = overlap > 0.f ? jlimit(0.f, 1.f, (float) ((phase - .5) / overlap + .5))
                                : (phase >= .5 ? 1.f : 0.f);
            mix = mix * mix * (3.f - 2.f * mix);
            phase += speed * (shift - 1.) / length;
            phase -= (int) phase;
            if (phase < 0.) {
                phase += 1.;
            }
        }
        const float gain = envelope.getNextSample() * volume;
        for (int ch = 0; ch < 2; ++ch) {
            const auto* input = inputs[jmin(ch, source.getNumChannels() - 1)];
            const float a = mix < 1.f ? readSample(input, position, *zone) : 0.f;
            const float b = mix > 0.f ? readSample(input, position - length, *zone) : 0.f;
            channels[ch][i] += gain * jmap(mix, a, b);
        }
        time += step;
    }
}

void Playback::render(AudioBuffer<float>& output, int start, int count) {
    for (auto& voice : voices) {
        if (voice.zone) {
            voice.render(output, start, count);
        }
    }
}

void Playback::audition(const Instrument& instrument, const Settings& settings, Audition request) {
    // Channel zero belongs to the editor. Retrigger from a new position
    // without overlapping the previous preview or touching incoming MIDI.
    if (request.action == Audition::KeyOff) {
        if (!auditioning.load()) {
            release(0, -1);
        }
        return;
    }
    for (auto& voice : voices) {
        if (voice.channel == 0) {
            voice.zone = nullptr;
        }
    }
    auditioning = request.action == Audition::Play;
    if (request.action != Audition::Stop) {
        trigger(instrument, settings, 0, request.key, request.velocity, request.frame);
    }
}

void Playback::process(const Instrument& instrument, const Settings& settings, AudioBuffer<float>& output,
        const MidiBuffer& midi, Audition request) {
    output.clear();
    if (request.action != Audition::Idle) {
        audition(instrument, settings, request);
    }
    int offset = 0;
    for (const auto event : midi) {
        if (event.numBytes != 3) {
            continue;
        }
        const int next = jlimit(offset, output.getNumSamples(), event.samplePosition);
        render(output, offset, next - offset);
        offset = next;
        const auto message = event.getMessage();
        if (message.isNoteOn()) {
            trigger(instrument, settings, message.getChannel(), message.getNoteNumber(), message.getVelocity());
        } else if (message.isNoteOff()) {
            release(message.getChannel(), message.getNoteNumber());
        } else if (message.isAllSoundOff()) {
            for (auto& voice : voices) {
                if (voice.channel == message.getChannel()) {
                    voice.zone = nullptr;
                }
            }
        } else if (message.isAllNotesOff()) {
            release(message.getChannel(), -1);
        }
    }
    render(output, offset, output.getNumSamples() - offset);
    const Voice* newest = nullptr;
    bool previewActive = false;
    for (const auto& voice : voices) {
        previewActive |= voice.zone && voice.channel == 0;
        if (voice.zone && (!newest || voice.age > newest->age)) {
            newest = &voice;
        }
    }
    if (newest) {
        cursor = (float) (newest->time / newest->zone->sample->audio.getNumSamples());
    }
    if (!previewActive) {
        auditioning = false;
    }
    playingZone = newest ? (int) (newest->zone - instrument.zones.data()) : -1;
    playing = newest ? newest->key : -1;
}

}
