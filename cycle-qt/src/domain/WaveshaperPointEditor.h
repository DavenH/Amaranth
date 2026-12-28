#pragma once

#include "FlatPointEditor.h"

namespace CycleQt {

// Concrete Wave composition over the shared flat point editor.
class WaveshaperPointEditor final : public FlatPointEditor {
public:
    WaveshaperPointEditor(SingletonRepo& repo, SessionHistory& history,
                         std::function<void(const Change&)> changed);
};

}
