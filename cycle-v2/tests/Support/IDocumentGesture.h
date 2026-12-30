#pragma once

#include <pluginterfaces/base/funknown.h>

namespace CycleV2::Test {

class IDocumentGesture : public Steinberg::FUnknown {
public:
    virtual Steinberg::tresult PLUGIN_API drag(double value) = 0;
    virtual Steinberg::tresult PLUGIN_API undo() = 0;
    virtual Steinberg::tresult PLUGIN_API redo() = 0;
};

static constexpr Steinberg::TUID gestureId = INLINE_UID(0x96CB4BF3,
        0x10684AB8, 0x89AE57AE, 0xA4E25C31);

}
