#pragma once

#include <functional>

#include "FlatPointSource.h"

class SingletonRepo;

namespace CycleQt {

// IR owner operations and original downstream intent over the shared flat state.
FlatPointSource irModellerEditSource(SingletonRepo& repo,
        std::function<void(const FlatPointSource::Change&)> changed,
        std::function<void(const MeshLibrary::LayerTarget&, bool)> detail);

}
