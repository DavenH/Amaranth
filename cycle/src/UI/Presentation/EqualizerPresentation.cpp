#include <cmath>
#include <stdexcept>

#include "EqualizerPresentation.h"

namespace EqualizerPresentation {
namespace {

juce::String gainCaption(double target) {
    const int gain = int(target);
    juce::String prepend = gain > 0 ? "+" : juce::String();
    return prepend << gain;
}

juce::String frequencyCaption(double target, int rowWidth) {
    int frequency = int(target);
    if ((rowWidth < 300 && frequency >= 1000) || frequency >= 10000) {
        frequency /= 1000;
        return juce::String(frequency) + "k";
    }
    return juce::String(frequency);
}

}

std::array<juce::Rectangle<int>, Equalizer::numParams> knobRects(
        juce::Rectangle<int> remaining, int rowHeight) {
    const int count = Equalizer::numPartitions;
    const int size = juce::jmin(remaining.getWidth() / count, int(rowHeight * 0.75f));
    const int spacing = (remaining.getWidth() - count * size) / (count + 1);
    const int gainSize = int(size * 0.75);
    const int frequencySize = int(size * 0.55);
    const int gainY = int(-size * 0.35);
    const int frequencyX = int((size + spacing) * 0.62);
    const int frequencyY = int(size * 0.25);

    std::array<juce::Rectangle<int>, Equalizer::numParams> result;
    for (int band = 0; band < count; ++band) {
        const auto bounds = remaining.removeFromLeft(size);
        result[band] = bounds.withSize(gainSize, gainSize).translated(0, gainY);
        result[band + Equalizer::Band1Freq] = bounds.withSize(frequencySize, frequencySize)
                .translated(frequencyX, frequencyY);
        remaining.removeFromLeft(spacing);
    }
    return result;
}

EffectKnobPresentation::Spec knob(int index, int rowWidth, double gainTarget,
                                  double frequencyTarget, double frequencyTension) {
    if (!juce::isPositiveAndBelow(index, Equalizer::numParams)) {
        throw std::out_of_range("EqualizerPresentation::knob");
    }

    if (index < Equalizer::Band1Freq) {
        return { gainCaption(gainTarget), juce::String::formatted("Band %d Gain", index + 1),
                 StringFunction(), StringFunction(0).mul(2.0).add(-1.).mul(30.0) };
    }

    return { frequencyCaption(frequencyTarget, rowWidth),
             juce::String::formatted("Band %d Frequency", index - Equalizer::Band1Freq + 1),
             StringFunction(), StringFunction(1)
                     .mul(std::log(frequencyTension) + 1)
                     .powRev(juce::MathConstants<double>::euler)
                     .sub(1.0).mul(16000.0 / frequencyTension).max(40.0) };
}

}
