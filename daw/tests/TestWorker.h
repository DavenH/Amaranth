#pragma once

#include <catch2/catch_test_macros.hpp>
#include <JuceHeader.h>

#include "Playback/RenderPool.h"

namespace Daw {

// The test driver can delay notifications without opening a physical device.
class TestWorker final : public RenderPool::Worker, private juce::Thread {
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

}
