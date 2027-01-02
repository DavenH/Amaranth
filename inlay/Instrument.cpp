#include "Instrument.h"

#include "Algo/Pitch/PitchTracker.h"
#include "Algo/Pitch/RealTimePitchTracker.h"
#include "Audio/PitchedSample.h"
#include "UI/WaveformImage.h"
#include "Util/Util.h"

namespace Inlay {

using namespace juce;

AudioBuffer<float> Sample::previewMono() const {
    AudioBuffer<float> mono(1, audio.getNumSamples());
    mono.copyFrom(0, 0, audio, 0, 0, audio.getNumSamples());
    if (audio.getNumChannels() == 2) {
        mono.addFrom(0, 0, audio, 1, 0, audio.getNumSamples());
    }
    const float peak = mono.getMagnitude(0, mono.getNumSamples());
    if (peak > 0.f) {
        mono.applyGain(1.f / peak);
    }
    return mono;
}

namespace {

void analyse(Sample& source) {
    const int size = source.audio.getNumSamples();
    const auto channel = source.audio.getMagnitude(0, 0, size) > 0.f ? 0 : source.audio.getNumChannels() - 1;
    if (size < 5120 || source.audio.getMagnitude(channel, 0, size) < 0.0001f) {
        return;
    }

    // YIN's lag search stops at 1.5 kHz. Slow high notes for analysis only,
    // keeping all offsets and periods in the original sample coordinates.
    RealTimePitchTracker spectral;
    spectral.setSampleRate(roundToInt(source.rate));
    auto block = Buffer<float>(source.audio, channel).section(1024, 4096);
    spectral.write(block);
    const int estimate = spectral.update();
    source.spectralNote = estimate;
    const int octaveScale = estimate >= 84 ? 4 : estimate >= 81 ? 2 : 1;
    PitchedSample pitched(Buffer<float>(source.audio, channel));
    pitched.samplerate = roundToInt(source.rate / octaveScale);
    PitchTracker tracker;
    PitchTrackingRequest request;
    request.minFrequencyHz = jmax(20.f, pitched.samplerate / 3600.f);
    if (octaveScale > 1 || request.minFrequencyHz > 20.f) {
        tracker.setAlgo(PitchTracker::AlgoYin);
    }
    tracker.setRequest(request);
    tracker.setSample(&pitched);
    if (size < 8192) {
        tracker.yin();
    } else {
        tracker.trackPitch(false);
    }
    std::vector<float> lengths;
    for (const auto& frame : pitched.periods) {
        if (frame.period >= 2 && frame.period < size && frame.atonal < 10.f
                && frame.sampleOffset >= 0 && frame.sampleOffset < size) {
            lengths.push_back(frame.period);
            source.periods.push_back({ frame.sampleOffset, frame.period });
        }
    }
    if (lengths.size() < 3) {
        source.periods.clear();
        return;
    }
    auto middle = lengths.begin() + lengths.size() / 2;
    std::nth_element(lengths.begin(), middle, lengths.end());
    const float pitch = 69.f + 12.f * std::log2((float) source.rate / (*middle * 440.f));
    // Short periods amplify the tracker's residual. Accept sparse evidence
    // only when the independent spectral estimate agrees.
    if (!(pitch >= 0.f && pitch <= 127.f) || (lengths.size() * 2 < pitched.periods.size() && std::abs(pitch - estimate) > .5f)) {
        source.periods.clear();
    } else {
        source.pitch = pitch;
    }
}

std::shared_ptr<Sample> decode(AudioFormatManager& formats, const File& file, String& error) {
    auto sample = std::make_shared<Sample>();
    sample->file = file;
    std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader || reader->lengthInSamples < 2 || reader->lengthInSamples > 32000000
            || !reader->numChannels || !(reader->sampleRate >= 8000 && reader->sampleRate <= 384000)) {
        error = "Cannot load " + file.getFileName();
        return sample;
    }
    sample->rate = reader->sampleRate;
    const int length = (int) reader->lengthInSamples;
    sample->audio.setSize(jmin(2, (int) reader->numChannels), length);
    if (!reader->read(&sample->audio, 0, length, 0, true, true)) {
        sample->audio.setSize(0, 0);
        error = "Cannot read " + file.getFileName();
        return sample;
    }
    auto mono = sample->previewMono();
    sample->overview = Amaranth::WaveformImage::monochrome(Buffer<float>(mono, 0), 256, 120, Colours::white)
            .convertedToFormat(Image::SingleChannel);
    return sample;
}

Zone assign(const std::shared_ptr<Sample>& sample) {
    Zone zone;
    zone.sample = sample;
    zone.end = sample->audio.getNumSamples();
    const auto name = sample->file.getFileNameWithoutExtension();
    // Cycle's legacy lookup tables initialize lazily across plug-in instances.
    static CriticalSection lookup;
    const ScopedLock lock(lookup);
    const int named = Util::extractPitchFromFilename(name, false);
    int velocity = -1;
    for (const auto& token : StringArray::fromTokens(name, " _-", "")) {
        if (token.startsWithIgnoreCase("v") && token.length() > 1 && token.substring(1).containsOnly("0123456789")) {
            velocity = jlimit(1, 127, token.substring(1).getIntValue());
        } else if (token.length() <= 4) {
            velocity = jmax(velocity, Util::extractVelocityFromFilename(token));
        }
    }
    zone.velocity = velocity > 0 ? velocity : 127;
    // Accept an octave correction only with independent spectral and name evidence.
    const int spectral = sample->spectralNote;
    const int difference = roundToInt(sample->pitch) - spectral;
    if (sample->pitch >= 0 && named > 0 && (named == spectral || named + 12 == spectral)
            && std::abs(difference) == 12 && roundToInt(sample->pitch) != named
            && roundToInt(sample->pitch) != named + 12) {
        sample->pitch -= difference;
        for (auto& frame : sample->periods) {
            frame.length *= difference > 0 ? 2.f : .5f;
        }
    }
    const int detected = roundToInt(sample->pitch);
    if (detected >= 0) {
        zone.root = detected;
        zone.tune = roundToInt((detected - sample->pitch) * 100.f);
        zone.review = named > 0 && named != detected && named + 12 != detected;
    } else {
        // Cycle calls MIDI 60 C4. Strata names the same pitch C3.
        zone.root = named > 0 ? jmin(127, named + 12) : 60;
        zone.review = true;
    }
    return zone;
}

}

const Zone* Instrument::find(int note, int velocity) const {
    const Zone* last = nullptr;
    for (const auto& zone : zones) {
        if (zone.low <= note && note <= zone.high) {
            last = &zone;
            if (velocity <= zone.velocity) {
                break;
            }
        }
    }
    return last;
}

void Instrument::map(Splits splits) {
    // Reuse a boundary only if both neighbouring roots still share it.
    // New roots have no previous neighbours. Layers share their key range.
    std::array<Range<int>, 128> previous {};
    if (splits == Splits::Preserve) {
        for (const auto& zone : zones) {
            if (zone.low <= zone.root && zone.root <= zone.high && (zone.low > 0 || zone.high < 127)) {
                previous[zone.root] = { zone.low, zone.high + 1 };
            }
        }
    }
    std::stable_sort(zones.begin(), zones.end(), [](const Zone& a, const Zone& b) {
        return std::tie(a.root, a.velocity) < std::tie(b.root, b.velocity);
    });
    int low = 0;
    for (auto first = zones.begin(); first != zones.end();) {
        auto next = std::find_if(first, zones.end(), [first](const Zone& z) { return z.root != first->root; });
        int high = 127;
        if (next != zones.end()) {
            const int edge = previous[first->root].getEnd();
            high = edge > first->root && edge <= next->root && previous[next->root].getStart() == edge
                    ? edge - 1 : (first->root + next->root) / 2;
        }
        const bool duplicate = std::adjacent_find(first, next, [](const Zone& a, const Zone& b) {
            return a.velocity == b.velocity;
        }) != next;
        for (auto it = first; it != next; ++it) {
            if (duplicate) {
                it->velocity = (int) ((it - first + 1) * 127 / (next - first));
                it->review = true;
            }
            it->low = low;
            it->high = high;
        }
        low = high + 1;
        first = next;
    }
}

int Instrument::boundary(int index, bool lower) const {
    const int root = zones[index].root;
    while (isPositiveAndBelow(index, (int) zones.size()) && zones[index].root == root) {
        index += lower ? -1 : 1;
    }
    return lower ? index + 1 : index;
}

Range<int> Instrument::choices(int index, bool lower) const {
    const int edge = boundary(index, lower);
    if (edge == 0) {
        return { 0, 1 };
    }
    if (edge == (int) zones.size()) {
        return { 127, 128 };
    }
    const int offset = lower ? 1 : 0;
    return { zones[edge - 1].root + offset, zones[edge].root + offset };
}

void Instrument::split(int index, int low) {
    if (index <= 0 || index >= (int) zones.size()) {
        return;
    }
    const int before = zones[index - 1].root;
    const int after = zones[index].root;
    if (before == after) {
        return;
    }
    low = jlimit(before + 1, after, low);
    for (int i = index - 1; i >= 0 && zones[i].root == before; --i) {
        zones[i].high = low - 1;
    }
    for (int i = index; i < (int) zones.size() && zones[i].root == after; ++i) {
        zones[i].low = low;
    }
}

void Import::load(const StringArray& paths, const Instrument& current, std::atomic<bool>& cancelled,
        Range<int> region, int relink) {
    if (paths.isEmpty()) {
        return;
    }
    AudioFormatManager formats;
    formats.registerBasicFormats();
    Array<File> files;
    const File first(paths[0]);
    const bool single = paths.size() == 1 && !first.isDirectory();
    result.name = first.isDirectory() ? first.getFileName() : first.getFileNameWithoutExtension();
    for (const auto& path : paths) {
        const File file(path);
        if (file.isDirectory()) {
            for (const auto& child : RangedDirectoryIterator(file, true, formats.getWildcardForAllFormats(),
                    File::findFiles | File::ignoreHiddenFiles, File::FollowSymlinks::no)) {
                if (cancelled.load()) {
                    return;
                }
                files.add(child.getFile());
            }
        } else {
            files.add(file);
        }
    }
    if (files.isEmpty()) {
        error = "No readable samples";
        return;
    }
    if (single && !current.zones.empty()) {
        result = current;
    }
    int64 frames = 0;
    for (const auto& zone : result.zones) {
        frames += zone.sample->audio.getNumSamples();
    }
    action = single ? Action::Add : Action::ReplaceMap;
    bool remap = !single;
    const Sample* imported = nullptr;
    for (const auto& file : files) {
        if (cancelled.load()) {
            return;
        }
        auto sample = decode(formats, file, error);
        frames += sample->audio.getNumSamples();
        if (frames > 128000000) {
            error = "Sample set exceeds memory limit";
        }
        if (error.isNotEmpty()) {
            return;
        }
        if (single && isPositiveAndBelow(relink, (int) current.zones.size())) {
            auto& original = result.zones[relink];
            if (original.end > sample->audio.getNumSamples()) {
                error = "Replacement ends before the saved trim";
                return;
            }
            sample->periods = original.sample->periods;
            sample->pitch = original.sample->pitch;
            original.sample = sample;
            action = Action::Relink;
            selection = relink;
            return;
        }
        imported = sample.get();
        analyse(*sample);
        auto zone = assign(sample);
        if (single && !region.isEmpty()) {
            zone.start = jlimit(0, zone.end - 1, region.getStart());
            zone.end = jlimit(zone.start + 1, zone.end, region.getEnd());
        }
        auto same = std::find_if(result.zones.begin(), result.zones.end(), [&](const Zone& other) {
            return other.root == zone.root && other.velocity == zone.velocity;
        });
        if (same != result.zones.end() && single) {
            action = Action::Replace;
            zone.low = same->low;
            zone.high = same->high;
            *same = zone;
        } else {
            if (same != result.zones.end()) {
                zone.review = true;
            }
            result.zones.push_back(zone);
            remap = true;
        }
    }
    if (remap) {
        result.map(single ? Instrument::Splits::Preserve : Instrument::Splits::Midpoints);
        for (const auto& zone : result.zones) {
            if (zone.velocity < 1) {
                error = "More layers than MIDI velocities at one root";
                return;
            }
        }
    }
    selection = (int) result.zones.size() / 2;
    for (int i = 0; i < (int) result.zones.size(); ++i) {
        if (single ? result.zones[i].sample.get() == imported : result.zones[i].review) {
            selection = i;
            break;
        }
    }
}

ValueTree Instrument::save() const {
    ValueTree tree("Inlay", { { "name", name } });
    for (const auto& z : zones) {
        ValueTree item("Zone", { { "file", z.sample->file.getFullPathName() }, { "root", z.root },
                { "low", z.low }, { "high", z.high }, { "velocity", z.velocity }, { "tune", z.tune },
                { "start", z.start }, { "end", z.end }, { "pitch", z.sample->pitch } });
        MemoryOutputStream frames;
        for (const auto& period : z.sample->periods) {
            frames.writeInt(period.frame);
            frames.writeFloat(period.length);
        }
        item.setProperty("review", z.review, nullptr);
        item.setProperty("periods", frames.getMemoryBlock(), nullptr);
        tree.appendChild(item, nullptr);
    }
    return tree;
}

Instrument Instrument::restore(const ValueTree& state, String& error) {
    AudioFormatManager formats;
    formats.registerBasicFormats();
    Instrument result;
    result.name = state["name"].toString();
    int64 frames = 0;
    for (const auto& item : state) {
        const auto path = item["file"].toString();
        if (!item.hasType("Zone") || !File::isAbsolutePath(path)) {
            continue;
        }
        auto sample = decode(formats, File(path), error);
        frames += sample->audio.getNumSamples();
        if (frames > 128000000) {
            error = "Sample set exceeds memory limit";
            return {};
        }
        sample->pitch = item["pitch"];
        if (const auto* data = item["periods"].getBinaryData()) {
            MemoryInputStream stream(*data, false);
            while (stream.getNumBytesRemaining() >= 8) {
                const int offset = stream.readInt();
                const float length = stream.readFloat();
                if (offset >= 0 && length >= 2.f && length < 32000000.f) {
                    sample->periods.push_back({ offset, length });
                }
            }
        }
        Zone z;
        z.sample = sample;
        z.review = item["review"];
        z.root = jlimit(0, 127, (int) item["root"]);
        z.velocity = jlimit(1, 127, (int) item["velocity"]);
        z.low = jlimit(0, z.root, (int) item["low"]);
        z.high = jlimit(z.root, 127, (int) item["high"]);
        z.tune = jlimit(-99, 99, (int) item["tune"]);
        z.end = jmax(1, (int) item["end"]);
        if (sample->audio.getNumSamples()) {
            z.end = jmin(z.end, sample->audio.getNumSamples());
        }
        z.start = jlimit(0, z.end - 1, (int) item["start"]);
        result.zones.push_back(z);
    }
    return result;
}

}
