#include <JuceHeader.h>

#if JUCE_MAC
  #include <dispatch/dispatch.h>
#endif

#include "Playback/RenderPool.h"

namespace Daw {

using namespace juce;

#if JUCE_MAC
namespace {

class MacRenderWorker final : public RenderPool::Worker, private Thread {
public:
    MacRenderWorker(RenderPool& target, const AudioWorkgroup& group) :
            Thread("Strata mixer")
        ,   pool(target)
        ,   workgroup(group) {}

    ~MacRenderWorker() override {
        if (signal != nullptr) {
            signalThreadShouldExit();
            dispatch_semaphore_signal(signal);
            waitForThreadToExit(-1);
            dispatch_release(signal);
        }
    }

    bool start(int frames, double rate) {
        const auto options = RealtimeOptions().withApproximateAudioProcessingTime(frames, rate);
        if (signal == nullptr || !startRealtimeThread(options)) {
            return false;
        }
        return ready.wait(1000) && joined;
    }

    void wake() noexcept override {
        // Coalesce wakes if the caller rendered the last batch before we ran.
        if (!posted.exchange(true)) {
            dispatch_semaphore_signal(signal);
        }
    }

private:
    void run() override {
        WorkgroupToken membership;
        workgroup.join(membership);
        joined = (bool) membership;
        ready.signal();
        if (!joined) {
            return;
        }
        ScopedNoDenormals guard;
        for (;;) {
            dispatch_semaphore_wait(signal, DISPATCH_TIME_FOREVER);
            if (threadShouldExit()) {
                return;
            }
            posted = false;
            pool.renderAvailable();
        }
    }

    RenderPool& pool;
    AudioWorkgroup workgroup;
    dispatch_semaphore_t signal = dispatch_semaphore_create(0);
    WaitableEvent ready;
    bool joined = false;
    std::atomic<bool> posted { false };
};

}
#endif

std::unique_ptr<RenderPool> makeRenderPool(AudioIODevice* device, int threadLimit) {
    auto pool = std::make_unique<RenderPool>();
  #if JUCE_MAC
    if (device == nullptr || threadLimit <= 1) {
        return pool;
    }
    const auto group = device->getWorkgroup();
    const auto limit = jmin((size_t) threadLimit, group.getMaxParallelThreadCount());
    const int frames = device->getCurrentBufferSizeSamples();
    const double rate = device->getCurrentSampleRate();
    if (frames <= 0 || rate <= 0.) {
        return pool;
    }
    while ((size_t) pool->threadCount() < limit) {
        auto worker = std::make_unique<MacRenderWorker>(*pool, group);
        if (!worker->start(frames, rate)) {
            break;
        }
        pool->addWorker(std::move(worker));
    }
  #else
    ignoreUnused(device, threadLimit);
  #endif
    return pool;
}

}
