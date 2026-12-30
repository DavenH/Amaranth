#pragma once

#include "Hosting/Catalog.h"

namespace Daw {

void addPluginChoices(juce::PopupMenu& menu, const std::vector<CatalogEntry>& plugins, bool instruments,
        std::function<void(juce::String)> choose);

}
