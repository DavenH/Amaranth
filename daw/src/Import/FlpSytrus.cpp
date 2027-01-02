#include "Import/Flp.h"

namespace Daw::Flp {

using namespace juce;

namespace {

void block(MemoryOutputStream& body, int id, const MemoryBlock& data) {
    body.writeByte((char) id);
    auto size = data.getSize();
    while (size >= 128) {
        body.writeByte((char) (128 | (size & 127)));
        size >>= 7;
    }
    body.writeByte((char) size);
    body.write(data.getData(), data.getSize());
}

void linkWheel(MemoryOutputStream& body, int member) {
    MemoryOutputStream link;
    link.writeShort(255); // Pitch wheel
    link.writeShort((short) member);
    link.writeInt(0);
    link.writeShort(4); // Channel pitch
    link.writeShort((short) member);
    link.writeInt(4);
    link.writeInt(-512);
    block(body, 226, link.getMemoryBlock());
}

void pitchRange(MemoryOutputStream& body, int range) {
    // Channel parameters through the wheel range at byte 112. Keep the
    // keyboard, envelopes and arpeggiator neutral in this isolated rack.
    MemoryOutputStream params;
    for (int value : { -1, 0, 0x01000001, -1, 60 }) {
        params.writeInt(value);
    }
    for (int i = 0; i < 5; ++i) {
        params.writeFloat(1.f);
    }
    for (int value : { 0, 1, -1, 1024, 48, 65536, 1447, 0, 256, 0, 0, 0, 0, 1, 0, 0, 0, 0 }) {
        params.writeInt(value);
    }
    params.writeInt(range);
    block(body, 215, params.getMemoryBlock());
}

}

MemoryBlock sytrusProject(const Song& song, const Channel& channel) {
    // The AU maps MIDI channels to rack entries. Keep entry zero for
    // ordinary notes, then one patch per simultaneous pitch wheel.
    const int count = 1 + channel.pitchVoices;
    if (channel.state.getSize() * count > 64 * 1024 * 1024) {
        throw String("Sytrus expression rack exceeds 64 MiB");
    }
    MemoryOutputStream name;
    for (char letter : "Sytrus") {
        name.writeByte(letter);
        if (song.unicode) {
            name.writeByte(0);
        }
    }
    MemoryOutputStream body;
    block(body, 199, song.versionText);
    for (int i = 1; i < count; ++i) {
        linkWheel(body, i);
    }
    for (int i = 0; i < count; ++i) {
        body.writeByte(64);
        body.writeShort((short) i);
        body.writeByte(21);
        body.writeByte(2);
        block(body, 201, name.getMemoryBlock());
        block(body, 212, channel.sytrusWrapper);
        block(body, 213, channel.state);
        body.writeByte(0);
        body.writeByte(1);
        if (i && channel.pitchRange != 2) {
            pitchRange(body, channel.pitchRange);
        }
    }
    MemoryOutputStream file;
    file.write("FLhd", 4);
    file.writeInt(6);
    file.writeShort(0);
    file.writeShort((short) count);
    file.writeShort((short) song.ppq);
    file.write("FLdt", 4);
    file.writeInt((int) body.getDataSize());
    file.write(body.getData(), body.getDataSize());
    return file.getMemoryBlock();
}

}
