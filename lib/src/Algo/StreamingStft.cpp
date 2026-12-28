#include <stdexcept>

#include "Algo/StreamingStft.h"

namespace Amaranth {

using namespace juce;

void StftInput::push(const AudioBuffer<float>& audio, int64 start, bool reset, uint64 revision, uint64 pass) noexcept {
    if (audio.getNumChannels() == 0) {
        return;
    }
    for (int offset = 0; offset < audio.getNumSamples(); offset += frames) {
        auto write = fifo.write(1);
        if (write.blockSize1 == 0) {
            discontinuity = true;
            return;
        }
        auto& packet = packets[write.startIndex1];
        packet.start = start + offset;
        packet.revision = revision;
        packet.pass = pass;
        packet.count = jmin(frames, audio.getNumSamples() - offset);
        packet.reset = discontinuity || (reset && offset == 0);
        discontinuity = false;
        for (int ch = 0; ch < 2; ++ch) {
            const int source = jmin(ch, audio.getNumChannels() - 1);
            FloatVectorOperations::copy(packet.samples[ch], audio.getReadPointer(source, offset), packet.count);
        }
    }
}

static int checkedHop(int size, int stride) {
    if (size < 8 || !isPowerOfTwo(size) || stride < 1 || stride > size) {
        throw std::invalid_argument("STFT requires a power-of-two window and a hop within that window");
    }
    return stride;
}

StreamingStft::StreamingStft(int size, int stride, Start start) :
        hop     (checkedHop(size, stride))
    ,   padding (start == Start::PadLeft ? (size - hop) / 2 : 0)
    ,   history (2, size)
    ,   window  (size)
    ,   work    (size)
    ,   power   (size / 2 - 1)
    ,   right   (size / 2 - 1) {
    fft.allocate(size);
    window.hann();
    // Transform divides by N. Normalize a bin-centred full-scale sine to unity.
    window.mul(2.f * size / window.sum());
}

void StreamingStft::drain(StftInput& input, const Sink& sink) {
    const int count = input.fifo.getNumReady();
    for (int i = 0; i < count; ++i) {
        auto read = input.fifo.read(1);
        consume(input.packets[read.startIndex1], sink);
    }
}

void StreamingStft::consume(const StftInput::Packet& packet, const Sink& sink) {
    if (packet.reset || next != packet.start || currentRevision != packet.revision || currentPass != packet.pass) {
        currentPass = packet.pass;
        currentRevision = packet.revision;
        first = true;
        filled = padding;
        history.clear(0, padding);
        next = packet.start;
    }
    for (int offset = 0; offset < packet.count;) {
        const int count = jmin(windowSize() - filled, packet.count - offset);
        for (int ch = 0; ch < 2; ++ch) {
            history.copyFrom(ch, filled, packet.samples[ch] + offset, count);
        }
        filled += count;
        offset += count;
        next += count;
        if (filled == windowSize()) {
            analyze();
            sink(next, power, first);
            first = false;
            filled -= hop;
            for (int ch = 0; ch < 2; ++ch) {
                auto* samples = history.getWritePointer(ch);
                std::memmove(samples, samples + hop, sizeof(float) * filled);
            }
        }
    }
}

void StreamingStft::analyze() {
    // Keep writing transparent hops through rests without transforming silent windows.
    if (history.getSample(0, 0) == 0.f && history.getMagnitude(0, windowSize()) == 0.f) {
        power.zero();
        return;
    }
    for (int ch = 0; ch < 2; ++ch) {
        Buffer<float>(history, ch).copyTo(work);
        work.mul(window);
        fft.forwardPower(work, ch == 0 ? power : right);
    }
    power.add(right).mul(0.5f);
}

}
