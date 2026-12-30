#pragma once

// Amaranth State Provider 1.0. Hosts and plug-ins may copy and redistribute
// this declaration for interoperability. The VST3 SDK is supplied separately.
#include <pluginterfaces/base/funknown.h>

namespace Amaranth {

class IStateProvider : public Steinberg::FUnknown {
public:
    using Reply = void (PLUGIN_API *)(void* context, const char* utf8, Steinberg::uint32 size);

    // One synchronous reply for kResultOk. Neither party retains borrowed memory.
    virtual Steinberg::tresult PLUGIN_API request(const char* utf8, Steinberg::uint32 size,
            void* context, Reply reply) = 0;
};

static constexpr Steinberg::TUID IStateProvider_iid = INLINE_UID(0xD7F3D8F3,
        0x37904CAD, 0xA02A746E, 0xAFF24E82);

}
