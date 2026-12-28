#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include "App/Settings.h"
#include "App/SingletonRepo.h"
#include "Inter/Interactor.h"
#include "Inter/MeshSelectionGeometry.h"
#include "UI/Panels/Panel.h"

namespace {

using MeshSelectionGeometry::Links;
using SelectionViewport = MeshSelectionGeometry::Viewport;

// Frozen Interactor resolvers from before extraction. Only the host/settings reads
// are supplied as facts; these oracles do not call the new selection/viewport core.
juce::Array<Vertex*> originalLinkedTargets(
        const VertCube* cube, Vertex* startVertex, const Dimensions& dims, const Links& links) {
    juce::Array<Vertex*> movingVerts;
    if (startVertex != nullptr) {
        if (cube != nullptr && dims.numHidden() > 0) {
            bool linkYllw = links.time;
            bool linkRed = links.red;
            bool linkBlue = links.blue;
            int numLinks = int(linkYllw) + int(linkRed) + int(linkBlue);
            if (numLinks == 0) {
                movingVerts.add(startVertex);
            } else if (numLinks == 1) {
                int dim = linkYllw ? Vertex::Time : linkRed ? Vertex::Red : Vertex::Blue;
                movingVerts.add(startVertex);
                movingVerts.add(cube->getOtherVertexAlong(dim, startVertex));
            } else if (numLinks == 2) {
                int dim = linkYllw && linkRed ? Vertex::Blue : linkYllw && linkBlue ? Vertex::Red : Vertex::Time;
                VertCube::Face face = cube->getFace(dim, startVertex);
                movingVerts = face.toArray();
            } else if (numLinks == 3) {
                movingVerts = cube->toArray();
            }
        } else {
            movingVerts.add(startVertex);
        }
    }
    for (int index = movingVerts.size() - 1; index >= 0; --index) {
        if (movingVerts[index] == nullptr) {
            movingVerts.remove(index);
        }
    }
    return movingVerts;
}

struct OriginalProjection {
    const SelectionViewport& viewport;

    float sx(float x) const {
        const auto& bounds = viewport.bounds;
        const auto& rect = viewport.zoom;
        return (x - rect.x) / rect.w *
                (bounds.width - (bounds.paddingLeft + bounds.paddingRight)) + bounds.paddingLeft;
    }

    float sy(float y) const {
        const auto& bounds = viewport.bounds;
        const auto& rect = viewport.zoom;
        return (1 - rect.y - y) / rect.h *
                (bounds.height - 2 * bounds.verticalPadding) + bounds.verticalPadding;
    }
};

Vertex* originalClosestCorner(
        const VertCube& cube, const Dimensions& dims, const Vertex2& mouseXY, Vertex& pos, const SelectionViewport& viewport) {
    float minDist = std::numeric_limits<float>::max();
    pos.values[dims.x] = mouseXY.x;
    if (dims.y != Vertex::Amp) {
        pos.values[dims.y] = mouseXY.y;
    }
    Vertex* closest = nullptr;
    float invWidth = 1 / float(viewport.normalizationWidth);
    float invHeight = 1 / float(viewport.normalizationHeight);
    OriginalProjection panel { viewport };
    float syPos = panel.sy(pos[dims.y]);
    float sxPos = panel.sx(pos[dims.x]);
    for (auto& lineVert : cube.lineVerts) {
        float dist = 0;
        for (int i = 0; i < 5; ++i) {
            if (pos[i] < 0) {
                continue;
            }
            float val = lineVert->values[i];
            float diff = pos[i] - val;
            if (i == dims.x) {
                diff = (sxPos - panel.sx(val)) * invWidth;
            } else if (i == dims.y) {
                diff = (syPos - panel.sy(val)) * invHeight;
            }
            dist += diff * diff;
        }
        if (dist < minDist) {
            minDist = dist;
            closest = lineVert;
        }
    }
    return closest;
}

Vertex* originalClosestCorner(
        const VertCube& cube, const Dimensions& dims, const Vertex2& mouseXY,
        const MorphPosition& morph, const SelectionViewport& viewport) {
    Vertex pos;
    pos[Vertex::Phase] = -1.f;
    pos[Vertex::Amp] = -1.f;
    pos[Vertex::Time] = morph.time;
    pos[Vertex::Red] = morph.red;
    pos[Vertex::Blue] = morph.blue;
    return originalClosestCorner(cube, dims, mouseXY, pos, viewport);
}

VertCube* originalClosestOwner(
        const Vertex& vert, const MorphPosition& pos, bool isEnvelope, VertCube::ReductionData& reduceData) {
    if (vert.getNumOwners() > 0) {
        for (auto& owner : vert.owners) {
            owner->getFinalIntercept(reduceData, pos);
            if (reduceData.pointOverlaps) {
                return owner;
            }
        }
        float minPos = 10000;
        VertCube* closest = nullptr;
        for (auto cube : vert.owners) {
            float dist = pos.distanceTo(cube->getCentroid(isEnvelope));
            if (dist < minPos) {
                closest = cube;
                minPos = dist;
            }
        }
        return closest;
    }
    return nullptr;
}

struct CubeFixture {
    CubeFixture() {
        for (int index = 0; index < (int) VertCube::numVerts; ++index) {
            cube.lineVerts[index] = &vertices[index];
            vertices[index][Vertex::Time] = (index & 4) != 0 ? 0.875f : 0.125f;
            vertices[index][Vertex::Red] = (index & 2) != 0 ? 0.8125f : 0.1875f;
            vertices[index][Vertex::Blue] = (index & 1) != 0 ? 0.9375f : 0.0625f;
            vertices[index][Vertex::Phase] = index * 0.265625f + 0.03125f;
            vertices[index][Vertex::Amp] = index * 0.125f;
            vertices[index][Vertex::Curve] = 1.f - index * 0.125f;
        }
    }

    void setMorphBounds(float lowTime, float highTime, float lowOther = 0.25f, float highOther = 0.75f) {
        for (int index = 0; index < (int) VertCube::numVerts; ++index) {
            vertices[index][Vertex::Time] = (index & 4) != 0 ? highTime : lowTime;
            vertices[index][Vertex::Red] = (index & 2) != 0 ? highOther : lowOther;
            vertices[index][Vertex::Blue] = (index & 1) != 0 ? highOther : lowOther;
        }
    }

    std::array<Vertex, VertCube::numVerts> vertices;
    VertCube cube;
};

Links linksFor(int mask) {
    return { (mask & 4) != 0, (mask & 2) != 0, (mask & 1) != 0 };
}

void requireTargets(const juce::Array<Vertex*>& actual, const juce::Array<Vertex*>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (int index = 0; index < actual.size(); ++index) {
        CAPTURE(index);
        REQUIRE(actual[index] == expected[index]);
    }
}

void requireVertex(const Vertex& actual, const Vertex& expected) {
    REQUIRE(std::memcmp(actual.values, expected.values, sizeof(actual.values)) == 0);
    REQUIRE(actual.owners == expected.owners);
}

void requireReduction(const VertCube::ReductionData& actual, const VertCube::ReductionData& expected) {
    REQUIRE(actual.pointOverlaps == expected.pointOverlaps);
    REQUIRE(actual.lineOverlaps == expected.lineOverlaps);
    requireVertex(actual.v, expected.v);
    requireVertex(actual.v0, expected.v0);
    requireVertex(actual.v1, expected.v1);
    requireVertex(actual.v00, expected.v00);
    requireVertex(actual.v01, expected.v01);
    requireVertex(actual.v10, expected.v10);
    requireVertex(actual.v11, expected.v11);
}

const SelectionViewport viewports[] {
    { { 1000, 1000 }, {}, 1000, 1000 },
    { { 641, 239, 3, 7, 5 }, { 0.137f, 0.219f, 0.631f, 0.417f }, 641, 239 },
    { { 641, 239, 3, 7, 5 }, { 0.137f, 0.219f, 0.631f, 0.417f }, 1920, 1080 },
    { { 257, 511, 7, 11, 5 }, { 0.9375f, 0.5f, 0.0625f, 0.125f }, 47, 159 },
    { { 10, 10, 3, 7, 5 }, {}, 10, 10 },
    { { 1, 1, 3, 7, 5 }, { -0.25f, -0.125f, 1.5f, 1.25f }, 1, 1 }
};

class SelectionInteractor final : public Interactor {
public:
    SelectionInteractor(SingletonRepo* repo, const Dimensions& dimensions) :
            SingletonAccessor(repo, "SelectionInteractor")
        ,   Interactor(repo, "SelectionInteractor", dimensions) {}

    using Interactor::findLinesClosestVertex;

    void setMorphProvider(MorphPositioner* provider, bool ignoreTime = false, bool scratchTime = false) {
        positioner = provider;
        ignoresTime = ignoreTime;
        scratchesTime = scratchTime;
    }
};

class SelectionPanel final : public Panel {
public:
    explicit SelectionPanel(const SelectionViewport& viewport) :
            SingletonAccessor(nullptr, "SelectionPanel")
        ,   Panel(nullptr, "SelectionPanel") {
        paddingLeft = viewport.bounds.paddingLeft;
        paddingRight = viewport.bounds.paddingRight;
        vertPadding = viewport.bounds.verticalPadding;
        PanelHostContext context;
        context.bounds = { 37.f, 53.f, (float) viewport.bounds.width, (float) viewport.bounds.height };
        setHostContext(context);
        zoomPanel = std::make_unique<ZoomPanel>(nullptr, ZoomContext(this, nullptr, false, false));
        zoomPanel->rect = viewport.zoom;
    }

    void drawDepthLinesAndVerts() override {}
    int getLayerScratchChannel() override { return 3; }
};

class SelectionPositioner final : public MorphPositioner {
public:
    MorphPosition getMorphPosition() override {
        ++positionReads;
        return position;
    }

    int getPrimaryDimension() override { return Vertex::Time; }

    float getDistortedTime(int channel) override {
        ++scratchReads;
        lastChannel = channel;
        return scratch;
    }

    MorphPosition position { 0.1f, 0.5f, 0.5f };
    float scratch { 0.9f };
    int positionReads {};
    int scratchReads {};
    int lastChannel { -1 };
};

}

TEST_CASE("Linked selection preserves every corner's original ordered 1 2 4 8 expansion",
          "[mesh-selection-geometry][links]") {
    CubeFixture fixture;
    const Dimensions dimensions[] {
        { Vertex::Phase, Vertex::Amp },
        { Vertex::Phase, Vertex::Amp, Vertex::Time },
        { Vertex::Red, Vertex::Blue, Vertex::Time },
        { Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue },
        { Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue }
    };
    for (const auto& dims : dimensions) {
        for (int mask = 0; mask < 8; ++mask) {
            for (int corner = 0; corner < 8; ++corner) {
                CAPTURE(dims.x, dims.y, dims.numHidden(), mask, corner);
                auto* start = fixture.cube.lineVerts[corner];
                const auto actual = MeshSelectionGeometry::linkedTargets(&fixture.cube, start, dims, linksFor(mask));
                requireTargets(actual, originalLinkedTargets(&fixture.cube, start, dims, linksFor(mask)));

                // An independent index oracle guards topology/face order, not just the moved branch body.
                juce::Array<Vertex*> ordered;
                if (dims.numHidden() == 0 || mask == 0) {
                    ordered.add(start);
                } else if (mask == 1 || mask == 2 || mask == 4) {
                    ordered.add(start);
                    ordered.add(fixture.cube.lineVerts[corner ^ mask]);
                } else {
                    for (int index = 0; index < 8; ++index) {
                        if ((index & ~mask) == (corner & ~mask)) {
                            ordered.add(fixture.cube.lineVerts[index]);
                        }
                    }
                }
                requireTargets(actual, ordered);
            }
        }
    }
}

TEST_CASE("Linked selection keeps degenerate aliases and filters every null endpoint pattern in order",
          "[mesh-selection-geometry][links]") {
    const Dimensions dims(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    CubeFixture fixture;
    for (auto& vertex : fixture.vertices) {
        VecOps::zero(vertex.values, Vertex::numElements);
    }
    for (int nullMask = 0; nullMask < 256; ++nullMask) {
        for (int index = 0; index < 8; ++index) {
            fixture.cube.lineVerts[index] = (nullMask & (1 << index)) != 0 ? nullptr : &fixture.vertices[index];
        }
        for (int mask = 0; mask < 8; ++mask) {
            for (int corner = 0; corner < 8; ++corner) {
                CAPTURE(nullMask, mask, corner);
                auto* start = fixture.cube.lineVerts[corner];
                requireTargets(MeshSelectionGeometry::linkedTargets(&fixture.cube, start, dims, linksFor(mask)),
                               originalLinkedTargets(&fixture.cube, start, dims, linksFor(mask)));
            }
        }
    }
    for (int index = 0; index < 8; ++index) {
        fixture.cube.lineVerts[index] = &fixture.vertices[index / 2];
    }
    for (int mask = 0; mask < 8; ++mask) {
        for (int corner = 0; corner < 8; ++corner) {
            CAPTURE(mask, corner);
            auto* start = fixture.cube.lineVerts[corner];
            requireTargets(MeshSelectionGeometry::linkedTargets(&fixture.cube, start, dims, linksFor(mask)),
                           originalLinkedTargets(&fixture.cube, start, dims, linksFor(mask)));
        }
        requireTargets(MeshSelectionGeometry::linkedTargets(nullptr, &fixture.vertices[0], dims, linksFor(mask)),
                       { &fixture.vertices[0] });
        REQUIRE(MeshSelectionGeometry::linkedTargets(&fixture.cube, nullptr, dims, linksFor(mask)).isEmpty());
    }
    const auto aliases = MeshSelectionGeometry::linkedTargets(&fixture.cube, fixture.cube.lineVerts[0], dims, linksFor(7));
    REQUIRE(aliases.size() == 8);
    REQUIRE(aliases[0] == aliases[1]);

    fixture.cube.lineVerts[2] = nullptr;
    fixture.cube.lineVerts[5] = nullptr;
    for (int mask = 0; mask < 8; ++mask) {
        for (auto* start : fixture.cube.lineVerts) {
            requireTargets(MeshSelectionGeometry::linkedTargets(&fixture.cube, start, dims, linksFor(mask)),
                           originalLinkedTargets(&fixture.cube, start, dims, linksFor(mask)));
        }
    }
    requireTargets(MeshSelectionGeometry::linkedTargets(&fixture.cube, fixture.cube.lineVerts[0], dims, linksFor(7)),
                   { &fixture.vertices[0], &fixture.vertices[0], &fixture.vertices[1],
                     &fixture.vertices[2], &fixture.vertices[3], &fixture.vertices[3] });
}

TEST_CASE("Authored corner selection matches frozen projected arithmetic for all visible axes and sentinels",
          "[mesh-selection-geometry][corners]") {
    CubeFixture fixture;
    const Vertex2 pointers[] {
        { -0.25f, -0.125f }, { -0.f, 0.f }, { 0.137f, 0.219f },
        { 0.5f, 0.5f }, { 0.9375f, 0.875f }, { 1.9999f, 1.25f }
    };
    for (const auto& viewport : viewports) {
        const Dimensions waveform(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
        for (auto& corner : fixture.vertices) {
            const MorphPosition morph(corner[Vertex::Time], corner[Vertex::Red], corner[Vertex::Blue]);
            const Vertex2 pointer(corner[Vertex::Phase], corner[Vertex::Amp]);
            REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, waveform, pointer, morph, viewport) == &corner);
        }
        for (int x = 0; x < 5; ++x) {
            for (int y = 0; y < 5; ++y) {
                const Dimensions dims(x, y);
                for (int sentinels = 0; sentinels < 32; ++sentinels) {
                    for (const auto& pointer : pointers) {
                        CAPTURE(x, y, sentinels, pointer.x, pointer.y,
                                viewport.bounds.width, viewport.normalizationWidth, viewport.zoom.w);
                        Vertex query(0.375f, 1.3125f, 0.6875f, 0.3125f, 0.8125f);
                        for (int dimension = 0; dimension < 5; ++dimension) {
                            if ((sentinels & (1 << dimension)) != 0) {
                                query[dimension] = -1.f;
                            }
                        }
                        Vertex expectedQuery = query;
                        auto* expected = originalClosestCorner(fixture.cube, dims, pointer, expectedQuery, viewport);
                        REQUIRE(expected != nullptr);
                        REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, pointer, query, viewport) == expected);
                        requireVertex(query, expectedQuery);
                        const MorphPosition morph(0.375f, 0.3125f, 0.8125f);
                        REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, pointer, morph, viewport) ==
                                originalClosestCorner(fixture.cube, dims, pointer, morph, viewport));
                    }
                }
            }
        }
    }
}

TEST_CASE("Corner selection retains amplitude query nuance hidden weights extended phase and first ties",
          "[mesh-selection-geometry][corners]") {
    CubeFixture fixture;
    for (auto& vertex : fixture.vertices) {
        vertex[Vertex::Time] = 0.5f;
        vertex[Vertex::Phase] = 0.5f;
        vertex[Vertex::Red] = 0.5f;
        vertex[Vertex::Blue] = 0.5f;
    }
    const Dimensions dims(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    const MorphPosition morph(0.5f, 0.5f, 0.5f);
    const auto& viewport = viewports[0];
    for (const float amplitude : { -5.f, 0.f, 1.f, 5.f }) {
        Vertex query(0.5f, -1.f, 0.875f, 0.5f, 0.5f);
        REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 0.5f, amplitude }, query, viewport) ==
                &fixture.vertices[7]);
        REQUIRE(query[Vertex::Amp] == 0.875f);
        REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 0.5f, amplitude }, morph, viewport) ==
                &fixture.vertices[0]);
    }

    fixture.vertices[0][Vertex::Time] = 1.f;
    fixture.vertices[1][Vertex::Time] = 0.25f;
    fixture.vertices[1][Vertex::Phase] = 0.8f;
    for (int index = 2; index < 8; ++index) {
        fixture.vertices[index][Vertex::Time] = 1.f;
        fixture.vertices[index][Vertex::Phase] = 1.875f;
    }
    SelectionViewport zoomed = viewport;
    zoomed.zoom.w = 0.1f;
    const MorphPosition hidden(0.25f, 0.5f, 0.5f);
    REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 0.5f, 0.f }, hidden, viewport) ==
            &fixture.vertices[1]);
    REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 0.5f, 0.f }, hidden, zoomed) ==
            &fixture.vertices[0]);
    const Dimensions noHidden(Vertex::Phase, Vertex::Amp);
    REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, noHidden, { 0.5f, 0.f }, hidden, viewport) ==
            &fixture.vertices[1]);

    for (auto& vertex : fixture.vertices) {
        vertex[Vertex::Time] = 0.5f;
        vertex[Vertex::Phase] = 0.875f;
    }
    fixture.vertices[1][Vertex::Phase] = 1.875f;
    REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 1.875f, 0.f }, morph, viewport) ==
            &fixture.vertices[1]);
    fixture.vertices[1][Vertex::Phase] = 0.875f;
    fixture.cube.lineVerts[0] = &fixture.vertices[7];
    REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 0.875f, 0.f }, morph, viewport) ==
            &fixture.vertices[7]);
}

TEST_CASE("Projected subtraction retains an original rounding-sensitive corner decision",
          "[mesh-selection-geometry][corners][rounding]") {
    CubeFixture fixture;
    for (auto& corner : fixture.vertices) {
        corner[Vertex::Time] = 0.5f;
        corner[Vertex::Red] = 0.5f;
        corner[Vertex::Blue] = 0.5f;
        corner[Vertex::Phase] = 0.03125f;
    }
    fixture.vertices[0][Vertex::Phase] = 0.015625f;
    const Dimensions dims(Vertex::Phase, Vertex::Amp);
    const MorphPosition morph(0.5f, 0.5f, 0.5f);
    const Vertex2 pointer(0x1.800002p-6f, 0.5f);
    const auto& viewport = viewports[1];
    REQUIRE(originalClosestCorner(fixture.cube, dims, pointer, morph, viewport) == &fixture.vertices[0]);
    REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, pointer, morph, viewport) == &fixture.vertices[0]);

    // Cancelling the absolute projections would select the other authored corner.
    const int extent = viewport.bounds.width - viewport.bounds.paddingLeft - viewport.bounds.paddingRight;
    const float inverseWidth = 1 / float(viewport.normalizationWidth);
    const float simplifiedA = (pointer.x - 0.015625f) / viewport.zoom.w * extent * inverseWidth;
    const float simplifiedB = (pointer.x - 0.03125f) / viewport.zoom.w * extent * inverseWidth;
    REQUIRE(simplifiedB * simplifiedB < simplifiedA * simplifiedA);
}

TEST_CASE("Closest owner preserves first overlap centroid fallback envelope policy cutoff and workspace",
          "[mesh-selection-geometry][owners]") {
    CubeFixture first;
    CubeFixture second;
    first.setMorphBounds(0.125f, 0.875f);
    second.setMorphBounds(0.25f, 0.375f);
    Vertex vertex;
    const MorphPosition positions[] {
        { 0.1f, 0.1f, 0.1f }, { 0.3f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f },
        { 0.125f, 0.25f, 0.75f }, { 1.5f, 1.5f, 1.5f }, { 20000.f, 20000.f, 20000.f }
    };
    for (int order = 0; order < 2; ++order) {
        vertex.owners = order == 0 ? juce::Array<VertCube*> { &first.cube, &second.cube }
                                  : juce::Array<VertCube*> { &second.cube, &first.cube };
        for (const bool envelope : { false, true }) {
            VertCube::ReductionData actual {};
            VertCube::ReductionData expected {};
            for (const auto& morph : positions) {
                CAPTURE(order, envelope, morph.time.getCurrentValue(), morph.red.getCurrentValue());
                REQUIRE(MeshSelectionGeometry::closestOwner(vertex, morph, envelope, actual) ==
                        originalClosestOwner(vertex, morph, envelope, expected));
                requireReduction(actual, expected);
            }
        }
    }

    VertCube::ReductionData workspace {};
    vertex.owners = { &first.cube, &second.cube };
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, positions[0], true, workspace) == &first.cube);
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, positions[0], false, workspace) == &second.cube);
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, positions[1], false, workspace) == &first.cube);
    vertex.owners = { &second.cube, &first.cube };
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, positions[1], false, workspace) == &second.cube);

    // Equal-distance fallback still chooses the first owner, not a topology/global ordering.
    second.setMorphBounds(0.125f, 0.875f);
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, positions[0], false, workspace) == &second.cube);
    vertex.owners = { &first.cube, &second.cube };
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, positions[0], false, workspace) == &first.cube);

    first.setMorphBounds(0.f, 0.f, 0.f, 0.f);
    vertex.owners = { &first.cube };
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, { 10000.f, 0.f, 0.f }, false, workspace) == nullptr);
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, { 9999.f, 0.f, 0.f }, false, workspace) == &first.cube);
    vertex.owners.clear();
    const auto untouched = workspace;
    REQUIRE(MeshSelectionGeometry::closestOwner(vertex, {}, false, workspace) == nullptr);
    requireReduction(workspace, untouched);
}

TEST_CASE("Original Interactor callers retain lazy settings reads and interpret only exact enabled link values",
          "[mesh-selection-geometry][integration][links]") {
    juce::ScopedJuceInitialiser_GUI gui;
    CubeFixture fixture;
    const Dimensions hidden(Vertex::Phase, Vertex::Amp, Vertex::Time);
    SelectionInteractor noRepo(nullptr, hidden);
    REQUIRE(noRepo.getVerticesToMove(&fixture.cube, nullptr).isEmpty());
    requireTargets(noRepo.getVerticesToMove(nullptr, &fixture.vertices[0]), { &fixture.vertices[0] });
    noRepo.dims.hidden.clear();
    requireTargets(noRepo.getVerticesToMove(&fixture.cube, &fixture.vertices[0]), { &fixture.vertices[0] });
    REQUIRE(noRepo.getClosestLine(nullptr) == nullptr);
    REQUIRE(noRepo.getClosestLine(&fixture.vertices[0]) == nullptr);

    SingletonRepo repo;
    auto* settings = new Settings(&repo);
    repo.add(settings);
    SelectionInteractor interactor(&repo, hidden);
    for (int mask = 0; mask < 8; ++mask) {
        settings->getGlobalSetting(AppSettings::LinkYellow) = (mask & 4) != 0 ? 1 : 2;
        settings->getGlobalSetting(AppSettings::LinkRed) = (mask & 2) != 0 ? 1 : -1;
        settings->getGlobalSetting(AppSettings::LinkBlue) = (mask & 1) != 0 ? 1 : 0;
        for (auto* start : fixture.cube.lineVerts) {
            CAPTURE(mask);
            requireTargets(interactor.getVerticesToMove(&fixture.cube, start),
                           originalLinkedTargets(&fixture.cube, start, hidden, linksFor(mask)));
        }
    }
}

TEST_CASE("Original Interactor corner entry points retain separate host metrics and adjusted morph provenance",
          "[mesh-selection-geometry][integration][corners]") {
    juce::ScopedJuceInitialiser_GUI gui;
    CubeFixture fixture;
    const Dimensions dims(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    SelectionInteractor interactor(nullptr, dims);
    SelectionPositioner provider;
    interactor.setMorphProvider(&provider);
    juce::Component input;
    for (const auto& viewport : viewports) {
        SelectionPanel panel(viewport);
        input.setSize(viewport.normalizationWidth, viewport.normalizationHeight);
        interactor.panel = &panel;
        interactor.display = &input;
        Vertex query(0.375f, -1.f, -1.f, 0.3125f, 0.8125f);
        Vertex expectedQuery = query;
        const Vertex2 pointer(1.3125f, 0.7f);
        REQUIRE(interactor.findLinesClosestVertex(&fixture.cube, pointer, query) ==
                originalClosestCorner(fixture.cube, dims, pointer, expectedQuery, viewport));
        requireVertex(query, expectedQuery);
        REQUIRE(interactor.findLinesClosestVertex(&fixture.cube, pointer, provider.position) ==
                originalClosestCorner(fixture.cube, dims, pointer, provider.position, viewport));
        REQUIRE(provider.positionReads == 0);
    }

    SelectionPanel panel(viewports[0]);
    interactor.panel = &panel;
    input.setSize(1000, 1000);
    for (auto& vertex : fixture.vertices) {
        vertex[Vertex::Phase] = 0.5f;
        vertex[Vertex::Red] = 0.5f;
        vertex[Vertex::Blue] = 0.5f;
    }
    CubeFixture early;
    CubeFixture late;
    early.setMorphBounds(0.f, 0.25f, 0.f, 1.f);
    late.setMorphBounds(0.75f, 1.f, 0.f, 1.f);
    Vertex vertex;
    vertex.owners = { &early.cube, &late.cube };
    for (const bool smoothing : { false, true }) {
        CAPTURE(smoothing);
        provider.position.time.setValueDirect(0.1f);
        provider.position.time.setSmoothingActivity(smoothing);
        provider.positionReads = 0;
        provider.scratchReads = 0;
        interactor.setMorphProvider(&provider);
        REQUIRE(interactor.findLinesClosestVertex(&fixture.cube, { 0.5f, 0.f }) == &fixture.vertices[0]);
        REQUIRE(provider.positionReads == 1);
        REQUIRE(provider.scratchReads == 0);

        // Frozen getModPosition assignments change targets, not smoothed current values.
        MorphPosition adjusted = provider.position;
        adjusted.time = 0;
        adjusted.time = provider.scratch;
        REQUIRE(adjusted.time.getCurrentValue() == 0.1f);
        REQUIRE(adjusted.time.getTargetValue() == 0.9f);
        auto* expected = originalClosestCorner(fixture.cube, dims, { 0.5f, 0.f }, adjusted, viewports[0]);
        REQUIRE(expected == &fixture.vertices[smoothing ? 0 : 4]);
        interactor.setMorphProvider(&provider, true, true);
        REQUIRE(interactor.findLinesClosestVertex(&fixture.cube, { 0.5f, 0.f }) == expected);
        REQUIRE(provider.positionReads == 2);
        REQUIRE(provider.scratchReads == 1);
        REQUIRE(provider.lastChannel == 3);
        interactor.setMorphProvider(&provider, true, false);
        REQUIRE(interactor.findLinesClosestVertex(&fixture.cube, { 0.5f, 0.f }) == &fixture.vertices[0]);
        REQUIRE(provider.positionReads == 3);

        provider.position.time.setValueDirect(0.9f);
        REQUIRE(interactor.getClosestLine(&vertex) == &late.cube);
        REQUIRE(provider.positionReads == 4);
        REQUIRE(provider.scratchReads == 1);
    }
    interactor.panel = nullptr;
    interactor.display = nullptr;
}

TEST_CASE("Corner and link resolution do not copy or serialize authored topology as unrelated ownership grows",
          "[mesh-selection-geometry][complexity]") {
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Enable AMARANTH_ENABLE_MESH_DIAGNOSTICS for deterministic copy/serialization proof");
    }
    CubeFixture fixture;
    const Dimensions dims(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    for (const int ownerCount : { 0, 1, 1024 }) {
        for (auto& vertex : fixture.vertices) {
            vertex.owners.clear();
            for (int index = 0; index < ownerCount; ++index) {
                vertex.owners.add(&fixture.cube);
            }
        }
        Vertex query(0.5f, -1.f, -1.f, 0.5f, 0.5f);
        MeshOperationDiagnostics::reset();
        for (int update = 0; update < 16; ++update) {
            REQUIRE(MeshSelectionGeometry::closestCorner(fixture.cube, dims, { 0.5f, 0.5f }, query, viewports[0]) != nullptr);
            REQUIRE(MeshSelectionGeometry::linkedTargets(&fixture.cube, &fixture.vertices[0], dims, linksFor(7)).size() == 8);
        }
        const auto counts = MeshOperationDiagnostics::counts();
        CAPTURE(ownerCount);
        REQUIRE(counts.vertexCopies == 0);
        REQUIRE(counts.ownerEntriesCopied == 0);
        REQUIRE(counts.deepMeshCopies == 0);
        REQUIRE(counts.jsonWrites == 0);
        REQUIRE(counts.xmlWrites == 0);
    }
}

TEST_CASE("Closest owner preserves the original early-overlap operation counts as later owners grow",
          "[mesh-selection-geometry][complexity][owners]") {
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Enable AMARANTH_ENABLE_MESH_DIAGNOSTICS for deterministic copy/serialization proof");
    }
    CubeFixture first;
    CubeFixture later;
    Vertex vertex;
    for (const int ownerCount : { 1, 16, 1024 }) {
        vertex.owners = { &first.cube };
        for (int index = 1; index < ownerCount; ++index) {
            vertex.owners.add(&later.cube);
        }
        VertCube::ReductionData expected {};
        VertCube::ReductionData actual {};
        MeshOperationDiagnostics::reset();
        REQUIRE(originalClosestOwner(vertex, { 0.5f, 0.5f, 0.5f }, false, expected) == &first.cube);
        const auto originalCounts = MeshOperationDiagnostics::counts();
        MeshOperationDiagnostics::reset();
        REQUIRE(MeshSelectionGeometry::closestOwner(vertex, { 0.5f, 0.5f, 0.5f }, false, actual) == &first.cube);
        const auto counts = MeshOperationDiagnostics::counts();
        CAPTURE(ownerCount);
        REQUIRE(counts.vertexCopies == originalCounts.vertexCopies);
        REQUIRE(counts.ownerEntriesCopied == originalCounts.ownerEntriesCopied);
        REQUIRE(counts.deepMeshCopies == 0);
        REQUIRE(counts.jsonWrites == 0);
        REQUIRE(counts.xmlWrites == 0);
        requireReduction(actual, expected);
    }
}
