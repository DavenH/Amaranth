#include <algorithm>
#include <utility>

#include "ModMatrixPresentation.h"

namespace ModMatrixPresentation {
namespace {

using Ids = CycleDsp::ModulationIds;

bool contains(const std::vector<Header>& headers, int id) {
    return std::any_of(headers.begin(), headers.end(), [id](const Header& header) {
        return header.id == id;
    });
}

juce::String caption(const std::vector<Header>& inputs, const Mapping* mappings,
                     std::size_t mappingCount, int dimension) {
    juce::StringArray names;
    for (std::size_t index = 0; index < mappingCount; ++index) {
        if (mappings[index].dim == dimension) {
            for (const auto& input : inputs) {
                if (input.id == mappings[index].in) {
                    names.addIfNotAlreadyThere(input.shortName);
                }
            }
        }
    }
    return names.isEmpty() ? juce::String(dimension == Ids::RedDim ? "red" : "blue") : names.joinIntoString(",");
}

void appendLayers(std::vector<MenuEntry>& menu, const Layout& layout, const Structure& structure,
                  int group, const juce::String& label) {
    for (int index = 0; index < layout.layerCounts[static_cast<std::size_t>(group)]; ++index) {
        const int id = layout.encode(group, index);
        if (!structure.hasOutput(id)) {
            menu.push_back({ id, label + juce::String(index + 1), {} });
        }
    }
}

}

bool Structure::hasInput(int id) const {
    return contains(inputs, id);
}

bool Structure::hasOutput(int id) const {
    return contains(outputs, id);
}

juce::String inputName(int id) {
    switch (id) {
        case Ids::VoiceTime:  return "Voice Time";
        case Ids::Velocity:   return "1-Velocity";
        case Ids::KeyScale:   return "Key Scale";
        case Ids::ModWheel:   return "Mod Wheel";
        case Ids::Aftertouch: return "Aftertouch";
        default: break;
    }
    if (id >= Ids::MidiController && id < Ids::Utility) {
        return "CC #" + juce::String(id - Ids::MidiController);
    }
    return id >= Ids::Utility ? "Utility #" + juce::String(id - Ids::Utility + 1) : juce::String();
}

juce::String inputShortName(int id) {
    switch (id) {
        case Ids::VoiceTime:  return "Time";
        case Ids::Velocity:   return "1-Vel";
        case Ids::KeyScale:   return "Key";
        case Ids::ModWheel:   return "Mod W";
        case Ids::Aftertouch: return "Af.tch";
        default: break;
    }
    if (id >= Ids::MidiController && id < Ids::Utility) {
        return "CC" + juce::String(id - Ids::MidiController);
    }
    return id >= Ids::Utility ? "Util #" + juce::String(id - Ids::Utility + 1) : juce::String();
}

juce::String outputName(const CycleDsp::ModulationTarget& target) {
    const juce::String layer(target.layerIdx + 1);
    switch (target.groupId) {
        case Ids::GroupTime:    return "Waveshape-L" + layer;
        case Ids::GroupSpect:   return "SpectMag-L" + layer;
        case Ids::GroupPhase:   return "SpectPhs-L" + layer;
        case Ids::GroupVolume:  return "Env-Volume-" + layer;
        case Ids::GroupPitch:   return "Env-Pitch-" + layer;
        case Ids::GroupScratch: return "Env-Scratch-" + layer;
        default: return {};
    }
}

Structure structure(const juce::Array<int>& inputs, const juce::Array<int>& outputs,
                    const std::vector<Mapping>& mappings, const Layout& layout) {
    Structure result;
    result.inputs.reserve(static_cast<std::size_t>(inputs.size()));
    result.outputs.reserve(static_cast<std::size_t>(outputs.size()));
    for (int id : inputs) {
        result.inputs.push_back({ inputName(id), inputShortName(id), id });
    }
    for (int id : outputs) {
        result.outputs.push_back({ outputName(layout.decode(id)), {}, id });
    }
    result.redLabel = caption(result.inputs, mappings.data(), mappings.size(), Ids::RedDim);
    result.blueLabel = caption(result.inputs, mappings.data(), mappings.size(), Ids::BlueDim);
    return result;
}

juce::String dimensionLabel(const Structure& structure, const Mapping* mappings,
                            std::size_t mappingCount, int dimension) {
    if (dimension == Ids::RedDim) {
        return structure.redLabel;
    }
    if (dimension == Ids::BlueDim) {
        return structure.blueLabel;
    }
    return caption(structure.inputs, mappings, mappingCount, dimension);
}

Frame frame(int width, int height) {
    Frame result;
    result.bounds = { 0, 0, width, height };
    auto bounds = result.bounds;
    auto bottom = bounds;
    auto right = bounds.removeFromRight(120);
    bottom = bottom.removeFromBottom(60);
    bounds.removeFromBottom(60);
    bounds.removeFromTop(120);
    bounds.removeFromLeft(140);
    bounds.removeFromRight(30);
    result.matrix = bounds;
    result.addInput = { 30, 30, 95, 24 };
    result.addDestination = { 30, 60, 95, 24 };

    right.reduce(20, 20);
    const int utilityHeight = 13 + juce::jmax(0, height - 400) / 20;
    for (auto& utility : result.utilities) {
        utility = right.removeFromTop(utilityHeight);
        right.removeFromTop(4);
    }
    result.utilityArea = { result.utilities.front().getTopLeft(), result.utilities.back().getBottomRight() };
    result.sourceArea = { { 20, bounds.getY() }, bounds.getBottomLeft() };
    result.destArea = { { bounds.getX(), 20 }, bounds.getTopRight() };
    bottom.reduce(bottom.getWidth() / 2 - 60, 12);
    result.close = bottom;
    return result;
}

Labels labels(const Frame& frame, juce::Point<int> scrollOffset) {
    const auto& matrix = frame.matrix;
    Labels result;
    result.destinationTitle = { matrix.getX(), 20, matrix.getWidth(), 20 };
    result.sourceTitle = { 35, matrix.getCentreY() };
    result.utilityTitle = { frame.bounds.getWidth() - 120, matrix.getCentreY() };
    result.sourceClip = { 10, matrix.getY(), matrix.getX() - 10, matrix.getHeight() };
    result.destinationClip = { matrix.getX(), 0, matrix.getWidth() + 30, matrix.getY() };
    result.firstSource = { 0, matrix.getY() + 10 - scrollOffset.y, matrix.getX() - 10, 20 };
    result.firstDestination = { matrix.getX() + 20 - scrollOffset.x, matrix.getY() - 6 };
    result.titleInk = juce::Colours::darkgrey;
    result.headerInk = juce::Colours::grey;
    result.titleFontHeight = 20.f;
    result.headerFontHeight = 16.f;
    result.titleRotation = -juce::MathConstants<float>::pi * 0.5f;
    result.destinationRotation = -juce::MathConstants<float>::pi * 0.2f;
    return result;
}

juce::Point<int> preferredSize(int inputCount, int outputCount) {
    return { juce::jmin(800, 550 + (outputCount - 6) * gridSize),
             juce::jlimit(390, 800, 400 + (inputCount - 6) * gridSize) };
}

Cell cellStyle(int width, int height, int row, int column, int rowCount, int columnCount,
               int dimension, bool pressed, bool editable) {
    Cell result;
    result.background = juce::Colour::greyLevel((row + column) % 2 == 0 ? 0.1f : 0.07f);
    result.border = juce::Colour::greyLevel(0.2f);
    result.borders[0] = { 0, 0, 1, height };
    result.borders[1] = { 0, 0, width, 1 };
    if (row == rowCount - 1) {
        result.borders[2] = { 0, height - 1, width, 1 };
    }
    if (column == columnCount - 1) {
        result.borders[3] = { width - 1, 0, 1, height };
    }
    result.tile = juce::Rectangle<int>(0, 0, width, height).reduced(6, 6);
    result.gradientCentre = { 0.f, 0.f };
    result.gradientEdge = { float(gridSize), float(gridSize) };
    result.lockPosition = { 18, 16 };

    float hue = 0.f;
    float saturation = 0.75f;
    float brightness = 0.5f;
    switch (dimension) {
        case Ids::YellowDim: hue = 0.11f; break;
        case Ids::RedDim:
            hue = 0.98f;
            saturation += 0.1f;
            brightness -= 0.2f;
            break;
        case Ids::BlueDim: hue = 0.6f; break;
        default: return result;
    }
    if (pressed && editable) {
        brightness -= 0.1f;
    }
    result.active = true;
    result.locked = dimension == Ids::YellowDim;
    result.gradientStart = juce::Colour(hue, saturation - 0.2f, brightness + 0.2f, 1.f);
    result.gradientEnd = juce::Colour(hue, saturation, brightness, 1.f);
    return result;
}

std::vector<MenuEntry> inputMenu(const Structure& structure) {
    std::vector<MenuEntry> menu;
    for (int id : { Ids::VoiceTime, Ids::Velocity, Ids::KeyScale, Ids::ModWheel, Ids::Aftertouch }) {
        if (!structure.hasInput(id)) {
            menu.push_back({ id, inputName(id), {} });
        }
    }
    for (int start = 0; start < 100; start += 10) {
        MenuEntry controllers { 0, "MidiCC " + juce::String(start) + "-" + juce::String(start + 9), {} };
        for (int cc = start; cc < start + 10; ++cc) {
            const int id = Ids::MidiController + cc;
            if (!structure.hasInput(id)) {
                controllers.children.push_back({ id, inputName(id), {} });
            }
        }
        menu.push_back(std::move(controllers));
    }
    MenuEntry utilities { 0, "Utility", {} };
    // Original utility entries remain present even when already added as sources.
    for (int index = 0; index < Ids::utilityCount; ++index) {
        utilities.children.push_back({ Ids::Utility + index, inputName(Ids::Utility + index), {} });
    }
    menu.push_back(std::move(utilities));
    return menu;
}

std::vector<MenuEntry> outputMenu(const Layout& layout, const Structure& structure, MenuKind kind) {
    std::vector<MenuEntry> menu;
    switch (kind) {
        case MenuKind::MeshTypes:
            menu.push_back({ 0, "Waveshape", outputMenu(layout, structure, MenuKind::WaveshapeLayers) });
            menu.push_back({ 0, "Spectral", outputMenu(layout, structure, MenuKind::SpectTypes) });
            menu.push_back({ 0, "Envelopes", outputMenu(layout, structure, MenuKind::EnvTypes) });
            return menu;
        case MenuKind::SpectTypes:
            menu.push_back({ 0, "Magn. Layers", outputMenu(layout, structure, MenuKind::HarmMagLayers) });
            menu.push_back({ 0, "Phase Layers", outputMenu(layout, structure, MenuKind::HarmPhsLayers) });
            return menu;
        case MenuKind::EnvTypes:
            menu.push_back({ 0, "Volume Envs", outputMenu(layout, structure, MenuKind::VolumeEnvLayers) });
            menu.push_back({ 0, "Pitch Envs", outputMenu(layout, structure, MenuKind::PitchEnvLayers) });
            menu.push_back({ 0, "Scratch Envs", outputMenu(layout, structure, MenuKind::ScratchLayers) });
            return menu;
        case MenuKind::WaveshapeLayers:
            appendLayers(menu, layout, structure, Ids::GroupTime, "Layer ");
            break;
        case MenuKind::HarmMagLayers:
            appendLayers(menu, layout, structure, Ids::GroupSpect, "Layer ");
            break;
        case MenuKind::HarmPhsLayers:
            appendLayers(menu, layout, structure, Ids::GroupPhase, "Layer ");
            break;
        // Preserve original cross-group fallthrough and its pitch/scratch captions.
        case MenuKind::VolumeEnvLayers:
            appendLayers(menu, layout, structure, Ids::GroupVolume, "Volume Env ");
            [[fallthrough]];
        case MenuKind::PitchEnvLayers:
            appendLayers(menu, layout, structure, Ids::GroupPitch, "Volume Env ");
            [[fallthrough]];
        case MenuKind::ScratchLayers:
            appendLayers(menu, layout, structure, Ids::GroupScratch, "Channel ");
            break;
        default: break;
    }
    return menu;
}

}
