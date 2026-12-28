#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "../../UI/Presentation/ModMatrixPresentation.h"

namespace {

namespace Matrix = ModMatrixPresentation;
using Ids = CycleDsp::ModulationIds;

}

TEST_CASE("Modulation matrix preserves original frame utility spacing scrolling labels and size limits",
          "[cycle][modulation][presentation][geometry]") {
    const auto frame = Matrix::frame(550, 400);
    REQUIRE(frame.bounds == juce::Rectangle<int>(0, 0, 550, 400));
    REQUIRE(frame.matrix == juce::Rectangle<int>(140, 120, 260, 220));
    REQUIRE(frame.addInput == juce::Rectangle<int>(30, 30, 95, 24));
    REQUIRE(frame.addDestination == juce::Rectangle<int>(30, 60, 95, 24));
    REQUIRE(frame.close == juce::Rectangle<int>(215, 352, 120, 36));
    REQUIRE(frame.sourceArea == juce::Rectangle<int>(20, 120, 120, 220));
    REQUIRE(frame.destArea == juce::Rectangle<int>(140, 20, 260, 100));
    REQUIRE(frame.utilityArea == juce::Rectangle<int>(450, 20, 80, 336));
    REQUIRE(frame.utilities.size() == 20);
    for (std::size_t index = 0; index < frame.utilities.size(); ++index) {
        REQUIRE(frame.utilities[index] == juce::Rectangle<int>(450, 20 + 17 * int(index), 80, 13));
    }

    const auto labels = Matrix::labels(frame, { 36, 72 });
    REQUIRE(labels.destinationTitle == juce::Rectangle<int>(140, 20, 260, 20));
    REQUIRE(labels.sourceTitle == juce::Point<int>(35, 230));
    REQUIRE(labels.utilityTitle == juce::Point<int>(430, 230));
    REQUIRE(labels.sourceClip == juce::Rectangle<int>(10, 120, 130, 220));
    REQUIRE(labels.destinationClip == juce::Rectangle<int>(140, 0, 290, 120));
    REQUIRE(labels.firstSource == juce::Rectangle<int>(0, 58, 130, 20));
    REQUIRE(labels.firstDestination == juce::Point<int>(124, 114));
    REQUIRE(labels.titleInk == juce::Colours::darkgrey);
    REQUIRE(labels.headerInk == juce::Colours::grey);
    REQUIRE(labels.titleFontHeight == 20.f);
    REQUIRE(labels.headerFontHeight == 16.f);
    REQUIRE(labels.titleRotation == -juce::MathConstants<float>::pi * 0.5f);
    REQUIRE(labels.destinationRotation == -juce::MathConstants<float>::pi * 0.2f);

    REQUIRE(Matrix::frame(551, 419).close == juce::Rectangle<int>(215, 371, 121, 36));
    REQUIRE(Matrix::frame(551, 419).utilities.back() == juce::Rectangle<int>(451, 343, 80, 13));
    REQUIRE(Matrix::frame(551, 420).utilities.back() == juce::Rectangle<int>(451, 362, 80, 14));
    const auto large = Matrix::frame(800, 800);
    REQUIRE(large.matrix == juce::Rectangle<int>(140, 120, 510, 620));
    REQUIRE(large.utilities.back() == juce::Rectangle<int>(700, 723, 80, 33));
    REQUIRE(large.utilityArea == juce::Rectangle<int>(700, 20, 80, 736));
    REQUIRE(Matrix::preferredSize(0, 0) == juce::Point<int>(334, 390));
    REQUIRE(Matrix::preferredSize(6, 6) == juce::Point<int>(550, 400));
    REQUIRE(Matrix::preferredSize(30, 30) == juce::Point<int>(800, 800));
}

TEST_CASE("Modulation matrix cell style preserves checker edges radial colours and service supplied press eligibility",
          "[cycle][modulation][presentation][cells]") {
    const auto empty = Matrix::cellStyle(36, 36, 0, 0, 2, 3, Ids::NullDim, false, true);
    REQUIRE(empty.background == juce::Colour::greyLevel(0.1f));
    REQUIRE(empty.border == juce::Colour::greyLevel(0.2f));
    REQUIRE(empty.borders[0] == juce::Rectangle<int>(0, 0, 1, 36));
    REQUIRE(empty.borders[1] == juce::Rectangle<int>(0, 0, 36, 1));
    REQUIRE(empty.borders[2].isEmpty());
    REQUIRE(empty.borders[3].isEmpty());
    REQUIRE_FALSE(empty.active);
    REQUIRE_FALSE(empty.locked);

    struct ColourCase {
        int dimension;
        float hue;
        float saturation;
        float brightness;
    };
    const ColourCase cases[] {
        { Ids::YellowDim, 0.11f, 0.75f, 0.5f },
        { Ids::RedDim, 0.98f, 0.75f + 0.1f, 0.5f - 0.2f },
        { Ids::BlueDim, 0.6f, 0.75f, 0.5f }
    };
    for (const auto& sample : cases) {
        CAPTURE(sample.dimension);
        const auto normal = Matrix::cellStyle(40, 35, 1, 2, 2, 3, sample.dimension, false, true);
        REQUIRE(normal.background == juce::Colour::greyLevel(0.07f));
        REQUIRE(normal.borders[2] == juce::Rectangle<int>(0, 34, 40, 1));
        REQUIRE(normal.borders[3] == juce::Rectangle<int>(39, 0, 1, 35));
        REQUIRE(normal.tile == juce::Rectangle<int>(6, 6, 28, 23));
        REQUIRE(normal.gradientCentre == juce::Point<float>(0.f, 0.f));
        REQUIRE(normal.gradientEdge == juce::Point<float>(36.f, 36.f));
        REQUIRE(normal.radial);
        REQUIRE(normal.active);
        REQUIRE(normal.locked == (sample.dimension == Ids::YellowDim));
        REQUIRE(normal.lockPosition == juce::Point<int>(18, 16));
        REQUIRE(normal.gradientStart == juce::Colour(sample.hue, sample.saturation - 0.2f,
                                                     sample.brightness + 0.2f, 1.f));
        REQUIRE(normal.gradientEnd == juce::Colour(sample.hue, sample.saturation, sample.brightness, 1.f));
        const auto ineligible = Matrix::cellStyle(40, 35, 1, 2, 2, 3, sample.dimension, true, false);
        REQUIRE(ineligible.gradientStart == normal.gradientStart);
        REQUIRE(ineligible.gradientEnd == normal.gradientEnd);
        const auto pressed = Matrix::cellStyle(40, 35, 1, 2, 2, 3, sample.dimension, true, true);
        const float brightness = sample.brightness - 0.1f;
        REQUIRE(pressed.gradientStart == juce::Colour(sample.hue, sample.saturation - 0.2f, brightness + 0.2f, 1.f));
        REQUIRE(pressed.gradientEnd == juce::Colour(sample.hue, sample.saturation, brightness, 1.f));
    }
}

TEST_CASE("Modulation matrix headers and mixed mapping captions retain original names order and deduplication",
          "[cycle][modulation][presentation][captions]") {
    Matrix::Layout layout;
    layout.layerCounts.fill(2);
    const juce::Array<int> inputs { Ids::VoiceTime, Ids::Velocity, Ids::KeyScale, Ids::ModWheel,
                                   Ids::Aftertouch, Ids::MidiController + 7, Ids::Utility + 19 };
    const juce::Array<int> outputs { Ids::TimeSurfId + 3, Ids::HarmMagId, Ids::HarmPhsId,
                                    Ids::VolEnvId, Ids::PitchEnvId, Ids::ScratchEnvId };
    const std::vector<Matrix::Mapping> mappings {
        { Ids::ModWheel, Ids::TimeSurfId, Ids::BlueDim },
        { Ids::Utility + 19, Ids::HarmMagId, Ids::RedDim },
        { Ids::Velocity, Ids::VolEnvId, Ids::RedDim },
        { Ids::Utility + 19, Ids::TimeSurfId, Ids::RedDim },
        { Ids::KeyScale, Ids::HarmPhsId, Ids::BlueDim },
        { 9999, Ids::TimeSurfId, Ids::RedDim },
        { Ids::MidiController + 7, Ids::HarmPhsId, Ids::RedDim },
        { Ids::Utility + 19, Ids::ScratchEnvId, Ids::BlueDim },
        { Ids::VoiceTime, Ids::TimeSurfId, Ids::YellowDim }
    };
    const auto structure = Matrix::structure(inputs, outputs, mappings, layout);
    const std::array<const char*, 7> names {
        "Voice Time", "1-Velocity", "Key Scale", "Mod Wheel", "Aftertouch", "CC #7", "Utility #20"
    };
    const std::array<const char*, 7> shortNames { "Time", "1-Vel", "Key", "Mod W", "Af.tch", "CC7", "Util #20" };
    REQUIRE(structure.inputs.size() == names.size());
    for (std::size_t index = 0; index < names.size(); ++index) {
        REQUIRE(structure.inputs[index].id == inputs[int(index)]);
        REQUIRE(structure.inputs[index].name == names[index]);
        REQUIRE(structure.inputs[index].shortName == shortNames[index]);
    }
    const std::array<const char*, 6> outputNames {
        "Waveshape-L2", "SpectMag-L1", "SpectPhs-L1", "Env-Volume-1", "Env-Pitch-1", "Env-Scratch-1"
    };
    REQUIRE(structure.outputs.size() == outputNames.size());
    for (std::size_t index = 0; index < outputNames.size(); ++index) {
        REQUIRE(structure.outputs[index].id == outputs[int(index)]);
        REQUIRE(structure.outputs[index].name == outputNames[index]);
        REQUIRE(structure.outputs[index].shortName.isEmpty());
    }
    REQUIRE(structure.redLabel == "Util #20,1-Vel,CC7");
    REQUIRE(structure.blueLabel == "Mod W,Key,Util #20");
    REQUIRE(Matrix::dimensionLabel(structure, mappings.data(), mappings.size(), Ids::RedDim) == structure.redLabel);
    REQUIRE(Matrix::dimensionLabel(structure, mappings.data(), mappings.size(), Ids::BlueDim) == structure.blueLabel);
    REQUIRE(Matrix::dimensionLabel(structure, mappings.data(), mappings.size(), Ids::YellowDim) == "Time");
    REQUIRE(Matrix::dimensionLabel(structure, mappings.data(), mappings.size(), Ids::NullDim) == "blue");
    const auto unassigned = Matrix::structure(inputs, outputs, {}, layout);
    REQUIRE(unassigned.redLabel == "red");
    REQUIRE(unassigned.blueLabel == "blue");
    REQUIRE(Matrix::inputName(Ids::InvVelocity).isEmpty());
    REQUIRE(Matrix::inputShortName(Ids::InvVelocity).isEmpty());
    REQUIRE(Matrix::outputName({}).isEmpty());
}

TEST_CASE("Modulation matrix menus preserve source duplicates empty groups and output fallthrough quirks",
          "[cycle][modulation][presentation][menus]") {
    Matrix::Layout layout;
    const auto empty = Matrix::structure({}, {}, {}, layout);
    const auto allInputs = Matrix::inputMenu(empty);
    REQUIRE(allInputs.size() == 16);
    const std::array<int, 5> sourceOrder { Ids::VoiceTime, Ids::Velocity, Ids::KeyScale, Ids::ModWheel, Ids::Aftertouch };
    for (std::size_t index = 0; index < sourceOrder.size(); ++index) {
        REQUIRE(allInputs[index].id == sourceOrder[index]);
    }
    for (int group = 0; group < 10; ++group) {
        const auto& controllers = allInputs[5 + group];
        REQUIRE(controllers.id == 0);
        REQUIRE(controllers.text == "MidiCC " + juce::String(10 * group) + "-" + juce::String(10 * group + 9));
        REQUIRE(controllers.children.size() == 10);
    }
    REQUIRE(allInputs[5].children[1].id == Ids::ModWheel);
    REQUIRE(allInputs[5].children[1].text == "Mod Wheel");
    REQUIRE(allInputs[3].id == allInputs[5].children[1].id);

    juce::Array<int> occupied { Ids::VoiceTime, Ids::ModWheel, Ids::MidiController + 7, Ids::Utility };
    const auto filtered = Matrix::inputMenu(Matrix::structure(occupied, {}, {}, layout));
    REQUIRE(filtered.size() == 14);
    REQUIRE(filtered[0].id == Ids::Velocity);
    REQUIRE(filtered[1].id == Ids::KeyScale);
    REQUIRE(filtered[2].id == Ids::Aftertouch);
    REQUIRE(filtered[3].children.size() == 8);
    const std::array<int, 8> remainingCC { 100, 102, 103, 104, 105, 106, 108, 109 };
    for (std::size_t index = 0; index < remainingCC.size(); ++index) {
        REQUIRE(filtered[3].children[index].id == remainingCC[index]);
    }
    REQUIRE(filtered.back().text == "Utility");
    REQUIRE(filtered.back().children.size() == 20);
    REQUIRE(filtered.back().children.front().id == Ids::Utility);
    REQUIRE(filtered.back().children.front().text == "Utility #1");
    REQUIRE(filtered.back().children.back().id == Ids::Utility + 19);
    REQUIRE(filtered.back().children.back().text == "Utility #20");
    for (int cc = 0; cc < 10; ++cc) {
        occupied.addIfNotAlreadyThere(Ids::MidiController + cc);
    }
    const auto emptyGroup = Matrix::inputMenu(Matrix::structure(occupied, {}, {}, layout));
    REQUIRE(emptyGroup[3].id == 0);
    REQUIRE(emptyGroup[3].text == "MidiCC 0-9");
    REQUIRE(emptyGroup[3].children.empty());

    for (double version : { 1.0, 2.0 }) {
        CAPTURE(version);
        layout = Matrix::Layout::forProductVersion(version);
        layout.layerCounts.fill(2);
        const auto structure = Matrix::structure({}, { Ids::TimeSurfId, Ids::VolEnvId, Ids::PitchEnvId }, {}, layout);
        const auto menu = Matrix::outputMenu(layout, structure, Matrix::MenuKind::MeshTypes);
        REQUIRE(menu.size() == 3);
        REQUIRE(menu[0].id == 0);
        REQUIRE(menu[0].text == "Waveshape");
        REQUIRE(menu[0].children.size() == 1);
        REQUIRE(menu[0].children[0].id == Ids::TimeSurfId + 3);
        REQUIRE(menu[0].children[0].text == "Layer 2");
        REQUIRE(menu[1].text == "Spectral");
        REQUIRE(menu[1].children.size() == 2);
        REQUIRE(menu[1].children[0].text == "Magn. Layers");
        REQUIRE(menu[1].children[0].children[0].id == Ids::HarmMagId);
        REQUIRE(menu[1].children[1].text == "Phase Layers");
        REQUIRE(menu[1].children[1].children[0].id == Ids::HarmPhsId);
        REQUIRE(menu[2].text == "Envelopes");
        REQUIRE(menu[2].children.size() == 3);
        const auto& volume = menu[2].children[0];
        const auto& pitch = menu[2].children[1];
        const auto& scratch = menu[2].children[2];
        REQUIRE(volume.text == "Volume Envs");
        REQUIRE(pitch.text == "Pitch Envs");
        REQUIRE(scratch.text == "Scratch Envs");
        REQUIRE(volume.children.size() == 4);
        REQUIRE(pitch.children.size() == 3);
        REQUIRE(scratch.children.size() == 2);
        REQUIRE(volume.children[0].id == Ids::VolEnvId + layout.envelopeDimensions);
        REQUIRE(volume.children[0].text == "Volume Env 2");
        REQUIRE(volume.children[1].id == Ids::PitchEnvId + layout.envelopeDimensions);
        REQUIRE(volume.children[1].text == "Volume Env 2");
        REQUIRE(pitch.children[0].id == volume.children[1].id);
        REQUIRE(pitch.children[0].text == "Volume Env 2");
        REQUIRE(volume.children[2].id == Ids::ScratchEnvId);
        REQUIRE(volume.children[2].text == "Channel 1");
        REQUIRE(pitch.children[1].id == volume.children[2].id);
        REQUIRE(scratch.children[0].id == volume.children[2].id);
        REQUIRE(scratch.children[1].id == Ids::ScratchEnvId + layout.envelopeDimensions);
        REQUIRE(Matrix::outputMenu(layout, structure, Matrix::MenuKind::WaveshapeTypes).empty());
    }
}
