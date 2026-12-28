#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include <Audio/CycleDsp/ModulationTypes.h>

#include "JuceHeader.h"

namespace ModMatrixPresentation {

inline constexpr int gridSize = 36;
using Layout = CycleDsp::ModulationLayout;
using Mapping = CycleDsp::ModulationMapping;

struct Header {
    juce::String name;
    juce::String shortName;
    int id {};
};

struct Structure {
    std::vector<Header> inputs;
    std::vector<Header> outputs;
    juce::String redLabel { "red" };
    juce::String blueLabel { "blue" };

    bool hasInput(int id) const;
    bool hasOutput(int id) const;
};

struct Frame {
    juce::Rectangle<int> bounds;
    juce::Rectangle<int> matrix;
    juce::Rectangle<int> addInput;
    juce::Rectangle<int> addDestination;
    juce::Rectangle<int> close;
    juce::Rectangle<int> sourceArea;
    juce::Rectangle<int> destArea;
    juce::Rectangle<int> utilityArea;
    std::array<juce::Rectangle<int>, CycleDsp::ModulationIds::utilityCount> utilities;
};

struct Labels {
    juce::Rectangle<int> destinationTitle;
    juce::Point<int> sourceTitle;
    juce::Point<int> utilityTitle;
    juce::Rectangle<int> sourceClip;
    juce::Rectangle<int> destinationClip;
    juce::Rectangle<int> firstSource;
    juce::Point<int> firstDestination;
    juce::Colour titleInk;
    juce::Colour headerInk;
    float titleFontHeight {};
    float headerFontHeight {};
    float titleRotation {};
    float destinationRotation {};
};

struct Cell {
    juce::Colour background;
    juce::Colour border;
    // Left, top, bottom, right; absent trailing edges are empty rectangles.
    std::array<juce::Rectangle<int>, 4> borders;
    juce::Rectangle<int> tile;
    juce::Colour gradientStart;
    juce::Colour gradientEnd;
    juce::Point<float> gradientCentre;
    juce::Point<float> gradientEdge;
    juce::Point<int> lockPosition;
    bool radial { true };
    bool active {};
    bool locked {};
};

enum class MenuKind {
    MeshTypes,
    WaveshapeTypes,
    SpectTypes,
    EnvTypes,
    VolumeEnvLayers,
    PitchEnvLayers,
    ScratchLayers,
    WaveshapeLayers,
    HarmMagLayers,
    HarmPhsLayers
};

struct MenuEntry {
    // Zero identifies a submenu, including an empty one.
    int id {};
    juce::String text;
    std::vector<MenuEntry> children;
};

juce::String inputName(int id);
juce::String inputShortName(int id);
juce::String outputName(const CycleDsp::ModulationTarget& target);
Structure structure(const juce::Array<int>& inputs, const juce::Array<int>& outputs,
                    const std::vector<Mapping>& mappings, const Layout& layout);
// The contiguous mapping view is consumed synchronously, never retained.
juce::String dimensionLabel(const Structure& structure, const Mapping* mappings,
                            std::size_t mappingCount, int dimension);

Frame frame(int width, int height);
Labels labels(const Frame& frame, juce::Point<int> scrollOffset);
juce::Point<int> preferredSize(int inputCount, int outputCount);
// Editability is a domain fact supplied by the service, not inferred here.
Cell cellStyle(int width, int height, int row, int column, int rowCount, int columnCount,
               int dimension, bool pressed, bool editable);

std::vector<MenuEntry> inputMenu(const Structure& structure);
std::vector<MenuEntry> outputMenu(const Layout& layout, const Structure& structure, MenuKind kind);

}
