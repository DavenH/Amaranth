#pragma once

#include <pluginterfaces/base/funknownimpl.h>

namespace Amaranth {

// Message-thread calls. The plug-in copies the UTF-8 path before returning.
// Bounds are half-open source frames. Zero for both selects the whole file.
struct ISampleEditor : Steinberg::U::Unknown {
    using IID = Steinberg::U::UID<0xA1C465FE, 0x0C2B4741, 0x89C8AF19, 0x2B57F706>;

    virtual Steinberg::tresult PLUGIN_API stage(const char* path, Steinberg::int32 start, Steinberg::int32 end) = 0;
    virtual void PLUGIN_API setLight(Steinberg::TBool light) = 0;
};

}
