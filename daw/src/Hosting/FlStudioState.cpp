#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>

#include "Hosting/FlStudioState.h"
#include "Import/Flp.h"

namespace Daw {

using namespace juce;

// FL's AU keeps the FLP at the end of a single FPCh VST program inside an
// Apple property list. Keep the installed version's program and port settings.
static CFDataRef programData(CFDictionaryRef dictionary) {
    const auto value = CFDictionaryGetValue(dictionary, CFSTR("vstdata"));
    if (!value || CFGetTypeID(value) != CFDataGetTypeID()) {
        return nullptr;
    }
    return static_cast<CFDataRef>(value);
}

static Span<const uint8> embeddedProject(CFDataRef data) {
    if (!data) {
        return {};
    }
    const auto* start = CFDataGetBytePtr(data);
    const auto* end = start + CFDataGetLength(data);
    if (end - start < 60 || memcmp(start, "CcnK", 4) || memcmp(start + 8, "FPCh", 4)) {
        return {};
    }
    constexpr char marker[] = "FLhd";
    const auto* header = std::search(start + 60, end, marker, marker + 4);
    if (end - header < 22 || ByteOrder::littleEndianInt(header + 18) != end - header - 22) {
        return {};
    }
    return { header, (size_t) (end - header) };
}

ExpressionChannels flStudioChannels(const MemoryBlock* state) {
    if (!state || !state->getSize()) {
        return {};
    }
    const auto* start = static_cast<const UInt8*>(state->getData());
    if (state->getSize() >= 4 && !memcmp(start, "FLhd", 4)) {
        return Flp::sytrusChannels({ start, state->getSize() });
    }
    auto bytes = CFDataCreateWithBytesNoCopy(nullptr, start, (CFIndex) state->getSize(), kCFAllocatorNull);
    auto plist = CFPropertyListCreateWithData(nullptr, bytes, kCFPropertyListImmutable, nullptr, nullptr);
    CFRelease(bytes);
    if (!plist) {
        return { true };
    }
    const ScopeGuard release { [plist] { CFRelease(plist); } };
    if (CFGetTypeID(plist) != CFDictionaryGetTypeID()) {
        return { true };
    }
    return Flp::sytrusChannels(embeddedProject(programData((CFDictionaryRef) plist)));
}

static bool replaceProject(CFMutableDictionaryRef dictionary, const MemoryBlock& project) {
    auto data = programData(dictionary);
    const auto original = embeddedProject(data);
    if (original.empty()) {
        return false;
    }
    const auto* start = CFDataGetBytePtr(data);
    const auto* header = original.data();
    MemoryOutputStream program;
    program.write(start, 4);
    const auto size = (int) (header - start + project.getSize());
    program.writeIntBigEndian(size - 8);
    program.write(start + 8, 48);
    program.writeIntBigEndian(size - 60);
    program.write(start + 60, header - start - 60);
    program.write(project.getData(), project.getSize());
    auto updated = CFDataCreate(nullptr, static_cast<const UInt8*>(program.getData()), size);
    CFDictionarySetValue(dictionary, CFSTR("vstdata"), updated);
    CFRelease(updated);
    return true;
}

bool loadFlStudioVoice(AudioPluginInstance& plugin, const MemoryBlock& project) {
    MemoryBlock blank;
    plugin.getStateInformation(blank);
    auto bytes = CFDataCreate(nullptr, static_cast<const UInt8*>(blank.getData()), (CFIndex) blank.getSize());
    auto plist = CFPropertyListCreateWithData(nullptr, bytes, kCFPropertyListMutableContainers, nullptr, nullptr);
    CFRelease(bytes);
    if (!plist) {
        return false;
    }
    CFDataRef state = nullptr;
    if (CFGetTypeID(plist) == CFDictionaryGetTypeID()
            && replaceProject((CFMutableDictionaryRef) plist, project)) {
        state = CFPropertyListCreateData(nullptr, plist, kCFPropertyListBinaryFormat_v1_0, 0, nullptr);
    }
    CFRelease(plist);
    if (!state) {
        return false;
    }
    plugin.setStateInformation(CFDataGetBytePtr(state), (int) CFDataGetLength(state));
    CFRelease(state);
    return true;
}

}
#endif
