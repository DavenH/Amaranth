#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/InteractorListener.h>
#include <Inter/UndoableActions.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/CycleTestHarness.h"
#include "Support/IrModellerTestSupport.h"
#include "Support/OriginalIrModellerFixture.h"
#include "../CycleEffectsDocument.h"
#include "../CycleMeshLibraryConfig.h"
#include "../Directories.h"
#include "../KeyboardInputHandler.h"
#include "../MeshPresetCatalog.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Audio/SynthAudioSource.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/Widgets/Controls/MeshSelector.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

using IrModellerTestSupport::floatBytes;
constexpr int group = LayerGroups::GroupIrModeller;
constexpr int blockSize = 128;

using OriginalIrModeller::Fixture;
using OriginalIrModeller::equal;
using OriginalIrModeller::facts;
using OriginalIrModeller::vertices;

void receipt(const juce::String& name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_CHOOSER_POST_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_CHOOSER_POST_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "SharedC1IrMeshChooser " << name << " bytes=" << bytes << '\n';
}

struct Observer final : InteractorListener, MeshLibrary::Listener {
    explicit Observer(Fixture& fixture) : fixture(fixture) {
        fixture.panel.addListener(this);
        subscription = fixture.library.subscribe(*this);
    }
    ~Observer() override {
        subscription.reset();
        fixture.panel.removeListener(this);
    }
    void selectionChanged(Mesh*, const std::vector<VertexFrame>&) override { append(0, -1); }
    void focusGained(Interactor*) override { append(1, -1); }
    void effectiveMeshChanged(int owner, Mesh*, MeshLibrary::ChangeCause cause) override {
        if (owner == group) {
            append(2, int(cause));
        }
    }
    void append(int kind, int cause) {
        auto row = facts(fixture, operation);
        row.getDynamicObject()->setProperty("kind", kind);
        row.getDynamicObject()->setProperty("cause", cause);
        calls.add(std::move(row));
    }
    Fixture& fixture;
    juce::String operation { "setup" };
    juce::Array<juce::var> calls;
    std::unique_ptr<MeshLibrary::ListenerSubscription> subscription;
};

struct Chooser {
    explicit Chooser(Fixture& fixture) :
            fixture  (fixture)
        ,   observer (fixture) {
        auto* controls = fixture.panel.getPanelControls();
        REQUIRE(controls != nullptr);
        selector = dynamic_cast<MeshSelector<Mesh>*>(controls->meshSelector);
        REQUIRE(selector != nullptr);
        catalog.open(meshPresetCatalogRoots(fixture.repo.get<Directories>("Directories"), "ir-modeller"), "mesh", true);
        REQUIRE(entry("blip-short") > 0);
        REQUIRE(entry("brickwall") > 0);
        selector->prepareForPopup();
    }
    ~Chooser() {
        // Retire every borrowed preview before the selector/catalog owner.
        fixture.panel.previewMeshEnded(nullptr);
    }
    int entry(const juce::String& label) const {
        for (const auto& row : catalog.entries()) {
            if (row.label == label) {
                return row.id;
            }
        }
        return 0;
    }
    void record(const juce::String& name, const juce::var& output = {}) {
        auto row = facts(fixture, name);
        row.getDynamicObject()->setProperty("output", output);
        row.getDynamicObject()->setProperty("callbackCount", observer.calls.size());
        phases.add(std::move(row));
    }
    void finishPhases(const juce::String& name) {
        observer.operation = name + "-ui";
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        record(name + "-ui");
        record(name + "-graphic128-before-audio", fixture.graphicOutput());
        record(name + "-audio128", fixture.drainAudio());
        record(name + "-graphic128", fixture.graphicOutput());
    }
    void command(const juce::String& name, int id) {
        observer.operation = name;
        selector->itemWasSelected(id);
        record(name);
        finishPhases(name);
    }
    void preview(const juce::String& name, const juce::String& label) {
        observer.operation = name;
        selector->mouseOverItem(entry(label));
        REQUIRE(fixture.library.getEffectiveMesh(group) != &fixture.mesh());
        record(name);
        finishPhases(name);
    }
    void revert(const juce::String& name) {
        observer.operation = name;
        selector->revert();
        REQUIRE(fixture.library.getEffectiveMesh(group) == &fixture.mesh());
        record(name);
        finishPhases(name);
    }
    void savePreview() {
        SaveItem<Mesh> form(&fixture.repo, "ir-modeller", "mesh", selector);
        form.setFolder("chooser-gate");
        juce::Button* button = nullptr;
        for (auto* child : form.getChildren()) {
            if (auto* label = dynamic_cast<juce::Label*>(child); label != nullptr && label->getName() == "Save editor") {
                label->setText("saved-durable", juce::dontSendNotification);
            }
            if (auto* candidate = dynamic_cast<juce::Button*>(child)) {
                button = candidate;
            }
        }
        REQUIRE(button != nullptr);
        observer.operation = "save-preview";
        form.buttonClicked(button);
        record("save-preview");
        const auto base = fixture.repo.get<Directories>("Directories").getUserMeshDir() + "ir-modeller/";
        const auto location = MeshPresetSaveFile::locate(base, "chooser-gate", "saved-durable", "mesh");
        REQUIRE(location.file.existsAsFile());
        MeshPresetCatalog<Mesh> saved;
        saved.open({ location.directory.getFullPathName() + juce::File::getSeparatorString(), {}, {} }, "mesh", true);
        REQUIRE(saved.entries().size() == 1);
        const auto restored = saved.readSelection(saved.entries().front().id);
        REQUIRE(restored != nullptr);
        REQUIRE(equal(vertices(*restored), vertices(fixture.mesh())));
        REQUIRE_FALSE(equal(vertices(*restored), vertices(*fixture.library.getEffectiveMesh(group))));
        savedVertices = vertices(*restored);
    }
    void write(const juce::String& file) {
        auto result = PresetJson::object();
        result->setProperty("schema", "IrMeshChooserPostExtraction.v1");
        result->setProperty("phases", phases);
        result->setProperty("sourceCallbacks", observer.calls);
        result->setProperty("savedVertices", savedVertices);
        result->setProperty("corrections", juce::Array<juce::var> {
                "Paste requires a compatible Ready clipboard.",
                "Typed accept retires the borrowed preview and owns the freshly decoded mesh.",
                "Paste requests graphic IR preparation after Selection and leaves audio queued.",
                "Destructive aliases retire quietly before write; original selection notification phase remains."
        });
        receipt(file, PresetJson::toVar(result));
    }

    Fixture& fixture;
    Observer observer;
    MeshPresetCatalog<Mesh> catalog;
    MeshSelector<Mesh>* selector {};
    juce::Array<juce::var> phases;
    juce::var savedVertices;
};

void retainedHistory(Fixture& fixture, Chooser& chooser, ResponsiveUndoableAction& action) {
    const auto changed = vertices(fixture.mesh());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    action.handleUpdateNowIfNeeded();
    chooser.record("delay-undo");
    REQUIRE(equal(vertices(fixture.mesh()), changed));
    REQUIRE(fixture.repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback) == fixture.delayBefore);
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    action.handleUpdateNowIfNeeded();
    chooser.record("delay-redo");
    REQUIRE(equal(vertices(fixture.mesh()), changed));
    REQUIRE(fixture.repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback) == 0.73);
}

}

TEST_CASE("Shared C1 enabled IR chooser separates callback UI audio and graphic completion",
          "[cycle][ir-mesh-chooser-post-extraction][enabled][durable]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(true);
    Chooser chooser(fixture);
    const auto original = vertices(fixture.mesh());
    chooser.record("before");
    fixture.selectInterior();
    chooser.record("selected");
    chooser.preview("preview-blip", "blip-short");
    chooser.command("copy-preview", MeshSelector<Mesh>::MeshCopy);
    REQUIRE(equal(vertices(fixture.mesh()), original));
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    chooser.savePreview();
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    chooser.selector->mouseLeftItem(chooser.entry("blip-short"));
    REQUIRE(chooser.selector->isTimerRunning(MeshSelector<Mesh>::RevertTimer));
    chooser.preview("preview-brickwall-reentry", "brickwall");
    REQUIRE_FALSE(chooser.selector->isTimerRunning(MeshSelector<Mesh>::RevertTimer));
    chooser.selector->mouseLeftItem(chooser.entry("brickwall"));
    REQUIRE(chooser.selector->isTimerRunning(MeshSelector<Mesh>::RevertTimer));
    chooser.observer.operation = "leave-timer";
    chooser.selector->timerCallback(MeshSelector<Mesh>::RevertTimer);
    REQUIRE_FALSE(chooser.selector->isTimerRunning(MeshSelector<Mesh>::RevertTimer));
    chooser.record("leave-timer");
    chooser.finishPhases("leave-timer");
    REQUIRE(fixture.library.getEffectiveMesh(group) == &fixture.mesh());
    chooser.preview("preview-before-revert", "blip-short");
    chooser.revert("revert");
    chooser.command("accept-brickwall", chooser.entry("brickwall"));
    REQUIRE_FALSE(equal(vertices(fixture.mesh()), original));
    REQUIRE(fixture.watch.getHaveEdited());
    REQUIRE(fixture.panel.getSelected().empty());
    REQUIRE(fixture.panel.state.currentVertex == nullptr);
    chooser.selector->prepareForPopup();
    auto& action = fixture.delayHistory();
    const auto history = fixture.watch.getUndoManager().getUndoDescriptions();
    auto* samePointer = &fixture.mesh();
    chooser.command("same-pointer-paste", MeshSelector<Mesh>::MeshPaste);
    REQUIRE(&fixture.mesh() == samePointer);
    REQUIRE(equal(vertices(fixture.mesh()), original));
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
    retainedHistory(fixture, chooser, action);
    chooser.selector->prepareForPopup();
    chooser.preview("preview-before-accept", "blip-short");
    auto* borrowed = fixture.library.getEffectiveMesh(group);
    chooser.command("typed-accept-retires-borrowed-preview", chooser.entry("brickwall"));
    REQUIRE(fixture.library.getEffectiveMesh(group) == &fixture.mesh());
    REQUIRE(fixture.library.getEffectiveMesh(group) != borrowed);
    chooser.observer.operation = "explicit-preview-retirement";
    fixture.panel.previewMeshEnded(nullptr);
    chooser.record("explicit-preview-retirement");
    chooser.finishPhases("explicit-preview-retirement");
    chooser.write("ir-chooser-post-enabled.json");
}

TEST_CASE("Shared C1 disabled imported IR retains its supported wave through mesh commands",
          "[cycle][ir-mesh-chooser-post-extraction][disabled][imported-wave]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(false);
    const auto file = IrModellerTestSupport::writeShortImpulseWave();
    REQUIRE(fixture.effect.getWrapper().load(file.getFullPathName()) == 0);
    fixture.panel.setWaveImpulsePath(file.getFullPathName());
    fixture.panel.loadWaveFile();
    fixture.panel.updateDspSync();
    fixture.drainAudio();
    REQUIRE(fixture.effect.isUsingWave());
    REQUIRE(fixture.effect.isWavLoaded());
    const auto source = ConvTest::state(fixture.effect);
    Chooser chooser(fixture);
    chooser.record("imported-before");
    chooser.command("copy", MeshSelector<Mesh>::MeshCopy);
    chooser.preview("disabled-wave-preview-blip", "blip-short");
    chooser.revert("disabled-wave-revert");
    chooser.command("disabled-wave-accept", chooser.entry("brickwall"));
    chooser.selector->prepareForPopup();
    auto& action = fixture.delayHistory();
    const auto history = fixture.watch.getUndoManager().getUndoDescriptions();
    auto* samePointer = &fixture.mesh();
    chooser.command("disabled-wave-paste", MeshSelector<Mesh>::MeshPaste);
    REQUIRE(&fixture.mesh() == samePointer);
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
    chooser.selector->prepareForPopup();
    const auto beforeDouble = fixture.mesh().getNumVerts();
    chooser.command("disabled-wave-double", MeshSelector<Mesh>::MeshDouble);
    REQUIRE(&fixture.mesh() == samePointer);
    REQUIRE(fixture.mesh().getNumVerts() == beforeDouble * 2);
    retainedHistory(fixture, chooser, action);
    const auto after = ConvTest::state(fixture.effect);
    for (const char* field : { "waveLoaded", "usingWave", "waveSampleRate", "loadedPath", "waveChannels", "waveLeft", "waveRight" }) {
        CAPTURE(field);
        REQUIRE(equal(PresetJson::property(source, field), PresetJson::property(after, field)));
    }
    chooser.write("ir-chooser-post-disabled-wave.json");
}

TEST_CASE("Shared C1 selected IR padded Double retains four movement packs and unrelated history",
          "[cycle][ir-mesh-chooser-post-extraction][selected-double][retained-frames]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(true);
    Chooser chooser(fixture);
    auto& action = fixture.delayHistory();
    fixture.selectInterior();
    chooser.record("before-selected-double");
    const auto before = facts(fixture, "selection");
    const auto storage = fixture.mesh().getVerts();
    const auto history = fixture.watch.getUndoManager().getUndoDescriptions();
    const auto callbacks = chooser.observer.calls.size();
    auto* samePointer = &fixture.mesh();
    chooser.command("selected-double", MeshSelector<Mesh>::MeshDouble);
    REQUIRE(&fixture.mesh() == samePointer);
    REQUIRE(fixture.mesh().getNumVerts() == int(storage.size() * 2));
    REQUIRE(std::equal(storage.begin(), storage.end(), fixture.mesh().getVerts().begin()));
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
    REQUIRE(chooser.observer.calls.size() == callbacks);
    const auto after = facts(fixture, "selection");
    for (const char* field : { "current", "indices", "selected", "frames" }) {
        CAPTURE(field);
        REQUIRE(equal(PresetJson::property(before, field), PresetJson::property(after, field)));
    }
    retainedHistory(fixture, chooser, action);
    chooser.write("ir-chooser-post-selected-double.json");
}

TEST_CASE("IR chooser Paste prepares the copied authored graphic source and defers its audio impulse",
          "[cycle][ir-chooser-paste-source][authored][pending-audio]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(true);
    Chooser chooser(fixture);
    chooser.command("copy-source", MeshSelector<Mesh>::MeshCopy);
    const auto copiedVertices = vertices(fixture.mesh());
    const auto copied = ConvTest::state(fixture.effect);
    const auto copiedGraphic = fixture.effect.graphicProduct();
    REQUIRE(copiedGraphic != nullptr);
    const auto expectedImpulse = floatBytes(copiedGraphic->impulse());
    const auto expectedMagnitudes = floatBytes(copiedGraphic->magnitudes());
    const auto expectedAudio = PresetJson::property(copied, "audioFiltered");
    chooser.command("accept-other-source", chooser.entry("brickwall"));
    const auto accepted = ConvTest::state(fixture.effect);
    REQUIRE_FALSE(equal(vertices(fixture.mesh()), copiedVertices));
    REQUIRE_FALSE(equal(PresetJson::property(accepted, "graphicFiltered"), expectedImpulse));
    REQUIRE_FALSE(equal(PresetJson::property(accepted, "audioFiltered"), expectedAudio));
    chooser.selector->prepareForPopup();
    auto* durable = &fixture.mesh();
    chooser.observer.operation = "paste";
    chooser.selector->itemWasSelected(MeshSelector<Mesh>::MeshPaste);
    chooser.record("paste");
    REQUIRE(&fixture.mesh() == durable);
    REQUIRE(equal(vertices(fixture.mesh()), copiedVertices));

    const auto rasterizePending = [&] {
        const auto pending = ConvTest::pendingState(fixture.effect, durable, durable);
        const auto actions = PresetJson::property(pending, "actions");
        REQUIRE(actions.getArray() != nullptr);
        for (const auto& action : *actions.getArray()) {
            const auto* values = action.getArray();
            REQUIRE(values != nullptr);
            if (int(values->getReference(0)) == IrModeller::rasterize) {
                return bool(values->getReference(1));
            }
        }
        FAIL("IR rasterize action was not observed");
        return false;
    };
    const auto pastedGraphic = fixture.effect.graphicProduct();
    REQUIRE(pastedGraphic != nullptr);
    const bool graphicRestored = equal(floatBytes(pastedGraphic->impulse()), expectedImpulse);
    const bool magnitudesRestored = equal(floatBytes(pastedGraphic->magnitudes()), expectedMagnitudes);
    const bool audioQueued = rasterizePending();
    CHECK(graphicRestored);
    CHECK(magnitudesRestored);
    CHECK(audioQueued);
    const auto beforeAudio = ConvTest::state(fixture.effect);
    CHECK(equal(PresetJson::property(beforeAudio, "audioFiltered"), PresetJson::property(accepted, "audioFiltered")));
    chooser.record("paste-graphic128-before-audio", fixture.graphicOutput());
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    chooser.record("paste-ui");
    chooser.record("paste-audio128", fixture.drainAudio());
    const auto afterAudio = ConvTest::state(fixture.effect);
    const bool audioRestored = equal(PresetJson::property(afterAudio, "audioFiltered"), expectedAudio);
    CHECK(audioRestored);
    CHECK_FALSE(rasterizePending());

    auto result = PresetJson::object();
    result->setProperty("schema", "IrChooserPasteSourceContract.v1");
    result->setProperty("phases", chooser.phases);
    result->setProperty("sourceCallbacks", chooser.observer.calls);
    result->setProperty("expectedImpulse", expectedImpulse);
    result->setProperty("expectedMagnitudes", expectedMagnitudes);
    result->setProperty("expectedAudio", expectedAudio);
    result->setProperty("contract", juce::Array<juce::var> { graphicRestored, magnitudesRestored, audioQueued, audioRestored });
    receipt("ir-chooser-paste-source.json", PresetJson::toVar(result));
}
