#include "Playback/SampleAudition.h"

namespace Daw {

using namespace juce;

void SampleAudition::start(std::shared_ptr<const AudioAsset::Samples> audio, double sampleRate, Range<int> range,
        float clipDb) {
    const SpinLock::ScopedLockType guard(lock);
    setClipGain(clipDb);
    samples.swap(audio);
    rate = sampleRate;
    end = samples ? jmin(range.getEnd(), samples->getNumSamples()) : 0;
    cursor = range.getStart() >= 0 && range.getStart() < end ? range.getStart() : -1;
}

void SampleAudition::stop() {
    start({}, 0., {});
}

void SampleAudition::mix(AudioBuffer<float>& output, double sampleRate) {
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
    cursor = startFrame + count < end ? startFrame + count : -1;
}

}
