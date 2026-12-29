#pragma once

#include <JuceHeader.h>

namespace Daw {

inline juce::File settingsDirectory() {
  #if JUCE_MAC
    constexpr auto folder = "Application Support/Strata";
  #else
    constexpr auto folder = "Strata";
  #endif
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(folder);
}

}
