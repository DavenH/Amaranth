#pragma once

#include "Project/Project.h"

namespace Daw {

struct Connection {
    struct Control {
        const char* key;
        const char* label;
        const char* unit;
        double low, high, step, initial;
    };

    static constexpr Control amount { "amount", "Amount", " dB", 0, 24, .1, 8 };
    static constexpr Control depth { "depth", "At peak", " dB", -24, 24, .1, -12 };
    static constexpr Control attack { "attack", "Attack", " ms", 0, 80, .5, 2 };
    static constexpr Control release { "release", "Release", " ms", 10, 1000, 1, 180 };
    static constexpr Control bend { "bend", "Curve", "", .2, 4, .01, 1.65 };
    static constexpr Control hold { "hold", "Hold", " ms", 0, 100, 1, 0 };
    static constexpr Control level { "level", "Send level", " dB", -60, 6, .1, -12 };
    static constexpr Control controls[] { amount, depth, attack, release, bend, hold, level };

    static bool native(Tree slot) { return slot.hasProperty("connection"); }
    static bool send(Tree slot) { return slot["connection"] == "send"; }
    static bool link(Tree slot) { return slot["connection"] == "link"; }
    static Tree peer(Tree slot);
    static bool available(Tree track, Tree slot);
    static juce::String label(Tree slot);
    static double value(Tree slot, Control control);
    static int division(double ms, double bpm);
    static double releaseMs(Tree slot, double bpm);
    static juce::Result validate(Tree project);
    static juce::Result edit(Tree track, Tree slot, const juce::String& id, const juce::var& cmd, juce::UndoManager& undo);
};

}
