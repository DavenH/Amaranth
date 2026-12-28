#pragma once

#include <functional>

#include "FlatPointSource.h"

class SingletonRepo;

namespace CycleQt {

// Wave source operations only; the shared flat state owns epochs and context.
FlatPointSource waveshaperEditSource(SingletonRepo& repo,
        std::function<void(const FlatPointSource::Change&)> changed);

}
