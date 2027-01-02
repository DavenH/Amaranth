#include "Playback.h"

namespace Inlay {

using namespace juce;

namespace {

// Unlike a doubled oscillator frame, sample files can contain energy up
// to Nyquist. Narrow the passband when pitching up, including rate changes.
struct FilterBank {
    static constexpr int bands = 96;
    std::array<SampleKernel, bands + 1> kernels;

    FilterBank() {
        const SampleKernel::Kaiser window(9.);
        kernels[0].prepare(window);
        for (int i = 1; i <= bands; ++i) {
            kernels[i].prepare(window, .94 * std::exp2(-i / 24.));
        }
    }

    const SampleKernel& forStep(double step) const {
        const int index = step <= 1. ? 0 : jmin(bands, (int) std::ceil(24. * std::log2(step)));
        return kernels[(size_t) index];
    }
};

const FilterBank& filters() {
    static const FilterBank bank;
    return bank;
}

}

Playback::Playback() {
    (void) filters();
}

void Playback::enqueue(Audition request) {
    auto write = fifo.write(1);
    if (write.blockSize1 + write.blockSize2 == 0) {
        overflow = true;
        return;
    }
    request.generation = generation.load();
    write.forEach([&](int i) { requests[(size_t) i] = request; });
}

void Playback::prepareSources(const Instrument& instrument) {
    std::vector<const Amaranth::CachedAudio*> files;
    for (const auto& zone : instrument.zones) {
        if (zone.sample->streamed()) {
            files.push_back(zone.sample.get());
        }
    }
    streams.prepare(files);
}

void Playback::reset(double sampleRate) {
    rate = sampleRate;
    auditioning = false;
    playingZone = -1;
    playing = -1;
    for (int i = 0; i < voiceCount; ++i) {
        streams.release(i);
        auto& voice = voices[i];
        voice.zone = nullptr;
        voice.envelope.reset();
        voice.envelope.setSampleRate(rate);
    }
}

void Playback::trigger(const Instrument& instrument, const Settings& settings, int channel, int key, int velocity, int frame) {
    const auto* z = instrument.find(key, velocity);
    if (!z || !z->sample->frames) {
        return;
    }
    auto& voice = *std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b) {
        return (a.zone ? a.age : 0) < (b.zone ? b.age : 0);
    });
    voice.zone = z;
    voice.age = ++sequence;
    voice.key = key;
    voice.channel = channel;
    voice.volume = velocity / 127.f * Decibels::decibelsToGain(z->gainDb, -60.f);
    voice.time = jlimit(z->start, z->end - 1, frame);
    voice.periodIndex = 0;
    voice.phase = 0;
    const double speed = z->sample->rate / rate;
    const double shift = std::exp2((key - z->root + .01 * z->tune) / 12.);
    voice.kernel = &filters().forStep(speed * shift);
    const bool cycles = settings.cycles && !z->sample->periods.empty();
    voice.step = cycles ? speed : speed * shift;
    voice.phaseStep = cycles ? speed * (shift - 1.) : 0.;
    if (voice.phaseStep != 0.) {
        const auto& periods = z->sample->periods;
        const auto it = std::upper_bound(periods.begin(), periods.end(), voice.time,
                [](double position, const Period& period) { return position < period.frame; });
        voice.periodIndex = jmax(0, (int) (it - periods.begin()) - 1);
    }
    voice.overlap = settings.overlap;
    voice.envelope.reset();
    voice.bends = settings.bends;
    voice.attacking = settings.envelope.attack > 0.f;
    voice.linear = voice.shaped = 0.f;
    voice.released = false;
    voice.fadeStep = (float) (1. / (.001 * rate));
    voice.stopGain = 1.f;
    voice.endFade = voice.fadeStep / (float) voice.step;
    auto shape = settings.envelope;
    // An instantaneous attack must skip the attack curve. Protect cuts
    // into an already sounding sample separately from the ADSR.
    voice.startGain = !voice.attacking && voice.time > 0. ? 0.f : 1.f;
    shape.release = jmax(.001f, shape.release);
    voice.envelope.setParameters(shape);
    voice.envelope.noteOn();
}

void Playback::release(int channel, int key) {
    for (auto& voice : voices) {
        if (voice.zone && !voice.released && voice.channel == channel && (voice.key == key || key < 0)) {
            voice.released = true;
            voice.releaseStart = voice.linear;
            voice.releaseGain = voice.shaped;
            voice.envelope.noteOff();
        }
    }
}

// JUCE owns stage timing. Shape the linear progress of each leg using the
// same rational curve as the editor, including note-off partway up a bend.
float Playback::Voice::nextGain() {
    linear = envelope.getNextSample();
    if (released) {
        if (releaseStart <= 0.f) {
            return 0.f;
        }
        const double progress = 1. - linear / releaseStart;
        return releaseGain * (float) (1. - bends[2].value(progress));
    }
    if (attacking) {
        attacking = linear < 1.f;
        shaped = (float) bends[0].value(linear);
    } else {
        const float range = 1.f - envelope.getParameters().sustain;
        shaped = range > 0.f ? 1.f - range * (float) bends[1].value((1.f - linear) / range) : 1.f;
    }
    return shaped;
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

static float readSample(const float* data, const SampleKernel::Position& position, const Zone& zone, int first) {
    const int begin = position.index;
    const int end = begin + 2 * SampleKernel::radius;
    if (begin >= zone.start && end <= zone.end) {
        return position.apply(data + (begin - first));
    }
    SampleKernel::Row padded {};
    const int from = jmax(begin, zone.start);
    const int to = jmin(end, zone.end);
    if (to <= from) {
        return 0.f;
    }
    std::copy_n(data + (from - first), to - from, padded.data() + (from - begin));
    return position.apply(padded.data());
}

bool Playback::Voice::active() const {
    return stopGain > 0.f && time < zone->end && envelope.isActive();
}

float Playback::Voice::advance() {
    if (stopGain < 1.f) {
        stopGain = jmax(0.f, stopGain - fadeStep);
    }
    startGain = jmin(1.f, startGain + fadeStep);
    const float edge = jmin(startGain, stopGain, (float) (zone->end - time) * endFade);
    const float gain = nextGain() * volume * edge;
    time += step;
    return gain;
}

void Playback::Voice::advancePhase(float length) {
    phase += phaseStep / length;
    phase -= (int) phase;
    if (phase < 0.) {
        phase += 1.;
    }
}

void Playback::Voice::renderNative(AudioBuffer<float>& output, int& start, int end, const Window& window) {
    const int first = (int) time - window.first;
    const auto* left = window.audio->getReadPointer(0, first);
    const auto* right = window.audio->getReadPointer(window.audio->getNumChannels() - 1, first);
    auto* outLeft = output.getWritePointer(0, start);
    auto* outRight = output.getWritePointer(1, start);
    const int count = jmin(end - start, jmin(zone->end, window.end) - (int) time);
    int i = 0;
    while (i < count && stopGain > 0.f && envelope.isActive()) {
        const float gain = advance();
        outLeft[i] += gain * left[i];
        outRight[i] += gain * right[i];
        ++i;
    }
    start += i;
}

template<bool mono>
void Playback::Voice::renderFiltered(AudioBuffer<float>& output, int& start, int end, const Window& window) {
    auto inputs = window.audio->getArrayOfReadPointers();
    auto channels = output.getArrayOfWritePointers();
    while (start < end && time < window.end && active()) {
        double position = time;
        float mix = 0.f;
        float length = 0.f;
        if (phaseStep != 0.) {
            // Two reads one local period apart hand off near the middle of the cycle.
            length = period();
            position += length * phase;
            mix = cycleMix(phase, overlap);
            advancePhase(length);
        }
        const float gain = advance();
        const auto primary = kernel->at(position);
        const auto secondary = mix > 0.f ? kernel->at(position - length) : primary;
        for (int ch = 0; ch < (mono ? 1 : 2); ++ch) {
            const float a = mix < 1.f ? readSample(inputs[ch], primary, *zone, window.first) : 0.f;
            const float b = mix > 0.f ? readSample(inputs[ch], secondary, *zone, window.first) : 0.f;
            const float value = jmap(mix, a, b);
            channels[ch][start] += gain * value;
            if constexpr (mono) {
                channels[1][start] += gain * value;
            }
        }
        ++start;
    }
}

void Playback::Voice::render(AudioBuffer<float>& output, int start, int count,
        Amaranth::SampleStream& streams, int lane, bool offline) {
    const int end = start + count;
    while (start < end) {
        if (!active()) {
            zone = nullptr;
            return;
        }
        const auto window = streams.read(lane, *zone->sample, (int) time, offline);
        if (!window.audio) {
            if (window.failed) {
                zone = nullptr;
                return;
            }
            if (channel <= 0 && stopGain == 1.f) {
                return;
            }
            // Auditions wait for disk. MIDI and fading voices stay on the host timeline.
            while (start < end && active()) {
                if (phaseStep != 0.) {
                    advancePhase(period());
                }
                advance();
                ++start;
            }
        } else if (step == 1. && phaseStep == 0.) {
            renderNative(output, start, end, window);
        } else if (window.audio->getNumChannels() == 1) {
            renderFiltered<true>(output, start, end, window);
        } else {
            renderFiltered<false>(output, start, end, window);
        }
    }
}

void Playback::render(AudioBuffer<float>& output, int start, int count) {
    for (int i = 0; i < voiceCount; ++i) {
        if (voices[i].zone) {
            voices[i].render(output, start, count, streams, i, offline);
        }
    }
}

void Playback::audition(const Instrument& instrument, const Settings& settings, Audition request) {
    // Wave clicks play through independently. Keyboard releases address
    // the matching key only. Neither gesture owns host MIDI channels.
    if (request.action == Audition::KeyOff) {
        release(0, request.key);
    } else if (request.action == Audition::Stop) {
        for (auto& voice : voices) {
            if (voice.zone && voice.channel <= 0 && voice.stopGain == 1.f) {
                voice.stopGain -= voice.fadeStep;
            }
        }
    } else if (request.action == Audition::Play) {
        trigger(instrument, settings, -1, request.key, request.velocity, request.frame);
    } else if (request.action == Audition::KeyOn) {
        release(0, request.key);
        trigger(instrument, settings, 0, request.key, request.velocity);
    }
}

void Playback::process(const Instrument& instrument, const Settings& settings, AudioBuffer<float>& output,
        const MidiBuffer& midi) {
    offline = settings.offline;
    output.clear();
    const auto current = generation.load();
    fifo.read(fifo.getNumReady()).forEach([&](int i) {
        const auto& request = requests[(size_t) i];
        if (request.generation == current) {
            audition(instrument, settings, request);
        }
    });
    if (overflow.exchange(false)) {
        audition(instrument, settings, { Audition::Stop });
    }
    int offset = 0;
    for (const auto event : midi) {
        if (event.numBytes != 3) {
            continue;
        }
        const int next = jlimit(offset, output.getNumSamples(), event.samplePosition);
        if (next > offset) {
            render(output, offset, next - offset);
            offset = next;
        }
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
    if (offset < output.getNumSamples()) {
        render(output, offset, output.getNumSamples() - offset);
    }
    const Voice* newest = nullptr;
    bool previewActive = false;
    for (int i = 0; i < voiceCount; ++i) {
        const auto& voice = voices[i];
        if (!voice.zone || !voice.zone->sample->streamed()) {
            streams.release(i);
        }
        previewActive |= voice.zone && voice.channel < 0 && voice.stopGain == 1.f;
        if (voice.zone && (!newest || voice.age > newest->age)) {
            newest = &voice;
        }
    }
    if (newest) {
        cursor = (float) (newest->time / newest->zone->sample->frames);
    }
    auditioning = previewActive;
    playingZone = newest ? (int) (newest->zone - instrument.zones.data()) : -1;
    playing = newest ? newest->key : -1;
}

}
