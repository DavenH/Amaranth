#include <algorithm>
#include <cstring>
#include <iostream>
#include <optional>

#include <catch2/catch_test_macros.hpp>

#include <UI/Panels/Texture.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalTimePointFixture.h"
#include "../CycleTour.h"
#include "../KeyboardInputHandler.h"
#include "../../Inter/WaveformInter3D.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"

namespace {

void receipt(const char* name, const juce::var& facts, bool compareOriginal = true) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_FOCUSED_ERASE_ORIGINAL_DIR", {});
    if (compareOriginal && original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_FOCUSED_ERASE_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalFocusedErase " << name << " bytes=" << bytes << '\n';
}

int vertexIndex(const Mesh& mesh, const Vertex* vertex) {
    const auto found = std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex);
    return found == mesh.getVerts().end() ? -1 : int(found - mesh.getVerts().begin());
}

juce::var meshFacts(Interactor& input) {
    auto* mesh = input.getMesh();
    REQUIRE(mesh != nullptr);
    juce::Array<juce::var> vertices;
    for (auto* vertex : mesh->getVerts()) {
        juce::Array<juce::var> values;
        for (const float value : vertex->values) {
            values.add(value);
        }
        vertices.add(values);
    }
    juce::Array<juce::var> cubes;
    for (const auto* cube : mesh->getCubes()) {
        juce::Array<juce::var> corners;
        for (const auto* vertex : cube->lineVerts) {
            corners.add(vertexIndex(*mesh, vertex));
        }
        cubes.add(corners);
    }
    juce::Array<juce::var> selected;
    for (const auto* vertex : input.getSelected()) {
        selected.add(vertexIndex(*mesh, vertex));
    }
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("vertices", vertices);
    result->setProperty("cubes", cubes);
    result->setProperty("selected", selected);
    result->setProperty("action", input.state.actionState);
    result->setProperty("lowered", input.state.flags[PanelState::LoweredRes]);
    return juce::var(result.get());
}

struct PanelAccess : Panel {
    static auto texture() { return &PanelAccess::grabTex; }
};

struct Fixture : OriginalTimePoint::Fixture {
    explicit Fixture(bool realtime = false) : OriginalTimePoint::Fixture(realtime) {
        guide().Panel::getComponent()->setSize(600, 260);
        guide().layerChanged();
        guide().rasterizeAllTables();
        attachTexture(panel, timeTexture, previousTimeTexture);
        attachTexture(guide(), guideTexture, previousGuideTexture);
        properties().setSize(219, 211);
        properties().updateComboBoxes();
        watch.reset();
    }

    ~Fixture() {
        properties().cancelPendingUpdate();
        detachTexture(panel, timeTexture, previousTimeTexture);
        detachTexture(guide(), guideTexture, previousGuideTexture);
    }

    static void attachTexture(Panel& panel, Texture& fallback, Texture*& previous) {
        auto& texture = panel.*PanelAccess::texture();
        previous = texture;
        if (texture == nullptr) {
            texture = &fallback;
        }
    }

    static void detachTexture(Panel& panel, Texture& fallback, Texture* previous) {
        auto& texture = panel.*PanelAccess::texture();
        if (texture == &fallback) {
            texture = previous;
        }
    }

    GuideCurvePanel& guide() { return repo.get<GuideCurvePanel>("GuideCurvePanel"); }
    KeyboardInputHandler& keyboard() { return repo.get<KeyboardInputHandler>("KeyboardInputHandler"); }
    VertexPropertiesPanel& properties() { return repo.get<VertexPropertiesPanel>("VertexPropertiesPanel"); }

    juce::MouseEvent event(juce::Component& canvas, juce::Point<int> at, int buttons,
                          std::optional<juce::Point<int>> pressed = {}) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(buttons);
        const auto origin = pressed.value_or(at);
        return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys(buttons),
                 1.f, 0.f, 0.f, 0.f, 0.f, &canvas, &canvas, juce::Time(1), origin.toFloat(), juce::Time(1), 1,
                 buttons != 0 && pressed && at != origin };
    }

    void createTime() {
        const auto at = pixel(0.47f, 0.65f);
        input.mouseEnter(event(*canvas, at, 0));
        input.mouseMove(event(*canvas, at, 0));
        input.mouseDown(event(*canvas, at, juce::ModifierKeys::rightButtonModifier));
        REQUIRE(input.state.actionState == PanelState::CreatingVertex);
        REQUIRE(properties().getCurrentInteractor() == &input);
        drain();
        for (int move = 1; move <= 2; ++move) {
            input.mouseDrag(event(*canvas, at.translated(move * 7, move * -5),
                    juce::ModifierKeys::rightButtonModifier, at));
            input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        }
        timePoint = at.translated(14, -10);
        input.mouseUp(event(*canvas, timePoint, 0, at));
        drain();
        REQUIRE_FALSE(input.getSelected().empty());
    }

    void clickTime() {
        const auto at = timePoint;
        input.mouseMove(event(*canvas, at, 0));
        input.mouseDown(event(*canvas, at, juce::ModifierKeys::leftButtonModifier));
        REQUIRE(properties().getCurrentInteractor() == &input);
        input.mouseUp(event(*canvas, at, 0));
        drain();
        REQUIRE_FALSE(input.getSelected().empty());
    }

    void clickGuide() {
        auto* mesh = guide().getMesh();
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->getNumVerts() > 4);
        auto* vertex = mesh->getVerts()[4];
        const juce::Point<int> at(juce::roundToInt(guide().sx(vertex->values[Vertex::Phase])),
                                 juce::roundToInt(guide().sy(vertex->values[Vertex::Amp])));
        auto& canvas = *guide().Panel::getComponent();
        guide().mouseEnter(event(canvas, at, 0));
        guide().mouseMove(event(canvas, at, 0));
        guide().mouseDown(event(canvas, at, juce::ModifierKeys::leftButtonModifier));
        REQUIRE(properties().getCurrentInteractor() == &guide());
        guide().mouseUp(event(canvas, at, 0));
        drain();
        REQUIRE(guide().getSelected() == std::vector<Vertex*> { vertex });
    }

    void invoke(int id, juce::Component* origin) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        juce::ApplicationCommandTarget::InvocationInfo command(id);
        command.originatingComponent = origin;
        REQUIRE(keyboard().getCommandManager().invoke(command, false));
    }

    void drain() {
        OriginalTimePoint::drain(*this, OriginalTimePoint::actions(*this));
        guide().AsyncUIUpdater::handleUpdateNowIfNeeded();
        repo.get<WaveformInter3D>("WaveformInter3D").AsyncUIUpdater::handleUpdateNowIfNeeded();
        properties().cancelPendingUpdate();
    }

    juce::var capture() {
        juce::ApplicationCommandInfo command(KeyboardInputHandler::CommandEraseSelected);
        keyboard().getCommandInfo(command.commandID, command);
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("keyboardSource", keyboard().getCurrentInteractor()->getName());
        auto* inspector = properties().getCurrentInteractor();
        result->setProperty("inspectorSource", inspector != nullptr ? inspector->getName() : juce::String());
        result->setProperty("eraseFlags", command.flags);
        result->setProperty("time", meshFacts(input));
        result->setProperty("guide", meshFacts(guide()));
        result->setProperty("undo", watch.getUndoManager().getUndoDescription());
        result->setProperty("redo", watch.getUndoManager().getRedoDescription());
        result->setProperty("transactions", watch.getUndoManager().getUndoDescriptions());
        result->setProperty("dirty", watch.getHaveEdited());
        juce::Array<juce::var> counts;
        for (const auto& stage : work) {
            counts.add(juce::Array<juce::var> { juce::int64(stage.updates), juce::int64(stage.reductions),
                                              juce::int64(stage.restores) });
        }
        result->setProperty("timeWork", counts);
        return juce::var(result.get());
    }

    Texture timeTexture;
    Texture guideTexture;
    Texture* previousTimeTexture {};
    Texture* previousGuideTexture {};
    juce::Point<int> timePoint;
};

}

TEST_CASE("Original ordinary canvas down routes global Erase through its semantic source focus",
          "[cycle][original-focused-erase][ordinary-focus]") {
    for (const bool guideSource : { false, true }) {
        DYNAMIC_SECTION((guideSource ? "Guide" : "Time")) {
            ColdBootstrapProof::PrivateHome home;
            Fixture fixture;
            const juce::ScopedValueSetter<juce::ModifierKeys> keys(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
            auto& defaultSource = fixture.repo.get<WaveformInter3D>("WaveformInter3D");
            REQUIRE(fixture.keyboard().getCurrentInteractor() == &defaultSource);
            const auto initialCubes = fixture.mesh().getNumCubes();
            fixture.createTime();
            REQUIRE(fixture.keyboard().getCurrentInteractor() == &fixture.input);
            REQUIRE(fixture.mesh().getNumCubes() == initialCubes + 1);
            juce::DynamicObject::Ptr result = new juce::DynamicObject();
            result->setProperty("schema", "OriginalFocusedErase.ordinary.v2");
            result->setProperty("createdTime", fixture.capture());
            if (guideSource) {
                fixture.clickGuide();
            } else {
                fixture.clickTime();
            }
            Interactor* expectedSource = guideSource ? static_cast<Interactor*>(&fixture.guide()) : &fixture.input;
            REQUIRE(fixture.keyboard().getCurrentInteractor() == expectedSource);
            const auto timeValues = OriginalTimePoint::values(fixture.mesh());
            const auto guideVertices = fixture.guide().getMesh()->getVerts();
            const auto guideValues = OriginalTimePoint::values(*fixture.guide().getMesh());
            const auto guideSelection = fixture.guide().getSelected();
            result->setProperty("ordinaryDown", fixture.capture());
            auto* origin = guideSource ? fixture.guide().Panel::getComponent() : fixture.canvas;
            fixture.invoke(KeyboardInputHandler::CommandEraseSelected, origin);
            result->setProperty("eraseSync", fixture.capture());
            if (guideSource) {
                REQUIRE(OriginalTimePoint::values(fixture.mesh()) == timeValues);
                REQUIRE(fixture.guide().getMesh()->getVerts().size() + 1 == guideVertices.size());
            } else {
                REQUIRE(fixture.mesh().getNumCubes() == initialCubes);
                REQUIRE(fixture.guide().getMesh()->getVerts() == guideVertices);
                REQUIRE(OriginalTimePoint::values(*fixture.guide().getMesh()) == guideValues);
                REQUIRE(fixture.guide().getSelected() == guideSelection);
            }
            fixture.drain();
            result->setProperty("eraseSettled", fixture.capture());
            const auto erasedTime = OriginalTimePoint::values(fixture.mesh());
            const auto erasedGuide = OriginalTimePoint::values(*fixture.guide().getMesh());
            fixture.invoke(KeyboardInputHandler::CommandUndo, origin);
            fixture.drain();
            REQUIRE(OriginalTimePoint::values(fixture.mesh()) == timeValues);
            REQUIRE(OriginalTimePoint::values(*fixture.guide().getMesh()) == guideValues);
            result->setProperty("undone", fixture.capture());
            fixture.invoke(KeyboardInputHandler::CommandRedo, origin);
            fixture.drain();
            REQUIRE(OriginalTimePoint::values(fixture.mesh()) == erasedTime);
            REQUIRE(OriginalTimePoint::values(*fixture.guide().getMesh()) == erasedGuide);
            result->setProperty("redone", fixture.capture());
            receipt(guideSource ? "focused-erase-ordinary-guide-v2.json" : "focused-erase-ordinary-time-v2.json",
                    juce::var(result.get()), false);
        }
    }
}

TEST_CASE("Original assigned source controls route Erase and its inverse to the actual Time or Guide mesh",
          "[cycle][original-focused-erase][assigned-focus]") {
    for (const bool guideSource : { false, true }) {
        DYNAMIC_SECTION((guideSource ? "Guide" : "Time")) {
            ColdBootstrapProof::PrivateHome home;
            Fixture fixture;
            const juce::ScopedValueSetter<juce::ModifierKeys> keys(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
            fixture.createTime();
            fixture.clickGuide();
            Interactor& source = guideSource ? static_cast<Interactor&>(fixture.guide()) : fixture.input;
            auto* origin = guideSource ? fixture.guide().Panel::getComponent() : fixture.canvas;
            fixture.keyboard().setFocusedInteractor(&source, true);
            auto* mesh = source.getMesh();
            const auto before = OriginalTimePoint::values(*mesh);
            const auto time = OriginalTimePoint::values(fixture.mesh());
            const auto guide = OriginalTimePoint::values(*fixture.guide().getMesh());
            juce::DynamicObject::Ptr result = new juce::DynamicObject();
            result->setProperty("schema", "OriginalFocusedErase.assigned.v1");
            result->setProperty("before", fixture.capture());
            fixture.invoke(KeyboardInputHandler::CommandEraseSelected, origin);
            REQUIRE(mesh->getNumVerts() < int(before.size()));
            if (guideSource) {
                REQUIRE(OriginalTimePoint::values(fixture.mesh()) == time);
            } else {
                REQUIRE(OriginalTimePoint::values(*fixture.guide().getMesh()) == guide);
            }
            fixture.drain();
            const auto erased = OriginalTimePoint::values(*mesh);
            result->setProperty("erased", fixture.capture());
            fixture.invoke(KeyboardInputHandler::CommandUndo, origin);
            fixture.drain();
            REQUIRE(OriginalTimePoint::values(*mesh) == before);
            result->setProperty("undone", fixture.capture());
            fixture.invoke(KeyboardInputHandler::CommandRedo, origin);
            fixture.drain();
            REQUIRE(OriginalTimePoint::values(*mesh) == erased);
            result->setProperty("redone", fixture.capture());
            receipt(guideSource ? "focused-erase-assigned-guide-v1.json" : "focused-erase-assigned-time-v1.json",
                    juce::var(result.get()));
        }
    }
}

TEST_CASE("Original Erase during a held scalar inspector drag retains its actual release callback sequence",
          "[cycle][original-focused-erase][held-inspector]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(true);
    const juce::ScopedValueSetter<juce::ModifierKeys> keys(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto initialCubes = fixture.mesh().getNumCubes();
    fixture.createTime();
    fixture.keyboard().setFocusedInteractor(&fixture.input, true);
    auto& properties = fixture.properties();
    auto* slider = dynamic_cast<juce::Slider*>(properties.getComponent(CycleTour::TargAmpSlider));
    REQUIRE(slider != nullptr);
    REQUIRE(slider->isEnabled());
    const auto before = OriginalTimePoint::values(fixture.mesh());
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalFocusedErase.heldScalar.v1");
    result->setProperty("before", fixture.capture());
    properties.sliderDragStarted(slider);
    slider->setValue(0.60, juce::sendNotificationSync);
    fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    slider->setValue(0.55, juce::sendNotificationSync);
    fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    REQUIRE(OriginalTimePoint::values(fixture.mesh()) != before);
    result->setProperty("held", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandEraseSelected, slider);
    REQUIRE(fixture.mesh().getNumCubes() == initialCubes);
    result->setProperty("eraseSync", fixture.capture());
    fixture.drain();
    result->setProperty("eraseSettled", fixture.capture());
    properties.sliderDragEnded(slider);
    result->setProperty("releaseSync", fixture.capture());
    fixture.drain();
    result->setProperty("releaseSettled", fixture.capture());
    receipt("focused-erase-held-scalar-v1.json", juce::var(result.get()));
}
