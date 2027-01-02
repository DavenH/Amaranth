#pragma once

#include <atomic>

namespace Amaranth {

// The worker and callback own one slot each. The remaining slot can be
// exchanged even while transport is stopped, dropping obsolete edits.
template <class T>
class PreparedSlots {
public:
    void reset() {
        reading = 0;
        writing = 1;
        published = 2;
    }

    T& current() { return slots[reading]; }
    T& next() { return slots[writing]; }

    void publish() { writing = published.exchange(writing | ready) & ~ready; }

    bool consume() {
        if (!(published.load() & ready)) {
            return false;
        }
        reading = published.exchange(reading) & ~ready;
        return true;
    }

private:
    static constexpr int ready = 4;
    T slots[3];
    int reading {};
    int writing { 1 };
    std::atomic<int> published { 2 };
};

}
