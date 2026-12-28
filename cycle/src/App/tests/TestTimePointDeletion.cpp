#include <set>

#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/Mesh2DSelection.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>

#include "Support/OriginalTimePointFixture.h"
#include "Support/OriginalTimePointCapture.h"
#include "Support/OriginalTimePointDrag.h"
#include "../KeyboardInputHandler.h"

namespace {

using OriginalTimePoint::Values;
using OriginalTimePoint::actions;
using OriginalTimePoint::drain;
using OriginalTimePoint::values;

struct PanelAccess : Panel {
    static auto texture() { return &PanelAccess::grabTex; }
};

struct InteractorAccess : Interactor {
    static auto transform() { return &InteractorAccess::vertexTransformUndoer; }
};

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct Untracked {
    using Type = bool EditWatcher::*;
    friend Type member(Untracked);
};

struct CollisionSelection {
    using Type = std::set<VertCube*> CollisionDetector::*;
    friend Type member(CollisionSelection);
};

struct CollisionComparisons {
    using Type = int CollisionDetector::*;
    friend Type member(CollisionComparisons);
};

template struct PrivateRead<Untracked, &EditWatcher::editedWithoutUndo>;
template struct PrivateRead<CollisionSelection, &CollisionDetector::selectedLines>;
template struct PrivateRead<CollisionComparisons, &CollisionDetector::numMeshCubes>;

struct Fixture : OriginalTimePoint::Fixture {
    explicit Fixture(bool realtime) :
            OriginalTimePoint::Fixture (realtime)
        ,   keyboard                  (repo.get<KeyboardInputHandler>("KeyboardInputHandler")) {
        auto& texture = panel.*PanelAccess::texture();
        previousTexture = texture;
        if (texture == nullptr) {
            texture = &grip;
        }
        keyboard.setFocusedInteractor(&input, true);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
    }

    ~Fixture() {
        auto& texture = panel.*PanelAccess::texture();
        if (texture == &grip) {
            texture = previousTexture;
        }
    }

    juce::MouseEvent event(juce::Point<int> at, juce::Point<int> pressed, int buttons, int keys = 0) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(keys | buttons);
        return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys(keys | buttons),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), pressed.toFloat(), juce::Time(1), 1,
                 buttons != 0 && at != pressed };
    }

    void click(juce::Point<int> at, int keys = 0) {
        input.mouseMove(event(at, at, 0, keys));
        input.mouseDown(event(at, at, juce::ModifierKeys::leftButtonModifier, keys));
        input.mouseUp(event(at, at, 0, keys));
        input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    }

    void key(int code, int expectedCommand) {
        keyboard.setFocusedInteractor(&input, true);
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        const juce::KeyPress key(code, juce::ModifierKeys(), code < 128 ? juce::juce_wchar(code) : 0);
        auto& manager = keyboard.getCommandManager();
        REQUIRE(manager.getKeyMappings()->findCommandForKeyPress(key) == expectedCommand);
        juce::ApplicationCommandTarget::InvocationInfo invocation(expectedCommand);
        invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
        invocation.originatingComponent = canvas;
        invocation.keyPress = key;
        invocation.isKeyDown = true;
        // Synchronous real command delivery avoids pumping unrelated fixture queues.
        REQUIRE(manager.invoke(invocation, false));
    }

    bool untracked() const { return watch.*member(Untracked {}); }
    bool pendingTransform() const { return (input.*InteractorAccess::transform()).isPending(); }

    Texture grip;
    Texture* previousTexture {};
    KeyboardInputHandler& keyboard;
    std::optional<std::vector<int>> retiredCollision;
};

struct Capture {
    OriginalTimePointCreation::Capture source;
    std::array<int, 8> rectangles;
    std::array<std::vector<Vertex2>, 3> corners;
    std::array<float, 4> grip;
    int action {};
    std::array<bool, PanelState::numFlags> flags;
    std::array<bool, PanelState::numMouseFlags> mouseFlags;
    bool untracked {};
    bool pending {};
    std::vector<int> collision;
    int comparisons {};
};

Capture readCapture(const juce::MemoryBlock& bytes) {
    juce::MemoryInputStream input(bytes, false);
    REQUIRE(input.readInt() == 1);
    Capture result;
    result.source = OriginalTimePointCreation::readPayload(input);
    for (auto& value : result.rectangles) {
        value = input.readInt();
    }
    for (auto& points : result.corners) {
        const auto count = input.readInt();
        REQUIRE(count >= 0);
        REQUIRE(count <= input.getNumBytesRemaining() / 8);
        points.resize(static_cast<std::size_t>(count));
        for (auto& point : points) {
            point.x = input.readFloat();
            point.y = input.readFloat();
        }
    }
    for (auto& value : result.grip) {
        value = input.readFloat();
    }
    result.action = input.readInt();
    for (auto& flag : result.flags) {
        flag = input.readBool();
    }
    for (auto& flag : result.mouseFlags) {
        flag = input.readBool();
    }
    result.untracked = input.readBool();
    result.pending = input.readBool();
    const auto count = input.readInt();
    REQUIRE(count >= 0);
    REQUIRE(count <= input.getNumBytesRemaining() / 4);
    result.collision.resize(static_cast<std::size_t>(count));
    for (auto& cube : result.collision) {
        cube = input.readInt();
    }
    REQUIRE(input.getNumBytesRemaining() == 4);
    result.comparisons = input.readInt();
    return result;
}

template<class Sequence>
void requireScalars(const Sequence& actual, const Sequence& expected) {
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        INFO("Scalar=" << index);
        OriginalTimePointDrag::requireScalar(actual[index], expected[index]);
    }
}

void requirePoint(Vertex2 actual, Vertex2 expected) {
    OriginalTimePointDrag::requireScalar(actual.x, expected.x);
    OriginalTimePointDrag::requireScalar(actual.y, expected.y);
}

void requireCapture(Fixture& fixture, const Capture& actual, const Capture& expected) {
    const auto& current = actual.source;
    const auto& old = expected.source;
    REQUIRE(current.points.size() == old.points.size());
    std::set<int> attachedPoints;
    for (std::size_t index = 0; index < old.points.size(); ++index) {
        INFO("Point=" << index);
        const auto& point = current.points[index];
        const auto& previous = old.points[index];
        REQUIRE(point.id == previous.id);
        requireScalars(point.values, previous.values);
        REQUIRE(point.owners == previous.owners);
        attachedPoints.insert(point.id);
    }
    REQUIRE(current.cubes.size() == old.cubes.size());
    std::set<int> attachedCubes;
    for (std::size_t index = 0; index < old.cubes.size(); ++index) {
        INFO("Cube=" << index);
        const auto& cube = current.cubes[index];
        const auto& previous = old.cubes[index];
        REQUIRE(cube.id == previous.id);
        REQUIRE(cube.points == previous.points);
        REQUIRE(cube.channels == previous.channels);
        requireScalars(cube.gains, previous.gains);
        attachedCubes.insert(cube.id);
    }
    REQUIRE(current.currentPoint == (attachedPoints.count(old.currentPoint) != 0 ? old.currentPoint : -1));
    REQUIRE(current.currentCube == (attachedCubes.count(old.currentCube) != 0 ? old.currentCube : -1));
    REQUIRE(current.selected == old.selected);
    for (std::size_t kind = 0; kind < old.frames.size(); ++kind) {
        INFO("Frame kind=" << kind);
        std::vector<OriginalTimePointCreation::Frame> retained;
        for (const auto& frame : old.frames[kind]) {
            if (attachedPoints.count(frame.id) != 0) {
                retained.push_back(frame);
            }
        }
        REQUIRE(current.frames[kind].size() == retained.size());
        for (std::size_t index = 0; index < retained.size(); ++index) {
            INFO("Frame=" << index);
            REQUIRE(current.frames[kind][index].id == retained[index].id);
            requirePoint(current.frames[kind][index].origin, retained[index].origin);
            requirePoint(current.frames[kind][index].lastValid, retained[index].lastValid);
        }
    }
    REQUIRE(current.normalized.size() == old.normalized.size());
    for (std::size_t index = 0; index < old.normalized.size(); ++index) {
        INFO("Normalization=" << index);
        REQUIRE(current.normalized[index].id == old.normalized[index].id);
        OriginalTimePointDrag::requireScalar(current.normalized[index].before, old.normalized[index].before);
        OriginalTimePointDrag::requireScalar(current.normalized[index].after, old.normalized[index].after);
    }
    for (std::size_t index = 0; index < old.pointer.size(); ++index) {
        INFO("Pointer=" << index);
        requirePoint(current.pointer[index], old.pointer[index]);
    }
    requireScalars(current.morph, old.morph);
    requireScalars(current.insertionBox, old.insertionBox);
    REQUIRE(current.seed == old.seed);
    REQUIRE(current.reduced == old.reduced);
    for (std::size_t axis = 0; axis < old.raw.size(); ++axis) {
        INFO("Raw axis=" << axis);
        requireScalars(current.raw[axis], old.raw[axis]);
    }
    REQUIRE(current.columns.size() == old.columns.size());
    for (std::size_t index = 0; index < old.columns.size(); ++index) {
        INFO("Time column=" << index);
        requireScalars(current.columns[index], old.columns[index]);
    }
    REQUIRE(current.updates == old.updates);
    REQUIRE(current.work == old.work);
    REQUIRE(current.dirty == old.dirty);
    REQUIRE(current.undo == old.undo);
    REQUIRE(current.redo == old.redo);
    REQUIRE(actual.rectangles == expected.rectangles);
    for (std::size_t kind = 0; kind < expected.corners.size(); ++kind) {
        INFO("Corner kind=" << kind);
        REQUIRE(actual.corners[kind].size() == expected.corners[kind].size());
        for (std::size_t index = 0; index < expected.corners[kind].size(); ++index) {
            INFO("Corner=" << index);
            requirePoint(actual.corners[kind][index], expected.corners[kind][index]);
        }
    }
    requireScalars(actual.grip, expected.grip);
    REQUIRE(actual.action == expected.action);
    REQUIRE(actual.flags == expected.flags);
    REQUIRE(actual.mouseFlags == expected.mouseFlags);
    REQUIRE(actual.untracked == expected.untracked);
    REQUIRE(actual.pending == expected.pending);
    if (std::any_of(expected.collision.begin(), expected.collision.end(), [&](int cube) {
            return attachedCubes.count(cube) == 0;
        })) {
        fixture.retiredCollision = expected.collision;
    }
    if (actual.collision != expected.collision) {
        REQUIRE(actual.collision.empty());
        REQUIRE(fixture.retiredCollision.has_value());
        REQUIRE(*fixture.retiredCollision == expected.collision);
    } else if (!actual.collision.empty()) {
        fixture.retiredCollision.reset();
    }
    REQUIRE(actual.comparisons == expected.comparisons);
}

// Deletion V1 embeds the unchanged creation V1 storage/render payload, then adds
// original selection geometry, flags, keyboard dirty latch and collider facts.
void evidence(Fixture& fixture, const juce::String& name, bool compareOriginal = true) {
    INFO(name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    OriginalTimePoint::writeState(fixture, bytes, {});
    for (const auto rectangle : { fixture.input.selection, fixture.input.finalSelection }) {
        for (const int value : { rectangle.getX(), rectangle.getY(), rectangle.getWidth(), rectangle.getHeight() }) {
            bytes.writeInt(value);
        }
    }
    for (const auto* points : { &fixture.input.selectionCorners, &fixture.input.state.cornersStart,
                               &fixture.input.state.pivots }) {
        bytes.writeInt(int(points->size()));
        for (const auto& point : *points) {
            bytes.writeFloat(point.x);
            bytes.writeFloat(point.y);
        }
    }
    const auto grip = (fixture.panel.*PanelAccess::texture())->rect;
    for (const float value : { grip.getX(), grip.getY(), grip.getWidth(), grip.getHeight() }) {
        bytes.writeFloat(value);
    }
    bytes.writeInt(fixture.input.state.actionState);
    for (const bool flag : fixture.input.state.flags) {
        bytes.writeBool(flag);
    }
    for (const bool flag : fixture.input.state.mouseFlags) {
        bytes.writeBool(flag);
    }
    bytes.writeBool(fixture.untracked());
    bytes.writeBool(fixture.pendingTransform());
    auto& collider = fixture.input.getCollisionDetector();
    const auto& selected = collider.*member(CollisionSelection {});
    bytes.writeInt(int(selected.size()));
    for (const auto* cube : selected) {
        bytes.writeInt(fixture.cubeId(cube));
    }
    bytes.writeInt(collider.*member(CollisionComparisons {}));

    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DELETE_ORIGINAL_DIR", {});
    if (original.isNotEmpty() && compareOriginal) {
        juce::MemoryBlock previous;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(previous));
        if (name.endsWith("-pressure") || name.endsWith("-selected") || name.endsWith("-a")) {
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            requireCapture(fixture, readCapture(bytes.getMemoryBlock()), readCapture(previous));
        }
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DELETE_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File folder(output);
        if (original.isNotEmpty()) {
            REQUIRE(folder != juce::File(original));
        }
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "TimeDeleteTrace " << name << " vertices=" << fixture.mesh().getNumVerts()
              << " cubes=" << fixture.mesh().getNumCubes() << " selected=" << fixture.input.getSelected().size()
              << " raw=" << fixture.work[0].updates << " canonical=" << fixture.work[1].updates
              << " reduce=" << fixture.work[0].reductions << " restore=" << fixture.work[0].restores
              << " dirty=" << fixture.watch.getHaveEdited() << " untracked=" << fixture.untracked()
              << " pending=" << fixture.pendingTransform() << " collisionSelected=" << selected.size() << '\n';
}

std::vector<juce::Point<int>> distinctCubeHits(Fixture& fixture) {
    std::vector<juce::Point<int>> hits;
    std::set<VertCube*> seen;
    for (int step = 0; step <= 32; ++step) {
        const auto point = fixture.pixel(float(step) / 32.f, 0.03f);
        fixture.input.mouseMove(fixture.event(point, point, 0));
        auto* cube = fixture.input.state.currentCube;
        if (cube != nullptr && fixture.input.state.currentVertex != nullptr
                && !fixture.input.state.mouseFlags[PanelState::WithinReshapeThresh] && seen.insert(cube).second) {
            hits.push_back(point);
        }
    }
    return hits;
}

void selectTwo(Fixture& fixture, const std::vector<juce::Point<int>>& hits) {
    REQUIRE(hits.size() >= 2);
    fixture.click(hits[0]);
    fixture.click(hits[1], juce::ModifierKeys::shiftModifier);
    REQUIRE(fixture.input.getSelected().size() == 2);
}

void warmCollider(Fixture& fixture, juce::Point<int> start) {
    const auto before = values(fixture.mesh());
    constexpr int left = juce::ModifierKeys::leftButtonModifier;
    fixture.input.mouseMove(fixture.event(start, start, 0));
    fixture.input.mouseDown(fixture.event(start, start, left));
    for (int move = 1; move <= 2; ++move) {
        fixture.input.mouseDrag(fixture.event(start.translated(7 * move, -5 * move), start, left));
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    REQUIRE(values(fixture.mesh()) != before);
    fixture.input.mouseUp(fixture.event(start.translated(14, -10), start, 0));
    const auto transformed = actions(fixture);
    REQUIRE(transformed.size() == 1);
    drain(fixture, transformed);
    fixture.watch.undo();
    drain(fixture, transformed);
    REQUIRE(values(fixture.mesh()) == before);
    fixture.watch.reset();
    REQUIRE_FALSE((fixture.input.getCollisionDetector().*member(CollisionSelection {})).empty());
}

void selectAllByMarquee(Fixture& fixture) {
    const juce::Point<int> start(0, 0);
    constexpr int shift = juce::ModifierKeys::shiftModifier;
    constexpr int right = juce::ModifierKeys::rightButtonModifier;
    fixture.input.mouseMove(fixture.event(start, start, 0, shift));
    fixture.input.mouseDown(fixture.event(start, start, right, shift));
    REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
    fixture.input.mouseDrag(fixture.event({ 300, 130 }, start, right, shift));
    fixture.input.mouseDrag(fixture.event({ 599, 259 }, start, right, shift));
    fixture.input.mouseUp(fixture.event({ 599, 259 }, start, 0, shift));
    REQUIRE(fixture.input.getSelected().size() == 5);
}

std::vector<ResponsiveUndoableAction*> create(Fixture& fixture, float phase, float amplitude,
                                             const juce::String& name) {
    const auto start = fixture.pixel(phase, amplitude);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    const auto added = actions(fixture);
    REQUIRE(added.size() == 2);
    evidence(fixture, name + "-down");
    drain(fixture, added);
    fixture.input.mouseUp(fixture.pointer(start, start, false));
    drain(fixture, added);
    evidence(fixture, name + "-prepared");
    return added;
}

}

TEST_CASE("Original Time keyboard A clears selection and keyboard Delete owns two queued removal roles",
          "[cycle][original-time-delete][history]") {
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        const auto before = values(fixture.mesh());
        const auto originalVertices = fixture.mesh().getVerts();
        const auto originalCubes = fixture.mesh().getCubes();
        const auto hits = distinctCubeHits(fixture);
        REQUIRE_FALSE(hits.empty());
        const auto prefix = "delete-rt" + juce::String(int(realtime));
        warmCollider(fixture, hits.front());
        evidence(fixture, prefix + "-pressure");
        selectTwo(fixture, hits);
        evidence(fixture, prefix + "-selected");
        auto& collider = fixture.input.getCollisionDetector();
        const auto collisionSelection = collider.*member(CollisionSelection {});
        const auto comparisons = collider.*member(CollisionComparisons {});
        const auto raw = fixture.work[0].updates;
        const auto canonical = fixture.work[1].updates;
        fixture.key('a', KeyboardInputHandler::CommandDeselectAll);
        REQUIRE(fixture.input.getSelected().empty());
        REQUIRE(fixture.input.selectionCorners.empty());
        REQUIRE(fixture.input.finalSelection.isEmpty());
        REQUIRE(fixture.work[0].updates == raw);
        REQUIRE(fixture.work[1].updates == canonical);
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(collider.*member(CollisionSelection {}) == collisionSelection);
        REQUIRE(collider.*member(CollisionComparisons {}) == comparisons);
        evidence(fixture, prefix + "-a");
        selectTwo(fixture, hits);
        fixture.key(realtime ? juce::KeyPress::backspaceKey : juce::KeyPress::deleteKey,
                KeyboardInputHandler::CommandEraseSelected);
        REQUIRE(fixture.mesh().getNumCubes() == 3);
        REQUIRE(fixture.mesh().getNumVerts() == 24);
        REQUIRE(fixture.input.getSelected().empty());
        const auto removed = actions(fixture);
        REQUIRE(removed.size() == 2);
        REQUIRE(fixture.untracked());
        evidence(fixture, prefix + "-sync");
        drain(fixture, removed);
        evidence(fixture, prefix + "-actions");
        const auto remainingVertices = fixture.mesh().getVerts();
        const auto remainingCubes = fixture.mesh().getCubes();
        fixture.watch.undo();
        drain(fixture, removed, true);
        REQUIRE(fixture.mesh().getVerts() == originalVertices);
        REQUIRE(fixture.mesh().getCubes() == originalCubes);
        REQUIRE(values(fixture.mesh()) == before);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.watch.getHaveEdited());
        evidence(fixture, prefix + "-undo");
        fixture.watch.redo();
        drain(fixture, removed);
        REQUIRE(fixture.mesh().getVerts() == remainingVertices);
        REQUIRE(fixture.mesh().getCubes() == remainingCubes);
        evidence(fixture, prefix + "-redo");
    }
}

TEST_CASE("Original Time delete all recovers through real first and second cube creation",
          "[cycle][original-time-delete][recovery]") {
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    selectAllByMarquee(fixture);
    evidence(fixture, "all-selected");
    fixture.key(juce::KeyPress::deleteKey, KeyboardInputHandler::CommandEraseSelected);
    REQUIRE(fixture.mesh().getVerts().empty());
    REQUIRE(fixture.mesh().getCubes().empty());
    const auto removed = actions(fixture);
    REQUIRE(removed.size() == 2);
    evidence(fixture, "all-sync");
    drain(fixture, removed);
    evidence(fixture, "all-actions");
    const auto first = create(fixture, 0.2f, 0.3f, "recover-first");
    REQUIRE(fixture.mesh().getNumVerts() == 8);
    REQUIRE(fixture.mesh().getNumCubes() == 1);
    const auto firstValues = values(fixture.mesh());
    const auto firstVertices = fixture.mesh().getVerts();
    const auto second = create(fixture, 0.7f, 0.6f, "recover-second");
    REQUIRE(fixture.mesh().getNumVerts() == 16);
    REQUIRE(fixture.mesh().getNumCubes() == 2);
    const auto recoveredValues = values(fixture.mesh());
    const auto recoveredVertices = fixture.mesh().getVerts();
    fixture.watch.undo();
    drain(fixture, second, true);
    REQUIRE(fixture.mesh().getVerts() == firstVertices);
    REQUIRE(values(fixture.mesh()) == firstValues);
    evidence(fixture, "recover-undo-second");
    fixture.watch.undo();
    drain(fixture, first, true);
    REQUIRE(fixture.mesh().getVerts().empty());
    evidence(fixture, "recover-undo-first");
    fixture.watch.redo();
    drain(fixture, first);
    evidence(fixture, "recover-redo-first");
    fixture.watch.redo();
    drain(fixture, second);
    REQUIRE(fixture.mesh().getVerts() == recoveredVertices);
    REQUIRE(values(fixture.mesh()) == recoveredValues);
    evidence(fixture, "recover-redo-second");
}

TEST_CASE("Time deletion finishes a held transform before owning its removed cubes and safely releases capture",
          "[cycle][original-time-delete-held]") {
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_DELETE_HELD", {}) != "1") {
        SKIP("Opt in to the corrected held-deletion sequence with CYCLE_TIME_DELETE_HELD=1");
    }
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        const auto hits = distinctCubeHits(fixture);
        REQUIRE_FALSE(hits.empty());
        const auto before = values(fixture.mesh());
        const auto vertices = fixture.mesh().getVerts();
        const auto cubes = fixture.mesh().getCubes();
        const auto start = hits.front();
        fixture.input.mouseMove(fixture.event(start, start, 0));
        fixture.input.mouseDown(fixture.event(start, start, juce::ModifierKeys::leftButtonModifier));
        for (int move = 1; move <= 2; ++move) {
            fixture.input.mouseDrag(fixture.event(start.translated(7 * move, -5 * move), start,
                    juce::ModifierKeys::leftButtonModifier));
            fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        }
        const auto moved = values(fixture.mesh());
        REQUIRE(moved != before);
        REQUIRE(fixture.pendingTransform());
        const auto prefix = "held-rt" + juce::String(int(realtime));
        // The frozen original asserted on old release; its failure capsules are
        // provenance, not a successful numeric oracle for this correction.
        evidence(fixture, prefix + "-moves", false);
        fixture.key(juce::KeyPress::deleteKey, KeyboardInputHandler::CommandEraseSelected);
        const auto removed = actions(fixture);
        REQUIRE(removed.size() == 2);
        REQUIRE_FALSE(fixture.pendingTransform());
        REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions().size() == 2);
        const auto deleted = values(fixture.mesh());
        const auto deletedVertices = fixture.mesh().getVerts();
        const auto deletedCubes = fixture.mesh().getCubes();
        REQUIRE(deletedVertices.size() + VertCube::numVerts == vertices.size());
        REQUIRE(deletedCubes.size() + 1 == cubes.size());
        evidence(fixture, prefix + "-sync", false);
        drain(fixture, removed);
        REQUIRE(fixture.work[0].reductions == (realtime ? 1 : 0));
        REQUIRE(fixture.work[0].restores == 1);
        REQUIRE_FALSE(fixture.repo.get<TimeRasterizer>("TimeRasterizer").isDetailReduced());
        evidence(fixture, prefix + "-actions", false);
        const auto raw = fixture.work[0].updates;
        const auto canonical = fixture.work[1].updates;
        fixture.input.mouseUp(fixture.event(start.translated(14, -10), start, 0));
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE_FALSE(fixture.pendingTransform());
        REQUIRE(fixture.work[0].updates == raw);
        REQUIRE(fixture.work[1].updates == canonical);
        REQUIRE(fixture.work[0].restores == 1);
        REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions().size() == 2);
        REQUIRE(fixture.watch.getUndoManager().getNumActionsInCurrentTransaction() == 2);
        evidence(fixture, prefix + "-old-release", false);
        fixture.watch.undo();
        drain(fixture, removed, true);
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        REQUIRE(values(fixture.mesh()) == moved);
        REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions().size() == 1);
        evidence(fixture, prefix + "-undo-delete", false);
        fixture.watch.undo();
        REQUIRE(values(fixture.mesh()) == before);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.watch.getHaveEdited());
        evidence(fixture, prefix + "-undo-move", false);
        fixture.watch.redo();
        REQUIRE(values(fixture.mesh()) == moved);
        fixture.watch.redo();
        drain(fixture, removed);
        REQUIRE(fixture.mesh().getVerts() == deletedVertices);
        REQUIRE(fixture.mesh().getCubes() == deletedCubes);
        REQUIRE(values(fixture.mesh()) == deleted);
        REQUIRE_FALSE(fixture.pendingTransform());
        evidence(fixture, prefix + "-redo-both", false);
    }
}

TEST_CASE("Fresh Time preparation retains admission for an older borrowed snapshot after deletion history retires",
          "[cycle][time-membership-retirement]") {
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto hits = distinctCubeHits(fixture);
    selectTwo(fixture, hits);
    const auto old = fixture.input.rasterizerSnapshot();
    const auto viewable = fixture.input.depthVerts;
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    const Mesh2DSelection::Current previous {
        fixture.input.state.currentVertex, fixture.input.state.currentCube,
        fixture.input.state.currentIcpt, fixture.input.state.currentFreeVert,
        fixture.input.state.values[PanelState::CurrentCurve]
    };
    const auto pointer = fixture.input.state.currentMouse;
    fixture.key(juce::KeyPress::deleteKey, KeyboardInputHandler::CommandEraseSelected);
    const auto removed = actions(fixture);
    REQUIRE(removed.size() == 2);
    drain(fixture, removed);
    const auto fresh = fixture.input.rasterizerSnapshot();
    REQUIRE(&fresh.intercepts() != &old.intercepts());
    REQUIRE_FALSE(fresh.intercepts().empty());
    const auto freshAdmission = fixture.input.meshElementAdmission(fresh);
    const auto& survivingCubes = fixture.mesh().getCubes();
    const auto& survivingVertices = fixture.mesh().getVerts();
    REQUIRE(previous.cube != nullptr);
    REQUIRE(previous.vertex != nullptr);
    REQUIRE(std::find(survivingCubes.begin(), survivingCubes.end(), previous.cube) == survivingCubes.end());
    REQUIRE(std::find(survivingVertices.begin(), survivingVertices.end(), previous.vertex) == survivingVertices.end());
    for (const auto& intercept : fresh.intercepts()) {
        if (intercept.cube != nullptr) {
            REQUIRE(std::find(survivingCubes.begin(), survivingCubes.end(), intercept.cube) != survivingCubes.end());
            REQUIRE((!freshAdmission.cube || freshAdmission.cube(intercept.cube)));
        }
    }
    fixture.watch.reset();
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    REQUIRE_FALSE(fixture.watch.getUndoManager().canRedo());
    const auto oldAdmission = fixture.input.meshElementAdmission(old);
    REQUIRE(bool(oldAdmission.cube));
    REQUIRE(bool(oldAdmission.vertex));
    for (auto* cube : cubes) {
        REQUIRE(oldAdmission.cube(cube)
                == (std::find(survivingCubes.begin(), survivingCubes.end(), cube) != survivingCubes.end()));
    }
    for (auto* vertex : vertices) {
        REQUIRE(oldAdmission.vertex(vertex)
                == (std::find(survivingVertices.begin(), survivingVertices.end(), vertex) != survivingVertices.end()));
    }
    const auto morph = (fixture.input.*OriginalTimePoint::InteractionAccess::morph())(true);
    const MeshSelectionGeometry::Viewport viewport { fixture.panel.getViewportBounds(),
            fixture.panel.getZoomPanel()->rect, fixture.canvas->getWidth(), fixture.canvas->getHeight() };
    const auto raw = fixture.work[0].updates;
    const auto canonical = fixture.work[1].updates;
    const auto current = Mesh2DSelection::locate({ survivingVertices, old.intercepts(), viewable,
            fixture.input.dims, morph, viewport, old.paddingSize(), oldAdmission }, pointer, previous).current;
    REQUIRE((current.vertex == nullptr
            || std::find(survivingVertices.begin(), survivingVertices.end(), current.vertex) != survivingVertices.end()));
    REQUIRE((current.cube == nullptr
            || std::find(survivingCubes.begin(), survivingCubes.end(), current.cube) != survivingCubes.end()));
    const auto selected = Mesh2DSelection::interceptsInBox(old.intercepts(), morph, viewport,
            { 0, 0, fixture.canvas->getWidth(), fixture.canvas->getHeight() }, {}, oldAdmission);
    REQUIRE_FALSE(selected.empty());
    for (const auto& hit : selected) {
        REQUIRE(std::find(survivingVertices.begin(), survivingVertices.end(), hit.vertex) != survivingVertices.end());
    }
    REQUIRE(fixture.input.getSelected().empty());
    REQUIRE(fixture.work[0].updates == raw);
    REQUIRE(fixture.work[1].updates == canonical);
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
}
