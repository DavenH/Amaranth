#include <array>
#include <cstring>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include <UI/Panels/Texture.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalTimePointFixture.h"
#include "../CycleTour.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Inter/WaveformInter3D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"

namespace {

void receipt(const char* name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_EDIT_MENU_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_EDIT_MENU_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalEditMenu " << name << " bytes=" << bytes << '\n';
}

struct PanelAccess : Panel {
    static auto texture() { return &PanelAccess::grabTex; }
};

struct Fixture : OriginalTimePoint::Fixture {
    Fixture() : OriginalTimePoint::Fixture(false) {
        guide().Panel::getComponent()->setSize(600, 260);
        guide().layerChanged();
        guide().rasterizeAllTables();
        auto& texture = guide().*PanelAccess::texture();
        previousTexture = texture;
        if (texture == nullptr) {
            texture = &grip;
        }
        keyboard().setFocusedInteractor(&input, true);
        watch.reset();
    }
    ~Fixture() {
        auto& texture = guide().*PanelAccess::texture();
        if (texture == &grip) {
            texture = previousTexture;
        }
    }
    KeyboardInputHandler& keyboard() { return repo.get<KeyboardInputHandler>("KeyboardInputHandler"); }
    SynthMenuBarModel& menus() { return repo.get<SynthMenuBarModel>("SynthMenuBarModel"); }
    GuideCurvePanel& guide() { return repo.get<GuideCurvePanel>("GuideCurvePanel"); }
    void invoke(int id) {
        const juce::ApplicationCommandTarget::InvocationInfo command(id);
        REQUIRE(keyboard().getCommandManager().invoke(command, false));
    }
    void drain() {
        OriginalTimePoint::drain(*this, OriginalTimePoint::actions(*this));
        guide().AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    juce::var capture() {
        const auto menu = menus().getMenuForIndex(SynthMenuBarModel::EditMenu, "Edit");
        constexpr std::array<int, 7> ids { 0x2004, 0x2005, 0, 0x2006, 0x2007, 0, 5 };
        juce::Array<juce::var> rows;
        juce::PopupMenu::MenuItemIterator iterator(menu, false);
        std::size_t index {};
        while (iterator.next()) {
            REQUIRE(index < ids.size());
            const auto& item = iterator.getItem();
            REQUIRE(item.itemID == ids[index]);
            REQUIRE(item.isSeparator == (ids[index] == 0));
            REQUIRE_FALSE(item.isTicked);
            REQUIRE(item.subMenu == nullptr);
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("id", item.itemID);
            row->setProperty("label", item.text);
            row->setProperty("separator", item.isSeparator);
            row->setProperty("enabled", item.isEnabled);
            row->setProperty("command", item.commandManager != nullptr);
            if (item.commandManager != nullptr) {
                REQUIRE(item.commandManager == &keyboard().getCommandManager());
                juce::ApplicationCommandInfo command(item.itemID);
                keyboard().getCommandInfo(item.itemID, command);
                REQUIRE(item.isEnabled == ((command.flags & juce::ApplicationCommandInfo::isDisabled) == 0));
                REQUIRE(keyboard().getCommandManager().getKeyMappings()->getKeyPressesAssignedToCommand(item.itemID)
                        == command.defaultKeypresses);
                row->setProperty("name", command.shortName);
                row->setProperty("description", command.description);
                row->setProperty("category", command.categoryName);
                row->setProperty("flags", command.flags);
                juce::Array<juce::var> keys;
                for (const auto& key : command.defaultKeypresses) {
                    juce::DynamicObject::Ptr entry = new juce::DynamicObject();
                    entry->setProperty("code", key.getKeyCode());
                    entry->setProperty("modifiers", key.getModifiers().getRawFlags());
                    entry->setProperty("character", int(key.getTextCharacter()));
                    keys.add(juce::var(entry.get()));
                }
                row->setProperty("keys", keys);
            }
            rows.add(juce::var(row.get()));
            ++index;
        }
        REQUIRE(index == ids.size());
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("rows", rows);
        result->setProperty("canUndo", watch.getUndoManager().canUndo());
        result->setProperty("canRedo", watch.getUndoManager().canRedo());
        result->setProperty("undo", watch.getUndoManager().getUndoDescription());
        result->setProperty("redo", watch.getUndoManager().getRedoDescription());
        result->setProperty("transactions", watch.getUndoManager().getUndoDescriptions());
        result->setProperty("dirty", watch.getHaveEdited());
        return juce::var(result.get());
    }

    Texture grip;
    Texture* previousTexture {};
};

}

TEST_CASE("Original Edit rows and registered Undo Redo track a real two-update slider transaction",
          "[cycle][original-edit-menu][slider-history]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    REQUIRE(fixture.menus().getMenuBarNames() == juce::StringArray { "File", "Edit", "Transport", "View", "Audio", "Help" });
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalEditSlider.v1");
    const auto before = MeshOperationDiagnostics::counts();
    result->setProperty("empty", fixture.capture());
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.xmlWrites == before.xmlWrites);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    auto& group = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double original = knob->getValue();
    group.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    group.sliderDragEnded(knob);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions().size() == 1);
    result->setProperty("edited", fixture.capture());
    result->setProperty("editedValue", knob->getValue());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == original);
    result->setProperty("undone", fixture.capture());
    result->setProperty("undoneValue", knob->getValue());
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    result->setProperty("redone", fixture.capture());
    result->setProperty("redoneValue", knob->getValue());
    fixture.drain();
    receipt("edit-slider-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Edit transaction names come from actual cube creation point movement and guide assignment",
          "[cycle][original-edit-menu][action-names]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    const juce::ScopedValueSetter<juce::ModifierKeys> keys(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto initialCubes = fixture.mesh().getNumCubes();
    const auto start = fixture.pixel(0.47f, 0.65f);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.mesh().getNumCubes() == initialCubes + 1);
    REQUIRE(OriginalTimePoint::actions(fixture).size() == 2);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalEditActionNames.v1");
    result->setProperty("cubeAddition", fixture.capture());
    fixture.drain();
    const auto inserted = OriginalTimePoint::values(fixture.mesh());
    for (int move = 1; move <= 2; ++move) {
        fixture.input.mouseDrag(fixture.pointer(start.translated(move * 7, move * -5), start, true));
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    fixture.input.mouseUp(fixture.pointer(start.translated(14, -10), start, false));
    fixture.drain();
    const auto moved = OriginalTimePoint::values(fixture.mesh());
    REQUIRE(moved != inserted);
    result->setProperty("vertexMovement", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(OriginalTimePoint::values(fixture.mesh()) == inserted);
    result->setProperty("vertexUndone", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(OriginalTimePoint::values(fixture.mesh()) == moved);
    fixture.invoke(KeyboardInputHandler::CommandEraseSelected);
    REQUIRE(fixture.mesh().getNumCubes() == initialCubes);
    fixture.drain();
    result->setProperty("cubeDeletion", fixture.capture());

    auto& properties = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
    fixture.input.getSelected() = { fixture.mesh().getVerts()[32], fixture.mesh().getVerts()[33] };
    fixture.input.setMovingVertsFromSelected();
    properties.setSize(219, 211);
    properties.updateComboBoxes();
    properties.focusGained(&fixture.input);
    auto* box = dynamic_cast<juce::ComboBox*>(properties.getComponent(CycleTour::TargPhsBox));
    REQUIRE(box != nullptr);
    auto* cube = fixture.input.getSelected().front()->owners.getFirst();
    REQUIRE(cube != nullptr);
    const int original = cube->guideCurveAt(Vertex::Phase);
    const int destination = original == 0 ? 1 : 0;
    REQUIRE(fixture.repo.get<MeshLibrary>("MeshLibrary").getLayerGroup(LayerGroups::GroupGuideCurve).size() > destination);
    fixture.watch.reset();
    box->setSelectedId(destination + 2, juce::sendNotificationSync);
    result->setProperty("guideAssignment", fixture.capture());
    result->setProperty("guideInitialMapping", cube->guideCurveAt(Vertex::Phase));
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    result->setProperty("guideUndone", fixture.capture());
    REQUIRE(cube->guideCurveAt(Vertex::Phase) == original);
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(cube->guideCurveAt(Vertex::Phase) == destination);
    fixture.drain();
    properties.cancelPendingUpdate();
    result->setProperty("guideRedone", fixture.capture());
    result->setProperty("guideRedoneMapping", cube->guideCurveAt(Vertex::Phase));
    receipt("edit-action-names-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Edit Erase follows retained interactor focus and real point membership history",
          "[cycle][original-edit-menu][focus][point-history]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    auto& guide = fixture.guide();
    const auto timeVertices = fixture.mesh().getVerts();
    fixture.input.getSelected() = { timeVertices[32] };
    fixture.input.setMovingVertsFromSelected();
    guide.getSelected().clear();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalEditFocus.v1");
    result->setProperty("selectedTime", fixture.capture());
    fixture.keyboard().setFocusedInteractor(&guide, true);
    result->setProperty("emptyGuide", fixture.capture());
    auto* mesh = guide.getCurrentMesh();
    REQUIRE(mesh != nullptr);
    const auto vertices = mesh->getVerts();
    guide.state.currentMouse = Vertex2(0.47f, 0.65f);
    REQUIRE(guide.doCreateVertex());
    REQUIRE(mesh->getVerts().size() == vertices.size() + 1);
    REQUIRE(guide.getSelected().size() == 1);
    result->setProperty("pointAddition", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandEraseSelected);
    REQUIRE(mesh->getVerts() == vertices);
    REQUIRE(fixture.mesh().getVerts() == timeVertices);
    REQUIRE(fixture.input.getSelected() == std::vector<Vertex*> { timeVertices[32] });
    fixture.drain();
    result->setProperty("pointDeletion", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(mesh->getVerts().size() == vertices.size() + 1);
    result->setProperty("pointUndone", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(mesh->getVerts() == vertices);
    fixture.keyboard().setFocusedInteractor(&fixture.repo.get<WaveformInter3D>("WaveformInter3D"), true);
    result->setProperty("surfaceFocus", fixture.capture());
    fixture.drain();
    receipt("edit-focus-v1.json", juce::var(result.get()));
}
