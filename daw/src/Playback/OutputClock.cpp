#include "Playback/OutputClock.h"

namespace Daw {

using namespace juce;

void OutputPlayer::audioDeviceAboutToStart(AudioIODevice* device) {
    latency = device->getOutputLatencyInSamples() / device->getCurrentSampleRate();
    anchor = 0.;
    AudioSourcePlayer::audioDeviceAboutToStart(device);
}

void OutputPlayer::audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs,
        float* const* outputs, int numOutputs, int frames, const AudioIODeviceCallbackContext& context) {
    const double now = Time::getMillisecondCounterHiRes() * 0.001;
    presentation = now + latency;
    // Hardware handoff may precede audible output by hundreds of milliseconds.
    // Use the stamp for cadence, anchored to the reported end-to-end delay.
    if (context.hostTimeNs && *context.hostTimeNs != 0) {
        const double stamp = *context.hostTimeNs * 1.e-9;
        if (anchor == 0. || std::abs(stamp + anchor - presentation) > 0.005) {
            anchor = presentation - stamp;
        }
        presentation = stamp + anchor;
    }
    AudioSourcePlayer::audioDeviceIOCallbackWithContext(inputs, numInputs, outputs, numOutputs, frames, context);
}

void OutputClock::reset(uint64 pass) {
    const SpinLock::ScopedLockType guard(lock);
    count = 0;
    firstPass = pass;
}

void OutputClock::publish(double time, double beat, double duration, double bpm, uint64 pass) {
    const SpinLock::ScopedTryLockType guard(lock);
    if (!guard.isLocked()) {
        return;
    }
    if (count && time < history[(count - 1) % history.size()].time) {
        count = 0;
    }
    history[count++ % history.size()] = { time, beat, duration, bpm / 60., pass };
}

OutputClock::Position OutputClock::positionAt(double time, double fallback) const {
    const SpinLock::ScopedLockType guard(lock);
    if (!count) {
        return { fallback, firstPass, firstPass };
    }
    size_t first = count - jmin(count, history.size());
    size_t end = count;
    while (first + 1 < end) {
        const auto middle = first + (end - first) / 2;
        if (history[middle % history.size()].time <= time) {
            first = middle;
        } else {
            end = middle;
        }
    }
    const auto& segment = history[first % history.size()];
    const auto elapsed = jlimit(0., segment.duration, time - segment.time);
    return { segment.beat + elapsed * segment.beatsPerSecond, segment.pass, firstPass };
}

}
