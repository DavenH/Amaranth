#pragma once

#include <Obj/Ref.h>

#include "JuceHeader.h"

class PresetPage;

class RatingSlider :
    public juce::Component {
public:
    RatingSlider(float, int row, PresetPage* page);

    ~RatingSlider() override = default;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void setRating(float rating);
    void setRow(int row);
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    float rating;
    int row;
    Ref<PresetPage> page;

    JUCE_LEAK_DETECTOR(RatingSlider)
};