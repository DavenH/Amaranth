#pragma once

#include <optional>

#include "../Presentation/TimeSurfaceStylePresentation.h"

namespace TimeSurfaceStyles {

juce::PopupMenu menu(
        std::optional<ScalarSurfaceTimeStyle> selected,
        int firstItemId,
        int defaultItemId = 0,
        const char* defaultLabel = nullptr);

}
