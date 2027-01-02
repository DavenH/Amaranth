#pragma once

#include "Hosting/Catalog.h"

namespace Daw {

juce::File inlayBundle(const juce::File& application, const juce::FileSearchPath& installed);

void addPluginChoices(juce::PopupMenu& menu, const std::vector<CatalogEntry>& plugins, bool instruments,
        std::function<void(juce::String)> choose, const juce::File& inlay = {});

}
