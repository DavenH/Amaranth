#include "Playback/SampleAudition.h"

namespace Daw {

using namespace juce;

void SampleAudition::start(std::shared_ptr<const AudioAsset::Samples> audio, double sampleRate, Range<int> range,
        float clipDb) {
    const SpinLock::ScopedLockType guard(lock);
    clock.reset();
    audibleEnd = 0.;
    setClipGain(clipDb);
    samples.swap(audio);
    rate = sampleRate;
    end = samples ? jmin(range.getEnd(), samples->getNumSamples()) : 0;
    cursor = range.getStart() >= 0 && range.getStart() < end ? range.getStart() : -1;
}

void SampleAudition::stop() {
    start({}, 0., {});
}

double SampleAudition::audibleSeconds(double time) const {
    const int frame = position();
    if (frame < 0 && time >= audibleEnd) {
        return -1.;
    }
    return clock.at(time, frame >= 0 ? frame / rate : -1.);
}

void SampleAudition::mix(AudioBuffer<float>& output, double sampleRate, double presentationTime) {
    const SpinLock::ScopedTryLockType guard(lock);
    if (!guard.isLocked() || cursor < 0) {
        return;
    }
    if (rate != sampleRate) {
        cursor = -1;
        return;
    }
    const int startFrame = cursor;
    const int count = jmin(output.getNumSamples(), end - startFrame);
    mixSamples(output, 0, *samples, startFrame, count, gain * clipGain);
    const bool finished = startFrame + count == end;
    if (presentationTime > 0.) {
        // One clock beat per second keeps the cue independent of project tempo.
        clock.publish(presentationTime, startFrame / rate, count / rate, 60.);
        if (finished) {
            audibleEnd = presentationTime + count / rate;
        }
    }
    cursor = finished ? -1 : startFrame + count;
}

}
