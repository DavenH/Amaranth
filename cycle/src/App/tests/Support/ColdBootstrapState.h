#pragma once

#include <App/Doc/PresetJson.h>

class SingletonRepo;

namespace ColdBootstrapProof {
    // Read-only state capture shared by the actual legacy caller and isolated core proof.
    juce::var capture(SingletonRepo& repo);
    juce::var work();
}
