#include "SampleStream.h"

#include <map>

#include "PreparedSlots.h"

namespace Amaranth {

using namespace juce;

namespace {

constexpr int pageFrames = 16384;
static_assert(std::atomic<uint64_t>::is_always_lock_free);
std::atomic<uint32_t> nextId { 1 };

struct Source {
    File file;
    Time modified;
    int frames, channels, guard;
    double rate;

    std::unique_ptr<AudioFormatReader> open(AudioFormatManager& formats) const {
        if (file.getLastModificationTime() != modified) {
            return {};
        }
        std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
        if (!reader || reader->lengthInSamples != frames || reader->sampleRate != rate
                || jmin(2, (int) reader->numChannels) != channels) {
            return {};
        }
        return reader;
    }
};

}

bool CachedAudio::load(AudioFormatManager& formats, const File& path, int maxFrames) {
    *this = {};
    file = path;
    modified = file.getLastModificationTime();
    std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader || reader->lengthInSamples < 2 || reader->lengthInSamples > maxFrames
            || !reader->numChannels || !(reader->sampleRate >= 8000 && reader->sampleRate <= 384000)) {
        return false;
    }
    rate = reader->sampleRate;
    const int length = (int) reader->lengthInSamples;
    audio.setSize(jmin(2, (int) reader->numChannels), length);
    if (!reader->read(&audio, 0, length, 0, true, true)) {
        audio.setSize(0, 0);
        return false;
    }
    frames = endFrame = length;
    first = startFrame = guard = 0;
    id = 0;
    return true;
}

bool CachedAudio::prepareAttack(const CachedAudio& source, int start, double seconds, int padding) {
    if (this == &source || !isPositiveAndBelow(start, source.frames) || !(seconds > 0) || padding < 0) {
        return false;
    }
    CachedAudio prepared;
    prepared.file = source.file;
    prepared.frames = source.frames;
    prepared.rate = source.rate;
    prepared.modified = source.modified;
    prepared.guard = jmin(padding, source.frames);
    prepared.startFrame = start;
    const int remaining = source.frames - start;
    const int duration = roundToInt(jmin((double) remaining, source.rate * seconds));
    prepared.endFrame = start + jmax(1, duration);
    const int firstFrame = jmax(0, start - prepared.guard);
    prepared.first = firstFrame;
    const int length = prepared.endFrame + jmin(prepared.guard, source.frames - prepared.endFrame) - firstFrame;
    auto& attack = prepared.audio;
    attack.setSize(source.audio.getNumChannels(), length);
    if (firstFrame >= source.first && firstFrame + length <= source.first + source.audio.getNumSamples()) {
        for (int ch = 0; ch < attack.getNumChannels(); ++ch) {
            attack.copyFrom(ch, 0, source.audio, ch, firstFrame - source.first, length);
        }
    } else {
        AudioFormatManager formats;
        formats.registerBasicFormats();
        Source info { source.file, source.modified, source.frames, attack.getNumChannels(), prepared.guard, source.rate };
        auto reader = info.open(formats);
        if (!reader || !reader->read(&attack, 0, length, firstFrame, true, true)) {
            return false;
        }
    }
    prepared.id = nextId.fetch_add(1);
    *this = std::move(prepared);
    return true;
}

bool CachedAudio::makeResident() {
    if (!streamed()) {
        return frames > 0;
    }
    AudioBuffer<float> full;
    if (!readAll(full)) {
        return false;
    }
    audio = std::move(full);
    id = 0;
    first = startFrame = guard = 0;
    endFrame = frames;
    return true;
}

bool CachedAudio::readAll(AudioBuffer<float>& destination) const {
    if (!streamed()) {
        destination.makeCopyOf(audio);
        return frames > 0;
    }
    AudioFormatManager formats;
    formats.registerBasicFormats();
    Source info { file, modified, frames, audio.getNumChannels(), guard, rate };
    auto reader = info.open(formats);
    if (!reader) {
        return false;
    }
    destination.setSize(info.channels, frames);
    return reader->read(&destination, 0, frames, 0, true, true);
}

struct SampleStream::Catalog {
    CriticalSection lock;
    std::map<uint32_t, Source> sources;
};

struct SampleStream::Lane {
    struct Page {
        uint64_t tag {};
        int first {};
        bool failed {};
        AudioBuffer<float> audio;
    };

    // The callback publishes one source ID and absolute page in a single store.
    std::atomic<uint64_t> request {};
    PreparedSlots<Page> banks[2];

    // Worker-only state. No pointers into the instrument or voice snapshot.
    uint64_t delivered[2] {};
    uint32_t source {};
    std::unique_ptr<AudioFormatReader> reader;
    int guard {};
};

SampleStream::SampleStream(int laneCount) :
        Thread  ("Sample read-ahead")
    ,   count   (laneCount)
    ,   lanes   (std::make_unique<Lane[]>(count))
    ,   catalog (std::make_unique<Catalog>()) {}

SampleStream::~SampleStream() {
    stopThread(-1);
}

void SampleStream::prepare(const std::vector<const CachedAudio*>& sources) {
    std::map<uint32_t, Source> next;
    for (const auto* s : sources) {
        if (s->streamed()) {
            next.emplace(s->id, Source { s->file, s->modified, s->frames, s->audio.getNumChannels(), s->guard, s->rate });
        }
    }
    const bool needed = !next.empty();
    {
        const ScopedLock lock(catalog->lock);
        catalog->sources.swap(next);
    }
    if (needed && !isThreadRunning()) {
        formats.registerBasicFormats();
        startThread(Priority::high);
    }
}

SampleStream::Window SampleStream::read(int index, const CachedAudio& source, int frame, bool offline) {
    if (!isPositiveAndBelow(index, count) || !isPositiveAndBelow(frame, source.frames)) {
        return { nullptr, 0, 0, true };
    }
    if (!source.streamed()) {
        release(index);
        return { &source.audio, 0, source.frames };
    }
    auto& lane = lanes[index];
    const bool cached = frame >= source.startFrame && frame < source.endFrame;
    const int target = cached ? source.endFrame : frame;
    const uint64_t tag = ((uint64_t) source.id << 32) | (uint32_t) (target / pageFrames);
    lane.request.store(target < source.frames ? tag : 0);
    if (cached) {
        return { &source.audio, source.first, source.endFrame };
    }

    auto& bank = lane.banks[tag & 1];
    for (;;) {
        bank.consume();
        const auto& page = bank.current();
        if (page.tag == tag) {
            return { page.failed ? nullptr : &page.audio, page.first,
                    jmin(source.frames, (target / pageFrames + 1) * pageFrames), page.failed };
        }
        if (!offline) {
            return {};
        }
        if (!isThreadRunning()) {
            return { nullptr, 0, 0, true };
        }
        Thread::sleep(1);
    }
}

void SampleStream::release(int index) {
    if (isPositiveAndBelow(index, count) && lanes[index].request.load() != 0) {
        lanes[index].request.store(0);
    }
}

bool SampleStream::service(Lane& lane, uint64_t request, int ahead) {
    const auto id = (uint32_t) (request >> 32);
    if (!id) {
        lane.reader.reset();
        lane.source = 0;
        return false;
    }
    const uint64_t tag = request + ahead;
    const int bank = (int) (tag & 1);
    if (lane.delivered[bank] == tag) {
        return false;
    }
    if (lane.source != id) {
        Source source {};
        {
            const ScopedLock lock(catalog->lock);
            const auto found = catalog->sources.find(id);
            if (found != catalog->sources.end()) {
                source = found->second;
            }
        }
        lane.source = id;
        lane.guard = source.guard;
        lane.reader = source.frames ? source.open(formats) : nullptr;
    }

    auto& page = lane.banks[bank].next();
    const int position = (int) (uint32_t) tag * pageFrames;
    page.tag = tag;
    page.first = jmax(0, position - lane.guard);
    page.failed = true;
    if (lane.reader && position < lane.reader->lengthInSamples) {
        const int end = jmin((int) lane.reader->lengthInSamples, position + pageFrames + lane.guard);
        page.audio.setSize(jmin(2, (int) lane.reader->numChannels), end - page.first, false, false, true);
        page.failed = !lane.reader->read(&page.audio, 0, end - page.first, page.first, true, true);
    }
    lane.banks[bank].publish();
    lane.delivered[bank] = tag;
    return true;
}

void SampleStream::run() {
    while (!threadShouldExit()) {
        bool active = false;
        bool worked = false;
        // Give every voice its current page before speculatively filling the next.
        for (int ahead : { 0, 1 }) {
            for (int i = 0; i < count && !threadShouldExit(); ++i) {
                const auto request = lanes[i].request.load();
                active |= request != 0;
                worked |= service(lanes[i], request, ahead);
            }
        }
        if (!worked) {
            wait(active ? 2 : 10);
        }
    }
}

}
