#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>

#include "Hosting/FlStudioState.h"

namespace Daw {

using namespace juce;

// FL's AU keeps the FLP at the end of a single FPCh VST program inside an
// Apple property list. Keep the installed version's program and port settings.
static bool replaceProject(CFMutableDictionaryRef dictionary, const MemoryBlock& project) {
    const auto value = CFDictionaryGetValue(dictionary, CFSTR("vstdata"));
    if (!value || CFGetTypeID(value) != CFDataGetTypeID()) {
        return false;
    }
    auto data = static_cast<CFDataRef>(value);
    const auto* start = CFDataGetBytePtr(data);
    const auto* end = start + CFDataGetLength(data);
    if (end - start < 60 || memcmp(start, "CcnK", 4) || memcmp(start + 8, "FPCh", 4)) {
        return false;
    }
    constexpr char marker[] = "FLhd";
    const auto* header = std::search(start + 60, end, marker, marker + 4);
    if (end - header < 22 || ByteOrder::littleEndianInt(header + 18) != end - header - 22) {
        return false;
    }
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
