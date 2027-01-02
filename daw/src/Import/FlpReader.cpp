#include <optional>

#include "Import/Flp.h"

namespace Daw::Flp {

using namespace juce;

namespace {

using Bytes = Span<const uint8>;

int word(Bytes data, size_t index = 0) {
    return ByteOrder::littleEndianShort(data.data() + index);
}

int64 number(Bytes data, size_t index = 0) {
    return ByteOrder::littleEndianInt(data.data() + index);
}

class Stream {
public:
    explicit Stream(Bytes bytes) : data(bytes) {}

    bool empty() const { return data.empty(); }

    Bytes take(size_t length) {
        if (length > data.size()) {
            throw String("Truncated FL Studio event");
        }
        Bytes result(data.data(), length);
        data = Bytes(data.data() + length, data.size() - length);
        return result;
    }

    size_t length() {
        size_t size = 0;
        for (int shift = 0; shift <= 28; shift += 7) {
            const auto byte = take(1)[0];
            size |= size_t(byte & 127) << shift;
            if (byte < 128) {
                return size;
            }
        }
        throw String("Invalid FL Studio event length");
    }

private:
    Bytes data;
};

template <typename Visitor>
void visitProject(Bytes data, bool extended, Visitor&& visit) {
    Stream stream(data);
    auto header = stream.take(22);
    if (memcmp(header.data(), "FLhd", 4) || number(header, 4) != 6 || word(header, 8) != 0
            || memcmp(header.data() + 14, "FLdt", 4) || number(header, 18) != data.size() - 22) {
        throw String("Invalid FL Studio project header");
    }
    int remaining = 1000000;
    while (!stream.empty()) {
        if (--remaining < 0) {
            throw String("Too many FL Studio events");
        }
        const int id = stream.take(1)[0];
        int kind = id >> 6;
        if (id == 172) {
            if (!extended) {
                throw String("Extended FL Studio events are unsupported");
            }
            kind = (int) (number(stream.take(4)) >> 30);
        }
        auto value = stream.take(kind == 3 ? stream.length() : size_t(1) << kind);
        if (id != 172 && !visit(id, value)) {
            break;
        }
    }
}

class Reader {
public:
    Song decode(Bytes data) {
        if (data.size() < 22 || !word(data, 12)) {
            throw String("Invalid FL Studio timing");
        }
        song.ppq = word(data, 12);
        visitProject(data, false, [this](int id, Bytes value) {
            event(id, value);
            return true;
        });
        return std::move(song);
    }

private:
    String text(Bytes v) const {
        if (v.size() > 8192 || (song.unicode && v.size() % 2)) {
            throw String("Invalid FL Studio text field");
        }
        if (v.empty()) {
            return {};
        }
        if (song.unicode) {
            // FL text events are UTF-16LE without a BOM.
            MemoryOutputStream utf16;
            utf16.writeByte((char) 0xff);
            utf16.writeByte((char) 0xfe);
            utf16.write(v.data(), v.size());
            return String::createStringFromData(utf16.getData(), (int) utf16.getDataSize());
        }
        return String::createStringFromData(v.data(), (int) v.size());
    }

    void records(Bytes data, bool notes) {
        Stream stream(data);
        while (!stream.empty()) {
            const auto v = stream.take(notes ? (compact ? 20 : 24) : 12);
            const int ch = word(v, 6);
            const int code = word(v, 4);
            if (notes) {
                auto length = number(v, 8);
                const int pitch = compact ? v[12] : word(v, 12);
                const int velocity = v[compact ? 17 : 21];
                const bool slide = (code & 8) != 0;
                const int colour = v[compact ? 15 : 19] & 15;
                // FL stores a step trigger without a note-off. Give it one sixteenth on the roll.
                if (!length && code == 0x4000 && velocity && pitch <= 127) {
                    length = jmax(1, song.ppq / 4);
                    song.warnings.addIfNotAlreadyThere("Converted step triggers to sixteenth notes");
                }
                if (!length || length >= 0x80000000 || pitch > 127 || (!velocity && !slide)) {
                    song.warnings.addIfNotAlreadyThere("Skipped unsupported step or note events");
                    continue;
                }
                pattern->lanes[{ ch, -1 }].push_back({ number(v), length, pitch, jmin(127, velocity),
                        colour, slide });
            } else if (code >= 0x9000 && code < 0x9080 && number(v, 8) <= 127) {
                pattern->lanes[{ ch, code & 127 }].push_back({ number(v), 0, code & 127, v[8] });
            } else {
                song.warnings.addIfNotAlreadyThere("Skipped non-MIDI pattern automation");
            }
        }
    }

    void playlist(Bytes data) {
        if (hasPlaylist) {
            song.warnings.addIfNotAlreadyThere("Only the first arrangement was imported");
            return;
        }
        hasPlaylist = true;
        Stream stream(data);
        while (!stream.empty()) {
            const auto v = stream.take(compact ? 28 : version >= 21 ? 60 : 32);
            if (!number(v, 8)) {
                continue;
            }
            // Old block playlists encode the pattern in the reversed row.
            // In 28-byte items the two row bytes straddle the colour byte.
            if (!word(v, 4) && (word(v, 6) == 20480 || word(v, 6) == 24576)) {
                const int row = compact ? v[12] + 256 * v[14] : word(v, 12);
                song.playlist.push_back({ 999 - row, number(v), number(v, 8), 0 });
                continue;
            }
            if (word(v, 4) != 20480) {
                throw String("Unsupported FL Studio playlist layout");
            }
            if (!compact && (word(v, 18) & 0x2000)) {
                continue;
            }
            if (word(v, 6) <= 20480) {
                song.warnings.addIfNotAlreadyThere("Skipped audio or automation playlist clips");
                continue;
            }
            const auto offset = number(v, compact ? 20 : 24);
            song.playlist.push_back({ word(v, 6) - 20480, number(v), number(v, 8),
                    offset >= 0x80000000 ? 0 : offset });
        }
    }

    void mixer(int id, Bytes data) {
        if (id == 236) {
            ++insert;
            if (data.size() >= 8 && !(data[4] & 4)) {
                song.bypassed.emplace(insert, -1);
            }
        } else if (id == 201) {
            effect = text(data);
        } else if (id == 212 && effect.isNotEmpty() && data.size() >= 8) {
            song.effects.push_back({ word(data), word(data, 4), effect });
            effect.clear();
        } else if (id == 213 && !song.effects.empty()
                && song.effects.back().name.equalsIgnoreCase("Fruity Wrapper")) {
            unwrapPlugin(MemoryBlock(data.data(), data.size()), song.effects.back().name);
        } else if (id == 225) {
            Stream stream(data);
            while (!stream.empty()) {
                auto param = stream.take(12);
                const int target = word(param, 6);
                if (param[4] == 0 && (target >> 13) == 1 && !number(param, 8)) {
                    song.bypassed.emplace((target >> 6) & 127, target & 63);
                }
            }
        }
    }

    void controller(int id, Bytes data) {
        // A remote link (227) can have an immediately following mapping
        // formula (230). Only consider mixer plug-in parameters on both ends.
        if (pendingLink && id == 230 && data.size() <= 8192) {
            const auto formula = text(data).toLowerCase().removeCharacters(" \t\r\n");
            if (formula == "1-input" || formula == "0.8*(1-input)" || formula == "(0.8)*(1-input)") {
                song.duckSources[pendingLink->target].insert(pendingLink->source);
            }
        }
        pendingLink.reset();
        if (id != 227 || data.size() != 20 || word(data) != 0x8001 || word(data, 8) != 0x8001) {
            return;
        }
        const int source = word(data, 2);
        const int target = word(data, 10);
        if ((source >> 13) == 1 && (target >> 13) == 1) {
            const auto slot = [](int id) { return MixerSlot { (id >> 6) & 127, id & 63 }; };
            pendingLink = Link { slot(source), slot(target) };
        }
    }

    void event(int id, Bytes v) {
        if (id == 227 || pendingLink) {
            controller(id, v);
        }
        if (id == 236 || insert >= 0 || (hasPlaylist && (id == 201 || id == 212 || id == 213 || id == 225))) {
            mixer(id, v);
            return;
        }
        switch (id) {
            case 199: {
                if (v.empty() || v.size() > 64 || version) {
                    throw String("Invalid FL version");
                }
                song.versionText = MemoryBlock(v.data(), v.size());
                auto value = text(v);
                version = value.getIntValue();
                if (version < 4 || version > 21) {
                    throw String("This importer supports FL Studio 4 through 21 pattern playlists");
                }
                const int minor = value.fromFirstOccurrenceOf(".", false, false).getIntValue();
                compact = version < 8 || (version == 8 && minor < 5);
                song.unicode = version > 11 || (version == 11 && minor >= 5);
                break;
            }
            case 67:  song.selected = word(v); break;
            case 66:  song.tempo = word(v); break;
            case 156: song.tempo = number(v) / 1000.; break;
            case 65:  pattern = &song.patterns[word(v)]; break;
            case 64:
                channel = &song.rack[word(v)];
                wrapper.reset();
                break;
            case 233: playlist(v); break;
            case 193:
            case 223:
            case 224:
                if (pattern == nullptr) {
                    throw String("Missing pattern ID");
                }
                if (id == 193) {
                    pattern->name = text(v);
                } else {
                    records(v, id == 224);
                }
                break;
            default:
                if (channel != nullptr) {
                    rack(id, v);
                }
        }
    }

    void rack(int id, Bytes v) {
        switch (id) {
            case 0:   channel->enabled = v[0] != 0; break;
            case 21:  channel->kind = v[0]; break;
            case 22:  channel->insert = v[0]; break;
            case 135:
                if (number(v) <= 127) {
                    channel->root = (int) number(v);
                }
                break;
            case 192:
            case 203: channel->name = text(v); break;
            case 196: channel->sample = text(v); break;
            case 201: channel->generator = text(v); break;
            case 212:
                if (v.size() < 128) {
                    wrapper = MemoryBlock(v.data(), v.size());
                }
                break;
            case 213:
                if (channel->generator.equalsIgnoreCase("Fruity Wrapper")) {
                    channel->state = unwrapPlugin(MemoryBlock(v.data(), v.size()), channel->generator);
                } else if (channel->generator.equalsIgnoreCase("DirectWave")) {
                    channel->directWave = MemoryBlock(v.data(), v.size());
                } else if (channel->generator == "Sytrus" && wrapper.getSize() && version) {
                    channel->sytrusWrapper = wrapper;
                    channel->state = MemoryBlock(v.data(), v.size());
                }
                break;
        }
    }

    struct Link {
        MixerSlot source, target;
    };

    std::optional<Link> pendingLink;
    MemoryBlock wrapper;
    Song song;
    int version = 0;
    bool compact = false;
    bool hasPlaylist = false;
    Pattern* pattern = nullptr;
    Channel* channel = nullptr;
    int insert = -1;
    String effect;
};

}

ExpressionChannels sytrusChannels(Bytes project) {
    // Saved AU programs use the installed FL version, which can include
    // extended events. Read only rack identities, wheel links and ranges.
    std::array<bool, 16> sytrus {}, linked {};
    std::array<int, 16> ranges;
    ranges.fill(2);
    int index = -1;
    try {
        visitProject(project, true, [&](int id, Bytes data) {
            if (id == 236) {
                return false;
            }
            if (id == 226 && data.size() == 20 && word(data) == 255 && word(data, 8) == 4) {
                const int member = word(data, 2);
                if (member < 16 && word(data, 10) == member) {
                    linked[member] = true;
                }
            } else if (id == 64) {
                index = word(data);
            } else if (isPositiveAndBelow(index, 16)) {
                if (id == 201) {
                    sytrus[index] = (data.size() == 7 && !memcmp(data.data(), "Sytrus", 7))
                            || (data.size() == 14 && !memcmp(data.data(), u"Sytrus", 14));
                } else if (id == 215 && data.size() >= 116) {
                    ranges[index] = (int) number(data, 112);
                }
            }
            return true;
        });
    } catch (const String&) {
        return { true };
    }
    if (!sytrus[0]) {
        return {};
    }
    ExpressionChannels result { true };
    for (int i = 1; i < 16; ++i) {
        if (sytrus[i] && linked[i] && ranges[i] > 0 && ranges[i] <= 48) {
            result.ranges[i] = ranges[i];
        }
    }
    return result;
}

Song read(const File& file) {
    MemoryBlock data;
    if (file.getSize() > 64 * 1024 * 1024 || !file.loadFileAsData(data)) {
        throw String("Cannot read FLP or file exceeds 64 MiB");
    }
    return Reader().decode({ static_cast<const uint8*>(data.getData()), data.getSize() });
}

}
