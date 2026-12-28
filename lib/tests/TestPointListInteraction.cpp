#include <algorithm>
#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "Inter/MeshSelectionGeometry.h"
#include "Inter/PointListInteraction.h"
#include "Curve/Mesh/MeshOperationDiagnostics.h"
#include "Curve/Mesh/Vertex.h"

namespace {
using namespace PointListInteraction;
}

TEST_CASE("Point selection retains Shift order while two quiet current-point moves form invertible deltas",
          "[point-list-interaction][selection][movement]") {
    Vertex first(0.2f, 0.3f);
    Vertex current(0.5f, 0.5f);
    Vertex last(0.8f, 0.7f);
    std::vector<Vertex*> selected { &first };
    SelectorFacts press;
    press.left = true;
    press.vertexHit = true;
    press.modifiers.shift = true;
    REQUIRE(selectorAction(press) == SelectorAction::Select);
    const auto add = selection(selected, &current, nullptr, true);
    REQUIRE(applySelection(selected, add));
    REQUIRE(selected == std::vector<Vertex*> { &first, &current });
    const auto originalPhase = current.values[Vertex::Phase];
    const auto originalAmplitude = current.values[Vertex::Amp];
    const Vertex2 origin(originalPhase, originalAmplitude);
    Vertex2 previous(0.5f, 0.5f);
    std::vector<VertexValueDelta> changes;
    changes.reserve(2);
    std::array<VertexValueDelta, 2> accumulated {{
        { Vertex::Phase, originalPhase, originalPhase }, { Vertex::Amp, originalAmplitude, originalAmplitude }
    }};
    const auto before = MeshOperationDiagnostics::counts();
    for (const Vertex2 pointer : { Vertex2(0.57f, 0.61f), Vertex2(0.64f, 0.69f) }) {
        const auto movement = drag(previous, pointer, {}, selected.size());
        REQUIRE(movement.lowersDetail);
        MotionFacts facts;
        facts.diff = movement.diff;
        facts.start = origin;
        facts.pointer = pointer;
        facts.origin = &origin;
        facts.selectedCount = selected.size();
        const auto proposal = motion({ current.values[Vertex::Phase], current.values[Vertex::Amp] }, facts);
        changes.clear();
        const auto prepared = translation(current, Vertex::Phase, Vertex::Amp, proposal.limitedDiff, { 0.f, 1.f }, { 0.f, 1.f });
        REQUIRE(prepared.has_value());
        changes.assign(prepared->begin(), prepared->end());
        REQUIRE(changes.size() == 2);
        REQUIRE(current.values[Vertex::Phase] == accumulated[0].after);
        REQUIRE(current.values[Vertex::Amp] == accumulated[1].after);
        REQUIRE(proposal.candidateChanged);
        for (std::size_t index = 0; index < accumulated.size(); ++index) {
            const auto combined = VertexValueEdit::compose(accumulated[index], changes[index]);
            REQUIRE(combined.has_value());
            accumulated[index] = *combined;
        }
        for (const auto& delta : changes) {
            REQUIRE(VertexValueEdit::apply(current, delta));
        }
        REQUIRE(first.values[Vertex::Phase] == 0.2f);
        REQUIRE(first.values[Vertex::Amp] == 0.3f);
        REQUIRE(last.values[Vertex::Phase] == 0.8f);
        REQUIRE(last.values[Vertex::Amp] == 0.7f);
        previous = pointer;
    }
    changes.clear();
    for (const auto& delta : accumulated) {
        changes.push_back(delta.inverse());
    }
    for (const auto& delta : changes) {
        REQUIRE(VertexValueEdit::apply(current, delta));
    }
    REQUIRE(current.values[Vertex::Phase] == originalPhase);
    REQUIRE(current.values[Vertex::Amp] == originalAmplitude);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
    const auto remove = selection(selected, &current, nullptr, true);
    REQUIRE(applySelection(selected, remove));
    REQUIRE(selected == std::vector<Vertex*> { &first });
    press.highlightedCorner = true;
    REQUIRE(selectorAction(press) == SelectorAction::DragCorner);
}

TEST_CASE("Original point motion preserves axis priority origin snapping and boundary-attempt effects",
          "[point-list-interaction][snap][clamp]") {
    const Vertex2 origin(0.45f, 0.4f);
    const auto locked = drag(origin, { 0.7f, 0.7f }, { true, true, false }, 1);
    REQUIRE(locked.diff.x == 0.f);
    REQUIRE(locked.diff.y == 0.7f - origin.y);
    MotionFacts facts;
    facts.diff = locked.diff;
    facts.start = origin;
    facts.pointer = { 0.7f, 0.7f };
    facts.origin = &origin;
    facts.grid = { 20, 10 };
    facts.modifiers = { true, true, false };
    facts.snap = true;
    facts.selectedCount = 1;
    const auto proposed = motion(origin, facts);
    REQUIRE(proposed.candidate.x == 7.f / 16.f);
    REQUIRE(proposed.candidate.y == 6.f / 8.f);
    Vertex edge(0.5f, 1.f);
    MotionFacts clampFacts;
    clampFacts.diff = { 0.f, 0.1f };
    clampFacts.selectedCount = 1;
    const auto outward = motion({ 0.5f, 1.f }, clampFacts);
    REQUIRE(outward.candidateChanged);
    REQUIRE(outward.limitedDiff == Vertex2());
    const auto clamped = translation(edge, Vertex::Phase, Vertex::Amp, outward.limitedDiff, { 0.f, 1.f }, { 0.f, 1.f });
    REQUIRE(clamped.has_value());
    const auto changed = [](const VertexValueDelta& delta) { return delta.changed(); };
    REQUIRE(std::none_of(clamped->begin(), clamped->end(), changed));
    Vertex interior(0.5f, 0.5f);
    const auto actual = translation(interior, Vertex::Phase, Vertex::Amp, { 0.f, 0.1f }, { 0.f, 1.f }, { 0.f, 1.f });
    REQUIRE(actual.has_value());
    REQUIRE(std::count_if(actual->begin(), actual->end(), changed) == 1);
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        PhaseFacts phase;
        phase.candidateChanged = outward.candidateChanged;
        phase.firstMove = true;
        phase.loweredDetail = true;
        phase.realtime = realtime;
        phase.globalEligible = true;
        phase.refreshEligible = true;
        const auto movement = effects(Phase::Movement, phase);
        REQUIRE(movement.prepareLocal);
        REQUIRE(movement.reduceDetail == realtime);
        REQUIRE_FALSE(movement.restoreDetail);
        REQUIRE(movement.globalRefresh == realtime);
        phase.firstMove = false;
        REQUIRE_FALSE(effects(Phase::Movement, phase).reduceDetail);
        const auto release = effects(Phase::Release, phase);
        REQUIRE(release.prepareLocal);
        REQUIRE(release.restoreDetail);
        REQUIRE(release.globalRefresh);
        REQUIRE_FALSE(release.reduceDetail);
        phase.historyApplied = std::any_of(clamped->begin(), clamped->end(), changed);
        const auto clampHistory = effects(Phase::History, phase);
        REQUIRE_FALSE(clampHistory.prepareLocal);
        REQUIRE_FALSE(clampHistory.globalRefresh);
        phase.historyApplied = std::any_of(actual->begin(), actual->end(), changed);
        const auto changedHistory = effects(Phase::History, phase);
        REQUIRE_FALSE(changedHistory.prepareLocal);
        REQUIRE_FALSE(changedHistory.reduceDetail);
        REQUIRE_FALSE(changedHistory.restoreDetail);
        REQUIRE(changedHistory.globalRefresh);
    }
}

TEST_CASE("Point picking remains nearest in X with first phase identity and original curve versus point intent",
          "[point-list-interaction][geometry][intent]") {
    Vertex farAmplitude(0.5f, 0.9f);
    Vertex nearAmplitude(0.5f, 0.1f);
    Vertex left(0.1f, 0.5f);
    Vertex right(0.9f, 0.5f);
    std::vector<Vertex*> vertices { &farAmplitude, &left, &right, &nearAmplitude };
    const std::vector<Intercept> intercepts { { 0.1f, 0.5f }, { 0.5f, 0.1f }, { 0.9f, 0.5f } };
    const auto hit = MeshSelectionGeometry::pointListHit(vertices, intercepts, 0.53f, Vertex::Phase);
    REQUIRE(hit.vertex == &farAmplitude);
    REQUIRE(hit.vertexIndex == 0);
    REQUIRE(hit.interceptIndex == 1);
    const auto limits = MeshSelectionGeometry::adjacentPhaseLimits(&farAmplitude, intercepts, Vertex::Phase, 1.f, { 0.f, 1.f });
    REQUIRE(limits.getStart() == 0.1f + 0.0005f);
    REQUIRE(limits.getEnd() == 0.9f - 0.0005f);
    const MeshSelectionGeometry::Viewport viewport { { 600, 260 }, {}, 600, 260 };
    const Vertex2 local(ViewportGeometry::scaleX(0.5f, viewport.bounds, viewport.zoom),
                        ViewportGeometry::scaleY(0.5f, viewport.bounds, viewport.zoom));
    REQUIRE(MeshSelectionGeometry::vertexHit({ 0.5f, 0.5f }, local + Vertex2(8.f, 0.f), viewport));
    REQUIRE_FALSE(MeshSelectionGeometry::vertexHit({ 0.5f, 0.5f }, local + Vertex2(9.f, 0.f), viewport));
    std::array<float, 21> waveX;
    std::array<float, 21> waveY;
    for (int index = 0; index < int(waveX.size()); ++index) {
        waveX[std::size_t(index)] = float(index) / 20.f;
        waveY[std::size_t(index)] = 0.5f;
    }
    SelectorFacts facts;
    facts.left = true;
    facts.withinReshape = MeshSelectionGeometry::curveProximity(
            { waveX.data(), int(waveX.size()) }, { waveY.data(), int(waveY.size()) }, { 0.45f, 0.5f }, viewport, false).within();
    REQUIRE(facts.withinReshape);
    REQUIRE(selectorAction(facts) == SelectorAction::Reshape);
    facts.withinReshape = MeshSelectionGeometry::curveProximity(
            { waveX.data(), int(waveX.size()) }, { waveY.data(), int(waveY.size()) }, { 0.45f, 0.8f }, viewport, false).within();
    REQUIRE_FALSE(facts.withinReshape);
    REQUIRE(selectorAction(facts) == SelectorAction::Select);
    facts.vertexHit = true;
    facts.withinReshape = true;
    REQUIRE(selectorAction(facts) == SelectorAction::Select);
    facts.modifiers.command = true;
    REQUIRE(selectorAction(facts) == SelectorAction::Reshape);
    auto box = MeshSelectionGeometry::selectionBox({ &left, &right }, Dimensions(Vertex::Phase, Vertex::Amp), false, viewport);
    REQUIRE(box.active);
    REQUIRE(box.valid);
    REQUIRE(box.bounds == juce::Rectangle<int>(50, 115, 500, 30));
    MeshSelectionGeometry::constrainSelectionCorners(box.corners.data(), box.corners.size(), 600, 260);
    const auto handle = MeshSelectionGeometry::selectionHandle(
            box.corners.data(), box.corners.size(), box.bounds, { 300, 130 });
    REQUIRE(handle.inside);
    REQUIRE(handle.edge == -1);
    facts.modifiers = { false, true, false };
    facts.highlightedCorner = handle.highlighted();
    REQUIRE(selectorAction(facts) == SelectorAction::DragCorner);
}
