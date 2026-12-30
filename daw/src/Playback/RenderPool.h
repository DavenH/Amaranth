#pragma once

#include <atomic>
#include <memory>
#include <vector>

namespace juce {
class AudioIODevice;
}

namespace Daw {

// One producer, one active batch. Each index owns independent render state.
// The producer retains the batch and its outputs until finished() is true.
class RenderPool final {
public:
    struct Batch {
        virtual ~Batch() = default;
        virtual void render(int index) noexcept = 0;
    };

    // A backend starts each worker off the audio thread. Its destructor must
    // stop and join the thread. A wake must not allocate or take a mutex.
    struct Worker {
        virtual ~Worker() = default;
        virtual void wake() noexcept = 0;
    };

    // Configure only while idle. An empty pool runs entirely on the caller.
    // Stop submissions and finish the last batch before destroying the pool.
    void addWorker(std::unique_ptr<Worker> worker);
    int threadCount() const { return 1 + (int) workers.size(); }

    // The caller renders the first job and claims any other available work.
    // False means the batch was rejected. Never resubmit an accepted batch.
    [[nodiscard]] bool submit(Batch& batch, int count) noexcept;
    bool finished() const noexcept { return outstanding.load(std::memory_order_acquire) == 0; }

    // Called by a worker on wake. A late wake is harmless.
    void renderAvailable() noexcept;

private:
    Batch* current = nullptr;
    int size = 0;
    std::atomic<int> available { 0 };
    std::atomic<int> outstanding { 0 };
    // Destroy and join workers before any state they can access.
    std::vector<std::unique_ptr<Worker>> workers;
};

// Create after opening the device. Replace off the callback on device changes.
std::unique_ptr<RenderPool> makeRenderPool(juce::AudioIODevice* device, int threadLimit = 3);

}
