#include "TwoStateButtonPresentation.h"

namespace TwoStateButtonPresentation {

Result calculate(const Input& input) {
    const auto image = input.state == 0 ? ImageRole::First : ImageRole::Second;
    const auto size = image == ImageRole::First ? input.firstImageSize : input.secondImageSize;
    const juce::Rectangle<int> destination {
        (input.width - size.x) >> 1, (input.height - size.y) >> 1, size.x, size.y
    };
    // The original override uses the first image's source extent even when drawing the second.
    return { image, destination, { 0, 0, input.firstImageSize.x, input.firstImageSize.y } };
}

}
