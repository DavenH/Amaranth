#include "VisualSettingsPresentation.h"

namespace VisualSettingsPresentation {

Frame layout(juce::Rectangle<int> bounds) {
    bounds.reduce(24, 20);
    Frame frame;
    frame.editing = bounds.removeFromTop(22);
    bounds.removeFromTop(8);
    for (std::size_t index = 0; index < 3; ++index) {
        frame.controls[index] = bounds.removeFromTop(32);
        bounds.removeFromTop(6);
    }
    bounds.removeFromTop(14);
    frame.input = bounds.removeFromTop(22);
    bounds.removeFromTop(8);
    for (std::size_t index = 3; index < frame.controls.size(); ++index) {
        frame.controls[index] = bounds.removeFromTop(32);
        bounds.removeFromTop(6);
    }
    return frame;
}

}
