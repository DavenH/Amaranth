#include <catch2/catch_test_macros.hpp>
#include <JuceHeader.h>

#include "Playback/RenderPool.h"

namespace {

using namespace Daw;
using namespace juce;

// The test driver can delay notifications without opening a physical device.
class TestWorker final : public RenderPool::Worker, private Thread {
public:
    explicit TestWorker(RenderPool& target) : Thread("Test mixer"), pool(target) {
        REQUIRE(startThread());
    }

    ~TestWorker() override {
        signalThreadShouldExit();
        notify();
        waitForThreadToExit(-1);
    }

    void wake() noexcept override { notify(); }

private:
    void run() override {
        for (;;) {
            wait(-1);
            if (threadShouldExit()) {
                return;
            }
            pool.renderAvailable();
        }
    }

    RenderPool& pool;
};

struct Channels final : RenderPool::Batch {
    static constexpr int tracks = 17;
    std::array<std::atomic<int>, tracks> calls {};
    std::array<float, tracks> samples {};
    int pass = 0;

    void render(int index) noexcept override {
        ++calls[index];
        samples[index] = (float) (pass * tracks + index);
    }
};

bool completed(RenderPool& pool) {
    const auto deadline = Time::getMillisecondCounterHiRes() + 2000;
    while (!pool.finished() && Time::getMillisecondCounterHiRes() < deadline) {
        Thread::yield();
    }
    return pool.finished();
}

TEST_CASE("Mixer batches publish each independent output once across adjacent blocks", "[daw][render-pool]") {
    Channels batch;
    auto pool = makeRenderPool(nullptr);
    SECTION("No device") {
        REQUIRE(pool->threadCount() == 1);
    }
    SECTION("Delayed notifications and varying block workloads") {
        pool->addWorker(std::make_unique<TestWorker>(*pool));
        pool->addWorker(std::make_unique<TestWorker>(*pool));
    }
    std::array<int, Channels::tracks> expected {};
    for (int i = 1; i <= 512; ++i) {
        batch.pass = i;
        const int tracks = i % (Channels::tracks + 1);
        REQUIRE(pool->submit(batch, tracks));
        REQUIRE(completed(*pool));
        for (int ch = 0; ch < Channels::tracks; ++ch) {
            if (ch < tracks) {
                ++expected[ch];
                REQUIRE(batch.samples[ch] == (float) (i * Channels::tracks + ch));
            }
            REQUIRE(batch.calls[ch].load() == expected[ch]);
        }
    }
}

TEST_CASE("An unfinished mixer chain cannot be replaced by a new batch", "[daw][render-pool]") {
    struct Held final : RenderPool::Batch {
        WaitableEvent started, release;
        bool onWorker = false;

        void render(int index) noexcept override {
            if (index == 0) {
                onWorker = started.wait(1000);
            } else {
                started.signal();
                release.wait(2000);
            }
        }
    } held;
    Channels next;
    RenderPool pool;
    pool.addWorker(std::make_unique<TestWorker>(pool));
    REQUIRE(pool.submit(held, 2));
    CHECK(held.onWorker);
    CHECK_FALSE(pool.finished());
    CHECK_FALSE(pool.submit(next, 2));
    held.release.signal();
    REQUIRE(completed(pool));
    REQUIRE(pool.submit(next, 2));
    REQUIRE(completed(pool));
    CHECK(next.calls[0].load() == 1);
    CHECK(next.calls[1].load() == 1);
}

#if JUCE_MAC
TEST_CASE("Mixer workers join the open output device workgroup", "[daw][render-pool][.device]") {
    ScopedJuceInitialiser_GUI gui;
    AudioDeviceManager devices;
    REQUIRE(devices.initialiseWithDefaultDevices(0, 2).isEmpty());
    auto* device = devices.getCurrentAudioDevice();
    REQUIRE(device != nullptr);
    const auto limit = device->getWorkgroup().getMaxParallelThreadCount();
    if (limit < 2) {
        SKIP("The device has no parallel workgroup");
    }
    struct Probe final : RenderPool::Batch {
        WaitableEvent rendered;
        bool concurrent = false;
        void render(int index) noexcept override {
            if (index == 0) {
                concurrent = rendered.wait(1000);
            } else {
                rendered.signal();
            }
        }
    };
    REQUIRE(makeRenderPool(device, 1)->threadCount() == 1);
    for (int requested : { 2, 3, 8, 2 }) {
        Probe probe;
        auto pool = makeRenderPool(device, requested);
        REQUIRE(pool->threadCount() == jmin(requested, (int) limit));
        REQUIRE(pool->submit(probe, 2));
        REQUIRE(completed(*pool));
        CHECK(probe.concurrent);
    }
}
#endif

}
