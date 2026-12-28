#include <utility>

#include "HiddenPencilEdit.h"
#include "../Algo/Resampling.h"
#include "../Array/ScopedAlloc.h"
#include "../Util/NumberUtils.h"

namespace {

struct Samples {
    std::vector<const Intercept*> intercepts;
    std::vector<float> positions;
    std::vector<float> preparedY;
};

Samples gather(const std::vector<Intercept>& intercepts, const Vertex2& a, const Vertex2& b) {
    Samples result;
    for (const auto& intercept : intercepts) {
        if (NumberUtils::within(intercept.x, a.x, b.x)) {
            result.intercepts.push_back(&intercept);
            result.positions.push_back(intercept.x);
            result.preparedY.push_back(intercept.y);
        }
    }
    return result;
}

bool applyTargets(const juce::Array<Vertex*>& targets, int dimension, float difference,
        juce::Range<float> limits, PencilInteraction::HiddenEditResult& result) {
    for (auto* vertex : targets) {
        ++result.work.targetVisits;
        if (vertex == nullptr) {
            return false;
        }
        const auto delta = VertexValueEdit::prepareOffset(*vertex, dimension, difference, limits);
        if (!delta || !VertexValueEdit::apply(*vertex, *delta)) {
            return false;
        }
        ++result.work.writes;
        if (delta->changed()) {
            result.packet.writes.push_back({ vertex, *delta });
        }
    }
    return true;
}

bool applySamples(const PencilInteraction::HiddenEditContext& context, const Samples& samples,
        Buffer<float> differences, PencilInteraction::HiddenEditResult& result) {
    for (std::size_t index = 0; index < samples.intercepts.size(); ++index) {
        auto* cube = samples.intercepts[index]->cube;
        if (cube == nullptr) {
            continue;
        }
        ++result.work.cornerQueries;
        auto* corner = MeshSelectionGeometry::closestCorner(*cube, context.dimensions,
                context.pointer, context.interactionMorph, context.viewport);
        const auto targets = context.expand(cube, corner);
        if (!applyTargets(targets, context.dimensions.y, differences[static_cast<int>(index)],
                context.yLimits, result)) {
            return false;
        }
        result.touched = true;
    }
    return true;
}

ScopedAlloc<float> differencesFor(Samples& samples, const Vertex2& a, const Vertex2& b) {
    ScopedAlloc<float> differences(static_cast<int>(samples.intercepts.size()));
    if (!samples.intercepts.empty()) {
        Resampling::lerp(a.x, a.y, b.x, b.y,
                { samples.positions.data(), differences.size() }, differences);
        differences.sub({ samples.preparedY.data(), differences.size() });
    }
    return differences;
}

}

PencilInteraction::HiddenEditResult PencilInteraction::hiddenEdit(const HiddenEditContext& context) {
    HiddenEditResult result;
    if (context.path.size() < 2) {
        result.valid = true;
        return result;
    }
    if (!context.expand) {
        return result;
    }
    auto a = context.path[context.path.size() - 2];
    auto b = context.path.back();
    if (a.x > b.x) {
        std::swap(a, b);
    }
    auto samples = gather(context.intercepts, a, b);
    result.work.interceptVisits = context.intercepts.size();
    result.work.interpolatedPoints = samples.intercepts.size();
    auto differences = differencesFor(samples, a, b);
    result.valid = applySamples(context, samples, differences, result);
    if (!result.valid) {
        const bool restored = result.packet.apply(VertexValueBatch::Direction::Inverse);
        jassert(restored);
        result.packet.writes.clear();
        result.touched = false;
    }
    return result;
}
