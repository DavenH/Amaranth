#pragma once

#include "PresetBrowserPresentation.h"

namespace PresetBrowserJucePainter {

void frame(juce::Graphics& graphics, const PresetBrowserPresentation::Frame& frame, const juce::Font& captionFont);
void rowBackground(juce::Graphics& graphics, const PresetBrowserPresentation::RowBackground& background);
void cell(juce::Graphics& graphics, const PresetBrowserPresentation::Cell& cell);
void rating(juce::Graphics& graphics, const PresetBrowserPresentation::Rating& rating);

}
