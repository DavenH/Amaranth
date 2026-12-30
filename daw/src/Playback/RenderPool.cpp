#include "Playback/RenderPool.h"

namespace Daw {

static_assert(std::atomic<int>::is_always_lock_free);

void RenderPool::addWorker(std::unique_ptr<Worker> worker) {
    if (worker) {
        workers.push_back(std::move(worker));
    }
}

bool RenderPool::submit(Batch& batch, int count) noexcept {
    if (count < 0 || !finished()) {
        return false;
    }
    if (count == 0) {
        return true;
    }

    outstanding.store(count, std::memory_order_relaxed);
    if (count == 1 || workers.empty()) {
        for (int i = 0; i < count; ++i) {
            batch.render(i);
        }
        outstanding.store(0, std::memory_order_release);
        return true;
    }

    current = &batch;
    size = count;
    available.store(count - 1, std::memory_order_release);
    for (int i = 0; i < count - 1 && i < (int) workers.size(); ++i) {
        workers[i]->wake();
    }
    batch.render(0);
    renderAvailable();
    outstanding.fetch_sub(1, std::memory_order_release);
    return true;
}

void RenderPool::renderAvailable() noexcept {
    int remaining = available.load(std::memory_order_relaxed);
    while (remaining > 0) {
        // Claim before reading any batch data. Even a worker delayed across
        // batches can only read the batch whose counter it decremented.
        if (available.compare_exchange_weak(remaining, remaining - 1, std::memory_order_acquire,
                                            std::memory_order_relaxed)) {
            current->render(size - remaining);
            outstanding.fetch_sub(1, std::memory_order_release);
            remaining = available.load(std::memory_order_relaxed);
        }
    }
}

}
