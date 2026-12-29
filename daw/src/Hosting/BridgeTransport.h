#pragma once

#include <JuceHeader.h>

#if JUCE_MAC
#include <semaphore.h>

namespace Daw::Bridge {

constexpr int maxFrames = 8192;
constexpr int maxChannels = 32;
constexpr int capacity = 8;
constexpr int midiBytes = 32768;

struct Packet {
    juce::AudioPlayHead::PositionInfo position;
    juce::int64 start;
    int frames;
    int bytes;
    bool reset;
    juce::uint8 midi[midiBytes];
    float audio[maxChannels][maxFrames];
};

enum class Command { idle, capture, prepare, show, hide };

struct Shared {
    std::atomic<bool> ready { false };
    std::atomic<bool> failed { false };
    std::atomic<bool> quit { false };
    std::atomic<Command> command { Command::idle };
    std::atomic<unsigned> heartbeat { 0 };
    int pid = 0;
    double rate = 0;
    int block = 0;
    bool offline = false;
    int inputs = 0;
    int channels = 0;
    int latency = 0;
    // The host publishes input, the worker publishes output, then the host
    // recycles each packet only after reading its final sample.
    std::atomic<unsigned> submitted { 0 };
    std::atomic<unsigned> completed { 0 };
    Packet packets[capacity];
};

static_assert(std::atomic<bool>::is_always_lock_free);
static_assert(std::atomic<Command>::is_always_lock_free);
static_assert(std::atomic<unsigned>::is_always_lock_free);
static_assert(std::is_trivially_copyable_v<juce::AudioPlayHead::PositionInfo>);

class Transport {
public:
    explicit Transport(juce::File root);
    ~Transport();
    bool open(bool create);
    void signal() const { sem_post(wake); }
    void wait() const;

    const juce::File directory;
    Shared* shared = nullptr;

private:
    std::unique_ptr<juce::MemoryMappedFile> mapping;
    sem_t* wake = SEM_FAILED;
    juce::String name;
    bool owner = false;
};

class Stream {
public:
    explicit Stream(Transport& link) : transport(link) {}

    void process(juce::AudioBuffer<float>&, juce::MidiBuffer&, const juce::AudioPlayHead::PositionInfo&);
    void reset();
    std::atomic<int> misses { 0 };

private:
    bool submit(const juce::AudioBuffer<float>&, const juce::MidiBuffer&, const juce::AudioPlayHead::PositionInfo&);
    void receive(juce::AudioBuffer<float>&);
    void waitOffline(unsigned sequence);

    Transport& transport;
    unsigned read = 0;
    juce::int64 cursor = 0;
    juce::int64 firstSample = 0;
    bool resetPending = false;
};

}
#endif
