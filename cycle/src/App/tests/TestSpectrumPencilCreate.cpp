#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <vector>

#include <Algo/AutoModeller.h>
#include <Inter/MorphPositioner.h>

#include "Support/OriginalSpectrumTrace.h"
#include "../../UI/Panels/MainPanel.h"

namespace {

namespace Trace = OriginalSpectrumTrace;
constexpr auto originalEnvironment = "CYCLE_SPECTRUM_PENCIL_CREATE_ORIGINAL_DIR";
constexpr auto evidenceEnvironment = "CYCLE_SPECTRUM_PENCIL_CREATE_EVIDENCE_DIR";
using Values = std::array<float, Vertex::numElements>;

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct Modeller {
    using Type = std::unique_ptr<AutoModeller> Interactor2D::*;
    friend Type member(Modeller);
};

struct FittedPoints {
    using Type = std::vector<Intercept> AutoModeller::*;
    friend Type member(FittedPoints);
};

struct FitterRandom {
    using Type = juce::Random AutoModeller::*;
    friend Type member(FitterRandom);
};

template struct PrivateRead<Modeller, &Interactor2D::pencilModeller>;
template struct PrivateRead<FittedPoints, &AutoModeller::points>;
template struct PrivateRead<FitterRandom, &AutoModeller::random>;

struct InputAccess : Interactor {
    static auto morph() { return &InputAccess::getModPosition; }
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
};

enum class Stroke { Forward, Reverse, RepeatedX, ZeroSpan };

struct Route {
    const char* prefix;
    bool magnitude;
    bool realtime;
    bool selectRight;
    int links;
    Stroke stroke;
};

struct Fixture : Trace::Fixture, InteractorListener {
    Fixture(const Route& route, Trace::Updates& opposite) : texture(panel) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = route.selectRight;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = route.realtime;
        settings.getGlobalSetting(AppSettings::LinkYellow) = (route.links & 1) != 0;
        settings.getGlobalSetting(AppSettings::LinkRed) = (route.links & 2) != 0;
        settings.getGlobalSetting(AppSettings::LinkBlue) = (route.links & 4) != 0;
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            library.setCurrentIndex(group, 0);
        }
        for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
            repo.get<GraphicRasterizer>(name).setNoiseSeed(713);
        }
        repo.get<MainPanel>("MainPanel").setPrimaryDimension(Vertex::Time, true);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
        mode(route.magnitude);
        settings.getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
        interactor.resetFinalSelection();
        interactor.*member(Modeller()) = std::make_unique<AutoModeller>(713);
        Trace::settleSelection(*this);
        interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
        interactor.addListener(this);
        watch().reset();
    }

    ~Fixture() override { interactor.removeListener(this); }

    Mesh& mesh() { return *interactor.getMesh(); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    AutoModeller& fitter() { return *(interactor.*member(Modeller())); }
    const std::vector<Intercept>& fitted() { return fitter().*member(FittedPoints()); }
    juce::int64 seed() { return (fitter().*member(FitterRandom())).getSeed(); }
    bool pending() { return (interactor.*InputAccess::transform()).isPending(); }

    void remember() {
        for (const auto* vertex : mesh().getVerts()) {
            vertices.emplace(vertex, int(vertices.size()));
        }
        for (const auto* cube : mesh().getCubes()) {
            cubes.emplace(cube, int(cubes.size()));
        }
    }

    template<class Element>
    int identity(const std::unordered_map<const Element*, int>& ledger, const Element* value) {
        if (value == nullptr) {
            return -1;
        }
        const auto found = ledger.find(value);
        REQUIRE(found != ledger.end());
        return found->second;
    }

    void cubesRemoved(const std::vector<VertCube*>& values) override {
        ++removalCalls;
        removed = values;
        const auto current = interactor.rasterizerSnapshot();
        samePreparedAtRemoval = &current.intercepts() == &preparedBefore.intercepts();
        for (auto* cube : values) {
            REQUIRE(std::find(mesh().getCubes().begin(), mesh().getCubes().end(), cube) != mesh().getCubes().end());
        }
    }

    Trace::SelectionTexture texture;
    std::unordered_map<const Vertex*, int> vertices;
    std::unordered_map<const VertCube*, int> cubes;
    std::vector<Vertex*> originalVertices;
    std::vector<VertCube*> originalCubes;
    std::vector<Values> originalValues;
    Rasterization::SnapshotView preparedBefore;
    std::vector<VertCube*> removed;
    int removalCalls {};
    bool samePreparedAtRemoval {};
};

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> pixel, juce::Point<int> start, int flags) {
    const juce::ModifierKeys modifiers(flags);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, pixel != start };
}

std::vector<ResponsiveUndoableAction*> actions(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> recorded;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(recorded);
    std::vector<ResponsiveUndoableAction*> result;
    for (const auto* item : recorded) {
        auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(item));
        REQUIRE(action != nullptr);
        result.push_back(action);
    }
    return result;
}

void drain(Fixture& fixture, const std::vector<ResponsiveUndoableAction*>& recorded, bool reverse = false) {
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    Trace::settleSelection(fixture);
    if (reverse) {
        for (auto action = recorded.rbegin(); action != recorded.rend(); ++action) {
            (*action)->handleUpdateNowIfNeeded();
        }
    } else {
        for (auto* action : recorded) {
            action->handleUpdateNowIfNeeded();
        }
    }
    Trace::settleSelection(fixture);
}

std::vector<ResponsiveUndoableAction*> seedDelay(Fixture& fixture) {
    auto& controls = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* slider = controls.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(slider != nullptr);
    controls.sliderDragStarted(slider);
    slider->setValue(slider->getValue() < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    controls.sliderValueChanged(slider);
    controls.sliderDragEnded(slider);
    controls.handleUpdateNowIfNeeded();
    const auto recorded = actions(fixture);
    REQUIRE(recorded.size() == 1);
    drain(fixture, recorded);
    return recorded;
}

void point(juce::MemoryOutputStream& bytes, Vertex2 value) {
    bytes.writeFloat(value.x);
    bytes.writeFloat(value.y);
}

// Classify cached aliases by pointer comparison; foreign storage is never read.
template<class Element>
void reference(juce::MemoryOutputStream& bytes, const std::vector<Element*>& storage, const Element* value) {
    const auto found = std::find(storage.begin(), storage.end(), value);
    const int state = value == nullptr ? 0 : found != storage.end() ? 1 : 2;
    bytes.writeInt(state);
    bytes.writeInt(state == 1 ? int(found - storage.begin()) : -1);
}

void evidence(Fixture& fixture, Trace::SelectionObserver& observer, const Trace::Updates& opposite,
              const std::array<std::uint64_t, 13>& baseline, const juce::String& name,
              int event, const juce::MouseEvent& physical, bool fullTrace = true) {
    if (fullTrace) {
        Trace::selectionEvidence(fixture, observer, opposite, baseline, name, event,
                physical.getPosition(), physical.mods.getRawFlags(), -1, 0, originalEnvironment, evidenceEnvironment);
    }
    fixture.remember();
    auto& input = fixture.interactor;
    juce::MemoryOutputStream bytes;
    bytes.writeInt(2);
    bytes.writeInt64(fixture.seed());
    for (const auto value : { input.state.currentMouse, input.state.lastMouse, input.state.start }) {
        point(bytes, value);
    }
    bytes.writeFloat(input.state.realValues[PanelState::PencilSmooth]);
    bytes.writeInt(int(input.pencilPath.size()));
    for (const auto value : input.pencilPath) {
        point(bytes, value);
    }
    bytes.writeInt(int(fixture.fitted().size()));
    for (const auto& fitted : fixture.fitted()) {
        for (const float value : { fitted.x, fitted.y, fitted.shp }) {
            bytes.writeFloat(value);
        }
    }
    for (const bool value : input.state.flags) {
        bytes.writeInt(value);
    }
    for (const bool value : input.state.mouseFlags) {
        bytes.writeInt(value);
    }
    bytes.writeInt(fixture.pending());
    for (const auto* frames : { &input.state.singleXY, &input.state.singleHorz,
                               &input.state.singleAll, &input.state.selectedFrame }) {
        bytes.writeInt(int(frames->size()));
        for (const auto& frame : *frames) {
            bytes.writeInt(fixture.identity(fixture.vertices, frame.vert));
            point(bytes, frame.origin);
            point(bytes, frame.lastValid);
        }
    }
    const auto owner = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (input.*InputAccess::morph())(true);
    const auto graphical = fixture.repo.get<GraphicRasterizer>(input.layerType == LayerGroups::GroupSpect
            ? "SpectRasterizer" : "PhaseRasterizer").getMorphPosition();
    for (const auto* morph : { &owner, &interaction, &graphical }) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
            bytes.writeFloat(morph->depthAt(dimension));
        }
    }
    const auto current = input.rasterizerSnapshot();
    bytes.writeInt(&current.intercepts() == &fixture.preparedBefore.intercepts());
    bytes.writeInt(fixture.removalCalls);
    bytes.writeInt(fixture.samePreparedAtRemoval);
    bytes.writeInt(int(fixture.removed.size()));
    for (const auto* cube : fixture.removed) {
        bytes.writeInt(fixture.identity(fixture.cubes, cube));
    }
    bytes.writeInt(int(fixture.preparedBefore.intercepts().size()));
    for (const auto& intercept : fixture.preparedBefore.intercepts()) {
        bytes.writeInt(fixture.identity(fixture.cubes, intercept.cube));
        for (const float value : { intercept.x, intercept.y, intercept.shp, intercept.adjustedX }) {
            bytes.writeFloat(value);
        }
    }
    for (const auto* vertex : fixture.mesh().getVerts()) {
        REQUIRE(fixture.vertices.count(vertex) == 1);
    }
    bytes.writeInt(fixture.mesh().getNumVerts());
    for (const auto* vertex : fixture.mesh().getVerts()) {
        bytes.writeInt(fixture.identity(fixture.vertices, vertex));
    }
    bytes.writeInt(fixture.mesh().getNumCubes());
    for (const auto* cube : fixture.mesh().getCubes()) {
        bytes.writeInt(fixture.identity(fixture.cubes, cube));
    }
    // Old vector actions retain removed points. Record their surviving values
    // separately because each fitted append normalizes the live mesh.
    bytes.writeInt(int(fixture.originalVertices.size()));
    for (std::size_t index = 0; index < fixture.originalVertices.size(); ++index) {
        const auto* vertex = fixture.originalVertices[index];
        bytes.writeInt(fixture.identity(fixture.vertices, vertex));
        bytes.writeInt(std::find(fixture.mesh().getVerts().begin(), fixture.mesh().getVerts().end(), vertex)
                != fixture.mesh().getVerts().end());
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            bytes.writeFloat(fixture.originalValues[index][dimension]);
            bytes.writeFloat(vertex->values[dimension]);
        }
    }
    auto* other = input.getOppositeInteractor();
    reference(bytes, fixture.mesh().getVerts(), other->state.currentVertex);
    reference(bytes, fixture.mesh().getCubes(), other->state.currentCube);
    point(bytes, other->state.currentMouse);
    for (const auto* frames : { &other->state.singleXY, &other->state.singleHorz,
                               &other->state.singleAll, &other->state.selectedFrame }) {
        bytes.writeInt(int(frames->size()));
        for (const auto& frame : *frames) {
            reference(bytes, fixture.mesh().getVerts(), frame.vert);
            point(bytes, frame.origin);
            point(bytes, frame.lastValid);
        }
    }
    {
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        const juce::ScopedLock lock(visual.getCalculationLock());
        const auto& columns = visual.getFreqColumns();
        REQUIRE_FALSE(columns.empty());
        const int index = SpectrumGraphicSource::displayedColumnIndex(
                fixture.repo.get<PlaybackPanel>("PlaybackPanel").getProgress(), columns.size());
        bytes.writeInt(index);
        const auto& column = columns[std::size_t(index)];
        bytes.writeInt(column.size());
        bytes.writeFloat(column.x);
        bytes.writeFloat(column.averagePower);
        bytes.writeInt(column.latency);
        bytes.writeInt(column.midiKey);
        for (int sample = 0; sample < column.size(); ++sample) {
            bytes.writeFloat(column[sample]);
        }
    }
    // Before the real vector-action drain, C1 can retain removed owners on
    // live points. Record those pointer facts without reading removed storage.
    reference(bytes, fixture.mesh().getVerts(), input.state.currentVertex);
    reference(bytes, fixture.mesh().getCubes(), input.state.currentCube);
    bytes.writeInt(fixture.mesh().getNumVerts());
    for (const auto* vertex : fixture.mesh().getVerts()) {
        bytes.writeInt(vertex->owners.size());
        for (const auto* owner : vertex->owners) {
            bytes.writeInt(fixture.identity(fixture.cubes, owner));
        }
    }
    for (const int fact : { int(current.isSampleable()), current.zeroIndex(), current.oneIndex(),
                           current.paddingSize(), int(current.wrapsVertices()) }) {
        bytes.writeInt(fact);
    }
    bytes.writeInt(int(current.intercepts().size()));
    for (const auto& intercept : current.intercepts()) {
        bytes.writeInt(fixture.identity(fixture.cubes, intercept.cube));
        for (const float value : { intercept.x, intercept.y, intercept.shp, intercept.adjustedX }) {
            bytes.writeFloat(value);
        }
        for (const bool flag : { intercept.padBefore, intercept.padAfter, intercept.isWrapped }) {
            bytes.writeInt(flag);
        }
    }
    for (const auto values : { current.waveX(), current.waveY() }) {
        bytes.writeInt(values.size());
        for (int sample = 0; sample < values.size(); ++sample) {
            bytes.writeFloat(values[sample]);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".create.bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (output.isNotEmpty()) {
        const auto file = juce::File(output).getChildFile(name + ".create.bin");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "SpectrumPencilCreate " << name << " fitted=" << fixture.fitted().size()
              << " removed=" << fixture.removed.size() << " path=" << input.pencilPath.size()
              << " cubes=" << fixture.mesh().getNumCubes() << " seed=" << fixture.seed() << '\n';
}

std::array<juce::Point<int>, 3> stroke(Fixture& fixture, Stroke kind) {
    const auto at = [&](float x, float y) { return Trace::selectionPixel(fixture, x, y); };
    switch (kind) {
        case Stroke::Forward:   return { at(0.1f, 0.2f), at(0.55f, 0.8f), at(0.95f, 0.4f) };
        case Stroke::Reverse:   return { at(0.95f, 0.4f), at(0.5f, 0.7f), at(0.05f, 0.2f) };
        case Stroke::RepeatedX: return { at(0.2f, 0.2f), at(0.2f, 0.8f), at(0.8f, 0.4f) };
        case Stroke::ZeroSpan:  return { at(0.2f, 0.2f), at(0.2f, 0.6f), at(0.2f, 0.85f) };
    }
    FAIL("Unknown original Pencil Create stroke");
    return {};
}

void run(const Route& route) {
    Trace::Updates opposite;
    Fixture fixture(route, opposite);
    const auto delay = seedDelay(fixture);
    fixture.remember();
    fixture.originalVertices = fixture.mesh().getVerts();
    fixture.originalCubes = fixture.mesh().getCubes();
    fixture.originalValues = Trace::selectionValues(fixture);
    fixture.preparedBefore = fixture.interactor.rasterizerSnapshot();
    const auto baseline = fixture.counts();
    Trace::SelectionObserver observer(fixture);
    const auto positions = stroke(fixture, route.stroke);
    const int button = route.selectRight ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::rightButtonModifier;
    const juce::String prefix(route.prefix);
    const auto record = [&](const juce::String& suffix, int event, const juce::MouseEvent& physical,
                            bool fullTrace = true) {
        evidence(fixture, observer, opposite, baseline, prefix + suffix, event, physical, fullTrace);
    };
    const auto hovered = pointer(fixture, positions[0], positions[0], 0);
    fixture.interactor.mouseMove(hovered);
    record("-before", 1, hovered);
    const auto copies = MeshOperationDiagnostics::counts();
    const auto down = pointer(fixture, positions[0], positions[0], button);
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::PaintingCreate);
    REQUIRE_FALSE(fixture.pending());
    record("-down", 2, down);
    for (int update = 1; update <= 2; ++update) {
        const auto event = pointer(fixture, positions[std::size_t(update)], positions[0], button);
        fixture.interactor.mouseDrag(event);
        REQUIRE(fixture.mesh().getVerts() == fixture.originalVertices);
        REQUIRE(fixture.mesh().getCubes() == fixture.originalCubes);
        REQUIRE(Trace::selectionValues(fixture) == fixture.originalValues);
        REQUIRE(fixture.fitted().empty());
        REQUIRE(fixture.seed() == 713);
        REQUIRE_FALSE(fixture.pending());
        REQUIRE(actions(fixture) == delay);
        record("-move" + juce::String(update) + "-sync", 9, event);
        Trace::settleSelection(fixture);
        record("-move" + juce::String(update) + "-ui", 4, event);
    }
    const auto endpoint = fixture.interactor.state.currentMouse;
    const auto up = pointer(fixture, positions[2].translated(75, 37), positions[0], 0);
    fixture.interactor.mouseUp(up);
    REQUIRE(fixture.interactor.state.currentMouse == endpoint);
    REQUIRE(fixture.interactor.pencilPath.empty());
    REQUIRE_FALSE(fixture.pending());
    const bool created = route.stroke != Stroke::ZeroSpan;
    REQUIRE((fixture.fitted().size() >= 2) == created);
    REQUIRE(fixture.removalCalls == int(created));
    if (created) {
        REQUIRE(fixture.samePreparedAtRemoval);
    } else {
        REQUIRE(fixture.seed() == 713);
        REQUIRE(fixture.mesh().getVerts() == fixture.originalVertices);
        REQUIRE(fixture.mesh().getCubes() == fixture.originalCubes);
        REQUIRE(Trace::selectionValues(fixture) == fixture.originalValues);
    }
    const auto committed = actions(fixture);
    REQUIRE(committed.size() == (created ? 2 : 1));
    if (created) {
        REQUIRE(dynamic_cast<UpdateVertexVectorAction*>(committed[0]) != nullptr);
        REQUIRE(dynamic_cast<UpdateCubeVectorAction*>(committed[1]) != nullptr);
    }
    const auto fittedVertices = fixture.mesh().getVerts();
    const auto fittedCubes = fixture.mesh().getCubes();
    const auto fittedValues = Trace::selectionValues(fixture);
    // UpdateCubeVectorAction::doPreUpdateCheck naturally validates owner links.
    // Keep pre-drain facts in V2; the unchanged full writer runs after that action.
    record("-release-sync", 3, up, !created);
    Trace::settleSelection(fixture);
    record("-release-ui", 4, up, !created);
    drain(fixture, committed);
    record("-release-actions", 4, up);
    const auto replayEvidence = [&](const juce::String& phase) {
        record(phase + "-ui", 4, up, false);
        const auto vertices = fixture.mesh().getVerts();
        const auto cubes = fixture.mesh().getCubes();
        const auto values = Trace::selectionValues(fixture);
        const auto raw = fixture.interactor.rasterizerSnapshot();
        const auto hover = pointer(fixture, positions[2], positions[0], 0);
        fixture.interactor.mouseMove(hover);
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        REQUIRE(Trace::selectionValues(fixture) == values);
        const auto after = fixture.interactor.rasterizerSnapshot();
        REQUIRE(&after.intercepts() == &raw.intercepts());
        record(phase + "-hover", 1, hover);
    };
    std::vector<Values> restored;
    for (int replay = 1; replay <= (created ? 2 : 0); ++replay) {
        fixture.watch().undo();
        drain(fixture, committed, true);
        REQUIRE(fixture.mesh().getVerts() == fixture.originalVertices);
        REQUIRE(fixture.mesh().getCubes() == fixture.originalCubes);
        if (replay == 1) {
            restored = Trace::selectionValues(fixture);
        } else {
            REQUIRE(Trace::selectionValues(fixture) == restored);
        }
        replayEvidence("-undo" + juce::String(replay));
        fixture.watch().undo();
        drain(fixture, delay);
        REQUIRE(Trace::selectionValues(fixture) == restored);
        record("-delay-undo" + juce::String(replay) + "-ui", 6, up);
        fixture.watch().redo();
        drain(fixture, delay);
        REQUIRE(Trace::selectionValues(fixture) == restored);
        record("-delay-redo" + juce::String(replay) + "-ui", 7, up);
        fixture.watch().redo();
        drain(fixture, committed);
        REQUIRE(fixture.mesh().getVerts() == fittedVertices);
        REQUIRE(fixture.mesh().getCubes() == fittedCubes);
        REQUIRE(Trace::selectionValues(fixture) == fittedValues);
        replayEvidence("-redo" + juce::String(replay));
    }
    if (!created) {
        REQUIRE(committed == delay);
        fixture.watch().undo();
        drain(fixture, delay);
        record("-delay-undo1-ui", 6, up);
        fixture.watch().redo();
        drain(fixture, delay);
        record("-delay-redo1-ui", 7, up);
    }
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
}

}

TEST_CASE("Original Spectrum fitted Pencil Create preserves ordered topology source publication and composed history",
          "[cycle][original-spectrum-pencil-create][history]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const std::array<Route, 4> routes {{
        { "magnitude-forward-rt0-right0-links7", true, false, false, 7, Stroke::Forward },
        { "phase-reverse-rt1-right1-links0", false, true, true, 0, Stroke::Reverse },
        { "magnitude-repeated-x-rt1-right1-links0", true, true, true, 0, Stroke::RepeatedX },
        { "phase-zero-span-rt0-right0-links7", false, false, false, 7, Stroke::ZeroSpan }
    }};
    for (const auto& route : routes) {
        DYNAMIC_SECTION(route.prefix) {
            run(route);
        }
    }
}
