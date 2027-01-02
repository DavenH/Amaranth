#pragma once

#include <JuceHeader.h>

namespace Amaranth::Toolbar {

enum class Icon {
    Undo, Redo, History, Home, Play, Pause, Stop, Loop, ZoomOut, ZoomIn,
    Expand, Restore, Velocity, Controllers, Mixer, Compact, Snap, Clear, Record, XY, Simplify, Steps,
    Earlier, Later, Close, Headphones, Connections, Power, Knob, Keys, Slider, Edit, MoveClip, Branch, RestorePoint, Mute, Solo, MoreActions,
    SampleFiles, SampleFolder, Relink, Count
};

void paintIcon(juce::Graphics&, Icon, juce::Point<float> centre, float size);

class IconButton final : public juce::TextButton {
public:
    explicit IconButton(Icon icon);
    void show(Icon icon);
    void paintButton(juce::Graphics&, bool over, bool down) override;

private:
    Icon symbol = Icon::Count;
};

}
