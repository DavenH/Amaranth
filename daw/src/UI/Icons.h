#pragma once

#include <JuceHeader.h>

namespace Daw {

enum class Icon {
    Undo, Redo, Home, Play, Pause, Stop, Loop, ZoomOut, ZoomIn,
    Expand, Restore, Velocity, Controllers, Mixer, Compact, Previous, Next, Snap, Clear, Record, XY, Simplify, Count
};

class IconButton final : public juce::TextButton {
public:
    explicit IconButton(Icon icon);
    void show(Icon icon);
    void paintButton(juce::Graphics&, bool over, bool down) override;

private:
    Icon symbol = Icon::Count;
};

}
