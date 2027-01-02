#pragma once

#include <UI/HeadingFont.h>
#include <UI/Properties/PropertySegmentedSelector.h>

namespace Effects::Fonts {

inline juce::Font title() { return Amaranth::headingFont(22.f); }
inline juce::Font section() { return Amaranth::headingFont(17.f); }
inline juce::Font caption() { return Amaranth::headingFont(13.f); }
inline juce::Font value() { return Amaranth::headingFont(15.f); }
inline juce::Font unit() { return Amaranth::mediumFont(12.f); }
inline juce::Font legend() { return Amaranth::mediumFont(13.f); }
inline juce::Font readout() { return Amaranth::mediumFont(14.f); }
inline juce::Font control() { return Amaranth::mediumFont(15.f); }
inline juce::Font body() { return Amaranth::regularFont(16.f); }

inline void styleSelector(Amaranth::Properties::PropertySegmentedSelector& selector) {
    selector.setFonts(Amaranth::mediumFont(13.f), caption());
}

}
