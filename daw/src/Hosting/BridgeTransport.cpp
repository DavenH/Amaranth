#include "Hosting/BridgeTransport.h"

#if JUCE_MAC
#include <fcntl.h>
#include <unistd.h>

namespace Daw::Bridge {

using namespace juce;

Transport::Transport(File root) :
        directory(std::move(root))
    ,   name("/strata-" + directory.getFileName().getLastCharacters(16)) {}

Transport::~Transport() {
    if (wake != SEM_FAILED) {
        sem_close(wake);
        if (owner) {
            sem_unlink(name.toRawUTF8());
        }
    }
    mapping.reset();
    if (owner) {
        directory.deleteRecursively(false);
    }
}

bool Transport::open(bool create) {
    owner = create;
    const auto file = directory.getChildFile("audio");
    if (create) {
        FileOutputStream output(file);
        if (!output.openedOk() || !output.setPosition(sizeof(Shared) - 1) || !output.writeByte(0)) {
            return false;
        }
    }
    if (file.getSize() != sizeof(Shared)) {
        return false;
    }
    mapping = std::make_unique<MemoryMappedFile>(file, MemoryMappedFile::readWrite);
    if (!mapping->getData()) {
        return false;
    }
    shared = static_cast<Shared*>(mapping->getData());
    if (create) {
        new (shared) Shared {};
    }
    wake = sem_open(name.toRawUTF8(), create ? O_CREAT | O_EXCL : 0, 0600, 0);
    return wake != SEM_FAILED;
}

void Transport::wait() const {
    while (sem_wait(wake) < 0 && errno == EINTR) {}
}

void Stream::reset() {
    // Move beyond any outstanding delayed audio without reclaiming a packet
    // that may still be owned by the worker.
    cursor += 2 * maxFrames;
    firstSample = cursor;
    resetPending = true;
}

bool Stream::submit(const AudioBuffer<float>& audio, const MidiBuffer& midi, const AudioPlayHead::PositionInfo& position) {
    auto& shared = *transport.shared;
    const auto sequence = shared.submitted.load();
    if (sequence - read >= capacity || midi.data.size() > midiBytes || audio.getNumSamples() > maxFrames) {
        resetPending = true;
        return false;
    }
    auto& packet = shared.packets[sequence % capacity];
    packet.position = position;
    packet.start = cursor;
    packet.frames = audio.getNumSamples();
    packet.reset = std::exchange(resetPending, false);
    packet.bytes = midi.data.size();
    if (packet.bytes > 0) {
        std::memcpy(packet.midi, midi.data.begin(), (size_t) packet.bytes);
    }
    for (int ch = 0; ch < shared.inputs; ++ch) {
        FloatVectorOperations::copy(packet.audio[ch], audio.getReadPointer(ch), packet.frames);
    }
    shared.submitted.store(sequence + 1);
    transport.signal();
    return true;
}

void Stream::waitOffline(unsigned sequence) {
    auto& shared = *transport.shared;
    const auto deadline = Time::getMillisecondCounterHiRes() + 3000.;
    while (shared.completed.load() != sequence && !shared.failed.load()) {
        if (Time::getMillisecondCounterHiRes() > deadline) {
            shared.failed = true;
            return;
        }
        usleep(100);
    }
}

void Stream::receive(AudioBuffer<float>& audio) {
    auto& shared = *transport.shared;
    const auto begin = cursor - (shared.offline ? 0 : 2 * shared.block);
    const auto end = begin + audio.getNumSamples();
    const auto completed = shared.completed.load();
    int copied = 0;
    // A loop or a final partial block can split either side of a packet.
    while (read != completed) {
        const auto& packet = shared.packets[read % capacity];
        const auto start = jmax(begin, packet.start);
        const auto stop = jmin(end, packet.start + packet.frames);
        if (stop > start) {
            for (int ch = 0; ch < audio.getNumChannels(); ++ch) {
                audio.copyFrom(ch, (int) (start - begin), packet.audio[ch] + (start - packet.start), (int) (stop - start));
            }
            copied += (int) (stop - start);
        }
        if (packet.start + packet.frames > end) {
            break;
        }
        ++read;
    }
    if (begin >= firstSample && copied < audio.getNumSamples()) {
        ++misses;
    }
}

void Stream::process(AudioBuffer<float>& audio, MidiBuffer& midi, const AudioPlayHead::PositionInfo& position) {
    auto& shared = *transport.shared;
    const bool sent = !shared.failed.load() && submit(audio, midi, position);
    audio.clear();
    midi.clear();
    if (shared.offline) {
        if (!sent) {
            shared.failed = true;
        }
        waitOffline(shared.submitted.load());
    }
    if (!shared.failed.load()) {
        receive(audio);
    }
    cursor += audio.getNumSamples();
}

}
#endif
