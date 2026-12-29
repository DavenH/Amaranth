#include "Playback/ChannelLink.h"
#include "Project/Connection.h"
#include "Array/Buffer.h"

namespace Daw {

using namespace juce;

ChannelLink::ChannelLink(const Timeline& timeline, bool isSend) :
        InternalNode(BusesProperties().withInput("Input", isSend ? AudioChannelSet::stereo()
                : AudioChannelSet::discreteChannels(4), true).withOutput("Output", AudioChannelSet::stereo(), true))
    ,   clock(timeline)
    ,   send(isSend) {}

void ChannelLink::configure(Tree slot, double rate, double tempo) {
    using C = Connection;
    bypass = slot["bypass"];
    if (send) {
        depth = C::value(slot, C::level);
        return;
    }
    auto coefficient = [rate](double ms) {
        return ms > 0 ? (float) -std::expm1(-1000. / (rate * ms)) : 1.f;
    };
    rise = coefficient(C::value(slot, C::attack));
    fall = coefficient(C::releaseMs(slot, tempo));
    hold = roundToInt(C::value(slot, C::hold) * rate * .001);
    curve = C::link(slot) ? C::value(slot, C::bend) : 1.;
    depth = C::link(slot) ? C::value(slot, C::depth) : -C::value(slot, C::amount);
}

void ChannelLink::processBlock(AudioBuffer<float>& buffer, MidiBuffer&) {
    const int n = buffer.getNumSamples();
    const bool off = silent || bypass || n == 0;
    if (clock.reset || off) {
        remaining = 0;
        envelope = 0;
        meter.store({});
        if (off) {
            if (send) {
                buffer.clear();
            }
            return;
        }
    }
    const float db = depth.load();
    if (send) {
        meter.store({ buffer.getMagnitude(0, n), db });
        buffer.applyGain(Decibels::decibelsToGain(db));
        return;
    }

    const float up = rise.load();
    const float down = fall.load();
    const int sustain = hold.load();
    const float power = curve.load();
    // Only read the detector channels. JUCE can share fan-out input buffers.
    const auto* left = buffer.getReadPointer(2);
    const auto* right = buffer.getReadPointer(3);
    float scratch[256];
    for (int offset = 0; offset < n; offset += 256) {
        const int count = jmin(256, n - offset);
        for (int i = 0; i < count; ++i) {
            const float l = left[offset + i];
            const float r = right[offset + i];
            const float peak = jmin(1.f, jmax(l, -l, r, -r));
            if (peak > envelope) {
                envelope += up * (peak - envelope);
                remaining = sustain;
            } else if (remaining > 0) {
                --remaining;
            } else {
                envelope += down * (peak - envelope);
            }
            scratch[i] = envelope;
        }
        Buffer<float> gains(scratch, count);
        if (power != 1.f) {
            gains.pow(power);
        }
        if (offset + count == n) {
            meter.store({ envelope, scratch[count - 1] * db });
        }
        constexpr float logGainPerDb = 2.302585093f / 20.f;
        gains.mul(db * logGainPerDb).exp();
        for (int ch = 0; ch < 2; ++ch) {
            Buffer<float>(buffer.getWritePointer(ch, offset), count).mul(gains);
        }
    }
}

RoomReturn::RoomReturn(const Timeline& timeline) :
        InternalNode(BusesProperties().withInput("Send", AudioChannelSet::stereo(), true)
                .withOutput("Wet", AudioChannelSet::stereo(), true))
    ,   clock(timeline) {}

void RoomReturn::prepareToPlay(double rate, int) {
    Reverb::Parameters parameters;
    parameters.dryLevel = 0;
    parameters.wetLevel = .33f;
    reverb.setParameters(parameters);
    reverb.setSampleRate(rate);
    reverb.reset();
}

void RoomReturn::processBlock(AudioBuffer<float>& buffer, MidiBuffer&) {
    if (clock.reset) {
        reverb.reset();
    }
    reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples());
}

}
