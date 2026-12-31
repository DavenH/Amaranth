#include <iterator>

#include "UI/NodePalette.h"

namespace CycleV2 {

namespace {

const NodePalette::Entry kContextEntries[] = {
        { NodeKind::VoiceContext, "Voice" }
};

const NodePalette::Entry kTransformEntries[] = {
        { NodeKind::Fft, "Time → Freq" },
        { NodeKind::Ifft, "Freq → Time" }
};

const NodePalette::Entry kMathEntries[] = {
        { NodeKind::Add, "Add" },
        { NodeKind::Multiply, "Multiply" }
};

const NodePalette::Entry kSourceEntries[] = {
        { NodeKind::TrilinearMesh, "Mesh" },
        { NodeKind::ImageSource, "Image" },
        { NodeKind::WaveSource, "Wave" }
};

const NodePalette::Entry kControlEntries[] = {
        { NodeKind::ModulationSource, "Modulation" },
        { NodeKind::ModulationTriple, "Mod Triple" },
        { NodeKind::Envelope, "Envelope" },
        { NodeKind::ScratchDefaultOverride, "Ignore Scratch" }
};

const NodePalette::Entry kFxEntries[] = {
        { NodeKind::Gain, "Gain" },
        { NodeKind::ImpulseResponse, "IR" },
        { NodeKind::Waveshaper, "Waveshaper" },
        { NodeKind::Unison, "Unison" },
        { NodeKind::Reverb, "Reverb" },
        { NodeKind::Delay, "Delay" },
        { NodeKind::Compressor, "Compressor" },
        { NodeKind::Equalizer, "EQ" }
};

const NodePalette::Section kSections[] = {
        { "Context", kContextEntries, (int) std::size(kContextEntries) },
        { "Transform", kTransformEntries, (int) std::size(kTransformEntries) },
        { "Math", kMathEntries, (int) std::size(kMathEntries) },
        { "Source", kSourceEntries, (int) std::size(kSourceEntries) },
        { "Control", kControlEntries, (int) std::size(kControlEntries) },
        { "FX", kFxEntries, (int) std::size(kFxEntries) }
};

}

int NodePalette::sectionCount() const {
    return (int) std::size(kSections);
}

const NodePalette::Section& NodePalette::section(int sectionIndex) const {
    jassert(isPositiveAndBelow(sectionIndex, sectionCount()));
    return kSections[(size_t) sectionIndex];
}

std::vector<std::pair<String, Rectangle<float>>> NodePalette::pointerTargets() const {
    std::vector<std::pair<String, Rectangle<float>>> targets;
    for (int i = 0; i < sectionCount(); ++i) {
        targets.emplace_back("palette:" + String(section(i).title), groupBounds(i));
    }
    return targets;
}

Rectangle<float> NodePalette::groupBounds(int sectionIndex) const {
    // Allow more room for the longer menu titles than for FX.
    constexpr float stops[] = { 0, 83, 186, 251, 330, 413, 466 };
    static_assert(std::size(stops) == std::size(kSections) + 1);
    auto row = workspace.withTrimmedLeft(65.f).reduced(0.f, 4.f);
    const float scale = row.getWidth() / stops[std::size(kSections)];
    return row.withLeft(row.getX() + scale * stops[sectionIndex])
            .withRight(row.getX() + scale * stops[sectionIndex + 1]);
}

int NodePalette::findSectionAt(Point<float> position) const {
    if (workspace.contains(position)) {
        for (int i = 0; i < sectionCount(); ++i) {
            if (groupBounds(i).contains(position)) {
                return i;
            }
        }
    }
    return -1;
}

bool NodePalette::updateHover(Point<float> position) {
    const int previous = activeSectionIndex;
    activeSectionIndex = findSectionAt(position);
    return previous != activeSectionIndex;
}

bool NodePalette::close() {
    const bool active = activeSectionIndex >= 0;
    activeSectionIndex = -1;
    return active;
}

}
