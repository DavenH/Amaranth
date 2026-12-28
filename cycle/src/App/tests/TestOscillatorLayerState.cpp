#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <future>
#include <limits>
#include <memory>
#include <new>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>

#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/Presentation/OscillatorLayerParameterPresentation.h"
#include "../CycleLayerGroups.h"
#include "../CycleMeshLibraryConfig.h"
#include "../../Util/CycleEnums.h"

namespace LayerAllocationProbe {
    thread_local bool enabled = false;
    thread_local size_t allocations = 0;
}

// The sole ordinary C++ allocation probe for both legacy and isolated layer tests.
void* operator new(std::size_t size) {
    if (LayerAllocationProbe::enabled) {
        ++LayerAllocationProbe::allocations;
    }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

namespace {
    using namespace std::chrono_literals;
    constexpr int timeGroup = LayerGroups::GroupTime;
    constexpr int magnGroup = LayerGroups::GroupSpect;
    constexpr int phaseGroup = LayerGroups::GroupPhase;

    class HeadlessRepo : public SingletonRepo {
    public:
        HeadlessRepo() {
            dummyStream = std::make_unique<juce::MemoryOutputStream>();
        }
    };

    struct MeshWork {
        int copies {};
        int reads {};
        mutable int writes {};
    };

    struct ObservedMesh : Mesh {
        explicit ObservedMesh(MeshWork& work) : work(work) {}
        ~ObservedMesh() override { destroy(); }
        void deepCopy(const Mesh* source) override {
            ++work.copies;
            Mesh::deepCopy(source);
        }
        bool readJSON(const var& source) override {
            ++work.reads;
            return Mesh::readJSON(source);
        }
        var writeJSON() const override {
            ++work.writes;
            return Mesh::writeJSON();
        }
        MeshWork& work;
    };

    void setCubeCount(Mesh& mesh, int count) {
        mesh.destroy();
        for (int index = 0; index < count; ++index) {
            mesh.addCube(new VertCube(&mesh));
        }
    }

    struct Fixture {
        Fixture() : watcher(&repo), library(&repo) {
            repo.addExternal(&watcher);
            repo.addExternal(&library);
            for (int group = 0; group <= phaseGroup; ++group) {
                library.addGroup(MeshLibrary::TypeMesh);
                library.addLayer(group);
                observe(group, 0);
            }
            state = std::make_unique<OscillatorLayerState>(&repo, audio);
        }

        void observe(int group, int index) {
            auto& layer = library.getLayer(group, index);
            layer.mesh->destroy();
            delete layer.mesh;
            layer.mesh = new ObservedMesh(meshWork);
        }

        void add(int group, int cubes = 0) {
            library.addLayer(group);
            const int index = library.getLayerGroup(group).size() - 1;
            observe(group, index);
            setCubeCount(*library.getMesh(group, index), cubes);
        }

        HeadlessRepo repo;
        EditWatcher watcher;
        MeshWork meshWork;
        MeshLibrary library;
        CriticalSection audio;
        std::unique_ptr<OscillatorLayerState> state;
    };

    void requireAvailability(OscillatorLayerState& state, bool time, bool magnitude, bool phase) {
        const auto result = state.availability();
        CHECK(result.time == time);
        CHECK(result.magnitude == magnitude);
        CHECK(result.phase == phase);
    }
}

#if defined(CYCLE_LAYER_HEADLESS)
TEST_CASE("Isolated layer lifecycle never creates a JUCE message manager",
          "[oscillator-layer][headless][isolation]") {
    REQUIRE(MessageManager::getInstanceWithoutCreating() == nullptr);
    {
        Fixture fixture;
        fixture.state->setActive(timeGroup, 0, false);
        fixture.state->availability();
        fixture.library.addLayer(timeGroup);
        fixture.library.removeLayerKeepingOne(timeGroup, 1);
    }
    REQUIRE(MessageManager::getInstanceWithoutCreating() == nullptr);
}
#endif

TEST_CASE("Layer owner preserves the full original eligibility matrix without components",
          "[oscillator-layer][headless][matrix]") {
    Fixture fixture;
    for (int geometry = 0; geometry < 27; ++geometry) {
        const int timeCubes = geometry % 3;
        const int magnCubes = geometry / 3 % 3;
        const int phaseCubes = geometry / 9;
        setCubeCount(*fixture.library.getMesh(timeGroup, 0), timeCubes);
        setCubeCount(*fixture.library.getMesh(magnGroup, 0), magnCubes);
        setCubeCount(*fixture.library.getMesh(phaseGroup, 0), phaseCubes);
        for (int enabled = 0; enabled < 8; ++enabled) {
            const bool time = (enabled & 1) != 0 && timeCubes > 1;
            const bool magn = (enabled & 2) != 0 && magnCubes > 1;
            const bool phase = (enabled & 4) != 0 && phaseCubes > 1;
            fixture.state->setActive(timeGroup, 0, (enabled & 1) != 0);
            fixture.state->setActive(magnGroup, 0, (enabled & 2) != 0);
            fixture.state->setActive(phaseGroup, 0, (enabled & 4) != 0);
            for (int mode : { -1, 0, 1, 7 }) {
                fixture.state->setMode(magnGroup, 0, mode);
                requireAvailability(*fixture.state, time, magn && (time || mode == 0), phase);
                CHECK(fixture.state->activeCount(timeGroup) == int(time));
                CHECK(fixture.state->activeCount(magnGroup) == int(magn));
                CHECK(fixture.state->activeCount(phaseGroup) == int(phase));
            }
        }
    }
}

TEST_CASE("Layer eligibility follows durable layers rather than current selection or preview",
          "[oscillator-layer][headless][preview][lifecycle]") {
    Fixture fixture;
    setCubeCount(*fixture.library.getMesh(timeGroup, 0), 2);
    ObservedMesh emptyPreview(fixture.meshWork);
    fixture.library.beginPreviewMesh(timeGroup, &emptyPreview);
    CHECK(fixture.library.getEffectiveMesh(timeGroup) == &emptyPreview);
    requireAvailability(*fixture.state, true, false, false);
    fixture.library.endPreviewMesh(timeGroup);
    fixture.add(timeGroup);
    fixture.library.setCurrentIndex(timeGroup, 1);
    requireAvailability(*fixture.state, true, false, false);
    fixture.library.moveLayer(timeGroup, 0, 1);
    CHECK(fixture.library.getCurrentMesh(timeGroup)->getNumCubes() == 2);
    CHECK_FALSE(fixture.library.removeLayerKeepingOne(timeGroup, 1));
    CHECK(fixture.library.getCurrentIndex(timeGroup) == 0);
    CHECK(fixture.state->layerCount(timeGroup) == 1);
    requireAvailability(*fixture.state, false, false, false);
    setCubeCount(*fixture.library.getMesh(timeGroup, 0), 2);
    fixture.state->setActive(timeGroup, 0, false);
    REQUIRE(fixture.library.removeLayerKeepingOne(timeGroup, 0));
    CHECK(fixture.library.getProps(timeGroup, 0)->active);
    CHECK(fixture.library.getProps(timeGroup, 0)->mode == 0);
    CHECK(fixture.library.getMesh(timeGroup, 0)->getNumCubes() == 0);
    requireAvailability(*fixture.state, false, false, false);
    auto* oldMesh = fixture.library.getCurrentMesh(timeGroup);
    auto* replacement = new ObservedMesh(fixture.meshWork);
    setCubeCount(*replacement, 2);
    fixture.library.setCurrentMesh(timeGroup, replacement);
    oldMesh->destroy();
    delete oldMesh;
    requireAvailability(*fixture.state, true, false, false);
}

TEST_CASE("Layer owner identity survives existing XML JSON replacement and missing defaults",
          "[oscillator-layer][headless][preset]") {
    Fixture fixture;
    auto* identity = fixture.state.get();
    setCubeCount(*fixture.library.getMesh(timeGroup, 0), 2);
    setCubeCount(*fixture.library.getMesh(magnGroup, 0), 2);
    fixture.state->setMode(magnGroup, 0, 1);
    const auto json = fixture.library.writeJSON();
    XmlElement xml("Preset");
    fixture.library.writeXML(&xml);
    fixture.state->setActive(timeGroup, 0, false);
    requireAvailability(*fixture.state, false, false, false);
    REQUIRE(fixture.library.readJSON(json));
    requireAvailability(*fixture.state, true, true, false);
    CHECK(fixture.state.get() == identity);
    fixture.state->setActive(magnGroup, 0, false);
    REQUIRE(fixture.library.readXML(&xml));
    requireAvailability(*fixture.state, true, true, false);
    CHECK(fixture.library.getProps(magnGroup, 0)->mode == 1);
    CHECK(JSON::toString(fixture.library.writeJSON()) == JSON::toString(json));
    const auto groups = PresetJson::property(json, "groups");
    const auto layers = PresetJson::property((*groups.getArray())[magnGroup], "layers");
    (*layers.getArray())[0].getDynamicObject()->removeProperty("properties");
    REQUIRE(fixture.library.readJSON(json));
    CHECK(fixture.library.getProps(magnGroup, 0)->active);
    CHECK(fixture.library.getProps(magnGroup, 0)->mode == 0);
    CHECK(fixture.library.getProps(magnGroup, 0)->range == 0.5f);
    CHECK(fixture.library.getProps(magnGroup, 0)->pan.getTargetValue() == 0.5f);
    const auto beforeRejectedRoot = fixture.library.writeJSON();
    CHECK_FALSE(fixture.library.readJSON(var()));
    CHECK(JSON::toString(fixture.library.writeJSON()) == JSON::toString(beforeRejectedRoot));
    layers.getArray()->clear();
    REQUIRE(fixture.library.readJSON(json));
    CHECK(fixture.state->layerCount(magnGroup) == 0);
    CHECK_FALSE(fixture.state->availability().magnitude);
}

TEST_CASE("Layer queries take only the library gate and commands take audio before library",
          "[oscillator-layer][headless][locking]") {
    Fixture fixture;
    std::future<OscillatorLayerState::Availability> query;
    std::future_status queryStatus;
    {
        const ScopedLock audio(fixture.audio);
        query = std::async(std::launch::async, [&] { return fixture.state->availability(); });
        queryStatus = query.wait_for(2s);
    }
    query.get();
    REQUIRE(queryStatus == std::future_status::ready);

    std::future<bool> command;
    bool audioHeldBeforeModel = false;
    {
        const ScopedLock model(fixture.library.getLock());
        command = std::async(std::launch::async, [&] { return fixture.state->setActive(timeGroup, 0, false); });
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (std::chrono::steady_clock::now() < deadline) {
            if (!fixture.audio.tryEnter()) {
                audioHeldBeforeModel = true;
                break;
            }
            fixture.audio.exit();
            std::this_thread::yield();
        }
        CHECK(fixture.library.getProps(timeGroup, 0)->active);
    }
    CHECK(command.get());
    CHECK(audioHeldBeforeModel);
    CHECK_FALSE(fixture.library.getProps(timeGroup, 0)->active);
    CHECK_FALSE(fixture.state->setActive(timeGroup, 99, true));
    CHECK_FALSE(fixture.state->setActive(LayerGroups::GroupVolume, 0, true));
    CHECK_FALSE(fixture.state->setMode(timeGroup, 0, 1));
}

TEST_CASE("Layer callbacks release the model gate before acquiring the audio gate",
          "[oscillator-layer][headless][locking][notifications]") {
    Fixture fixture;
    struct AudioListener : MeshLibrary::Listener {
        explicit AudioListener(CriticalSection& gate) : gate(gate) {}
        void layerAdded(int group, int index) override {
            entered.set_value();
            const ScopedLock audio(gate);
            addedGroup = group;
            addedIndex = index;
        }
        CriticalSection& gate;
        std::promise<void> entered;
        int addedGroup = -1;
        int addedIndex = -1;
    } listener(fixture.audio);
    auto subscription = fixture.library.subscribe(listener);
    std::future<void> writer;
    std::future<OscillatorLayerState::Availability> reader;
    std::future_status queryStatus;
    {
        const ScopedLock audio(fixture.audio);
        writer = std::async(std::launch::async, [&] { fixture.library.addLayer(timeGroup); });
        REQUIRE(listener.entered.get_future().wait_for(2s) == std::future_status::ready);
        reader = std::async(std::launch::async, [&] { return fixture.state->availability(); });
        queryStatus = reader.wait_for(2s);
    }
    writer.get();
    reader.get();
    CHECK(queryStatus == std::future_status::ready);
    CHECK(listener.addedGroup == timeGroup);
    CHECK(listener.addedIndex == 1);
}

TEST_CASE("Structural notifications retain ordering arguments and sole-layer silence outside the gate",
          "[oscillator-layer][headless][notifications]") {
    Fixture fixture;
    struct Listener : MeshLibrary::Listener {
        explicit Listener(MeshLibrary& library) : library(library) {}
        ~Listener() override { join(); }
        void checkUnlocked() {
            auto completed = std::make_shared<std::promise<void>>();
            auto ready = completed->get_future();
            probes.emplace_back([this, completed] {
                const ScopedLock lock(library.getLock());
                completed->set_value();
            });
            unlocked &= ready.wait_for(2s) == std::future_status::ready;
        }
        void layerAdded(int group, int index) override {
            events.push_back({ 0, group, index });
            checkUnlocked();
        }
        void effectiveMeshChanged(int group, Mesh* mesh) override {
            events.push_back({ 1, group, library.getCurrentIndex(group) });
            effective = mesh;
            checkUnlocked();
        }
        void layerChanged(int group, int index) override {
            events.push_back({ 2, group, index });
            checkUnlocked();
        }
        void layerRemoved(int group, int index) override {
            events.push_back({ 3, group, index });
            remaining = library.getLayerGroup(group).size();
            current = library.getCurrentIndex(group);
            checkUnlocked();
        }
        void join() {
            for (auto& probe : probes) {
                if (probe.joinable()) {
                    probe.join();
                }
            }
        }
        MeshLibrary& library;
        std::vector<std::array<int, 3>> events;
        std::vector<std::thread> probes;
        Mesh* effective {};
        int remaining = -1;
        int current = -1;
        bool unlocked = true;
    } listener(fixture.library);
    auto subscription = fixture.library.subscribe(listener);
    fixture.library.addLayer(timeGroup);
    listener.join();
    REQUIRE(listener.events == std::vector<std::array<int, 3>> { { 0, timeGroup, 1 }, { 1, timeGroup, 0 } });
    CHECK(listener.effective == fixture.library.getMesh(timeGroup, 0));
    fixture.library.setCurrentIndex(timeGroup, 1);
    listener.join();
    fixture.library.moveLayer(timeGroup, 0, 1);
    listener.join();
    CHECK(listener.events.back() == std::array<int, 3> { 2, timeGroup, 1 });
    CHECK_FALSE(fixture.library.removeLayerKeepingOne(timeGroup, 1));
    listener.join();
    CHECK(listener.events.back() == std::array<int, 3> { 3, timeGroup, 1 });
    CHECK(listener.remaining == 1);
    CHECK(listener.current == 0);
    const auto eventCount = listener.events.size();
    CHECK(fixture.library.removeLayerKeepingOne(timeGroup, 0));
    CHECK(listener.events.size() == eventCount);
    CHECK(listener.unlocked);
}

TEST_CASE("Eligibility scans stop at the first eligible layer and examine all nonmatches",
          "[oscillator-layer][headless][complexity]") {
    for (int count : { 1, 32 }) {
        Fixture fixture;
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            for (int index = 1; index < count; ++index) {
                fixture.add(group);
            }
            setCubeCount(*fixture.library.getMesh(group, count - 1), 2);
        }
        OscillatorLayerState::ScanWork work;
        const auto result = fixture.state->availability(&work);
        CHECK(result.time);
        CHECK(result.magnitude);
        CHECK(result.phase);
        CHECK(work.timeVisits == count);
        CHECK(work.magnitudeVisits == count);
        CHECK(work.phaseVisits == count);
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            setCubeCount(*fixture.library.getMesh(group, 0), 2);
        }
        fixture.state->availability(&work);
        CHECK(work.timeVisits == 1);
        CHECK(work.magnitudeVisits == 1);
        CHECK(work.phaseVisits == 1);
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            fixture.state->setActive(group, 0, false);
            fixture.state->setActive(group, count - 1, false);
        }
        const auto none = fixture.state->availability(&work);
        CHECK_FALSE(none.time);
        CHECK_FALSE(none.magnitude);
        CHECK_FALSE(none.phase);
        CHECK(work.timeVisits == count);
        CHECK(work.magnitudeVisits == count);
        CHECK(work.phaseVisits == count);
    }
}

TEST_CASE("Layer work depends on queried layers not unrelated resources mesh vertices or serialization",
          "[oscillator-layer][headless][complexity]") {
    for (int unrelated : { 0, 128 }) {
        Fixture fixture;
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            fixture.add(group, 2);
            fixture.state->setActive(group, 0, false);
        }
        for (int index = 0; index < unrelated; ++index) {
            fixture.add(LayerGroups::GroupGuideCurve, 2);
            fixture.library.getMesh(timeGroup, 1)->addVertex(new Vertex());
        }
        fixture.meshWork = {};
        Mesh::resetJsonReadCount();
        OscillatorLayerState::ScanWork work;
        int visits = 0;
        LayerAllocationProbe::allocations = 0;
        LayerAllocationProbe::enabled = true;
        const auto available = fixture.state->availability(&work);
        const auto count = fixture.state->activeCount(timeGroup, &visits);
        const auto size = fixture.state->layerCount(timeGroup);
        const bool first = fixture.state->setActive(timeGroup, 1, false);
        const bool second = fixture.state->setActive(timeGroup, 1, true);
        const bool mode = fixture.state->setMode(magnGroup, 1, 1);
        LayerAllocationProbe::enabled = false;
        CHECK(LayerAllocationProbe::allocations == 0);
        CHECK(available.time);
        CHECK(available.magnitude);
        CHECK(available.phase);
        CHECK(work.timeVisits == 2);
        CHECK(work.magnitudeVisits == 2);
        CHECK(work.phaseVisits == 2);
        CHECK(count == 1);
        CHECK(visits == 2);
        CHECK(size == 2);
        CHECK(first);
        CHECK(second);
        CHECK(mode);
        CHECK(fixture.meshWork.copies == 0);
        CHECK(fixture.meshWork.reads == 0);
        CHECK(fixture.meshWork.writes == 0);
        CHECK(Mesh::getJsonReadCount() == 0);
        fixture.state->setActive(timeGroup, 0, true);
        fixture.state->availability(&work);
        CHECK(work.timeVisits == 2); // The first layer has no cross-section.
        setCubeCount(*fixture.library.getMesh(timeGroup, 0), 2);
        fixture.state->availability(&work);
        CHECK(work.timeVisits == 1);
        fixture.state->setActive(timeGroup, 0, false);
        fixture.state->setActive(timeGroup, 1, false);
        const auto noTime = fixture.state->availability(&work);
        CHECK_FALSE(noTime.time);
        CHECK_FALSE(noTime.magnitude);
        CHECK(work.timeVisits == 2);
        CHECK(work.magnitudeVisits == 2);
    }
}

TEST_CASE("Source control targets reject stale selected slots replacement and document generations",
          "[oscillator-layer][headless][source-controls][targets]") {
    for (int group : { timeGroup, magnGroup, phaseGroup }) {
        DYNAMIC_SECTION("group=" << group) {
            Fixture fixture;
            const auto initial = fixture.state->snapshot(group);
            REQUIRE(initial.valid());
            REQUIRE(initial.modeApplicable == (group == magnGroup));
            fixture.add(group, 2);
            fixture.library.setCurrentIndex(group, 1);
            REQUIRE_FALSE(fixture.state->setActive(initial.target, !initial.active));
            REQUIRE(fixture.library.getProps(group, 0)->active == initial.active);

            const auto selected = fixture.state->snapshot(group);
            fixture.library.moveLayer(group, 0, 1);
            REQUIRE_FALSE(fixture.state->setActive(selected.target, !selected.active));
            const auto moved = fixture.state->snapshot(group);
            REQUIRE(moved.target.slot != selected.target.slot);

            auto* oldMesh = fixture.library.getCurrentMesh(group);
            auto* replacement = new ObservedMesh(fixture.meshWork);
            fixture.library.setCurrentMesh(group, replacement);
            oldMesh->destroy();
            delete oldMesh;
            REQUIRE_FALSE(fixture.state->setActive(moved.target, !moved.active));
            const auto replaced = fixture.state->snapshot(group);
            REQUIRE(replaced.target.slot != moved.target.slot);
            REQUIRE(fixture.state->setActive(replaced.target, !replaced.active));
            REQUIRE(fixture.state->snapshot(group).active == !replaced.active);

            const auto json = fixture.library.writeJSON();
            REQUIRE(fixture.library.readJSON(json));
            const auto loaded = fixture.state->snapshot(group);
            REQUIRE(loaded.target.generation != replaced.target.generation);
            auto staleGeneration = loaded.target;
            staleGeneration.generation = replaced.target.generation;
            REQUIRE_FALSE(fixture.state->setActive(staleGeneration, replaced.active));
            REQUIRE_FALSE(fixture.state->setMode(staleGeneration, 1));
            REQUIRE(fixture.state->snapshot(group).active == loaded.active);
        }
    }
    Fixture fixture;
    REQUIRE_FALSE(fixture.state->snapshot(LayerGroups::GroupVolume).valid());
    REQUIRE_FALSE(fixture.state->snapshot(-1).valid());
    REQUIRE_FALSE(fixture.state->setActive(OscillatorLayerState::Target {}, false));
}

TEST_CASE("Native source modes apply only to the selected magnitude slot and preserve legacy integer commands",
          "[oscillator-layer][headless][source-controls][mode]") {
    Fixture fixture;
    const auto time = fixture.state->snapshot(timeGroup);
    const auto phase = fixture.state->snapshot(phaseGroup);
    const auto magnitude = fixture.state->snapshot(magnGroup);
    REQUIRE_FALSE(fixture.state->setMode(time.target, 1));
    REQUIRE_FALSE(fixture.state->setMode(phase.target, 1));
    REQUIRE_FALSE(fixture.state->setMode(magnitude.target, 2));
    REQUIRE(fixture.state->setMode(magnitude.target, 1));
    REQUIRE_FALSE(fixture.state->setMode(magnitude.target, 1));
    REQUIRE(fixture.state->snapshot(magnGroup).mode == 1);
    REQUIRE(fixture.state->snapshot(magnGroup).active == magnitude.active);
    REQUIRE(fixture.state->snapshot(phaseGroup).mode == phase.mode);
    REQUIRE(fixture.state->setMode(phaseGroup, phase.target.layer, 1));
    REQUIRE(fixture.state->snapshot(phaseGroup).mode == 1);

    fixture.add(magnGroup);
    fixture.library.setCurrentIndex(magnGroup, 1);
    REQUIRE_FALSE(fixture.state->setMode(magnitude.target, 0));
    REQUIRE(fixture.library.getProps(magnGroup, 0)->mode == 1);
    REQUIRE(fixture.state->snapshot(magnGroup).mode == 0);
}

TEST_CASE("Source control capture and commit touch one property without allocation or unrelated mesh work",
          "[oscillator-layer][headless][source-controls][complexity]") {
    for (int unrelated : { 0, 128 }) {
        Fixture fixture;
        fixture.add(timeGroup, 2);
        fixture.add(magnGroup, 2);
        fixture.library.setCurrentIndex(timeGroup, 1);
        fixture.library.setCurrentIndex(magnGroup, 1);
        for (int index = 0; index < unrelated; ++index) {
            fixture.add(LayerGroups::GroupGuideCurve, 2);
            fixture.library.getMesh(timeGroup, 0)->addVertex(new Vertex());
        }
        const auto otherTime = fixture.library.getProps(timeGroup, 0)->active;
        const auto otherMode = fixture.library.getProps(magnGroup, 0)->mode;
        const auto pan = fixture.library.getProps(timeGroup, 1)->pan.getTargetValue();
        const auto scratch = fixture.library.getProps(timeGroup, 1)->scratchChan;
        fixture.meshWork = {};
        Mesh::resetJsonReadCount();
        LayerAllocationProbe::allocations = 0;
        LayerAllocationProbe::enabled = true;
        const auto time = fixture.state->snapshot(timeGroup);
        const auto magnitude = fixture.state->snapshot(magnGroup);
        const bool disabled = fixture.state->setActive(time.target, false);
        const bool enabled = fixture.state->setActive(time.target, true);
        const bool filtering = fixture.state->setMode(magnitude.target, 1);
        LayerAllocationProbe::enabled = false;
        REQUIRE(disabled);
        REQUIRE(enabled);
        REQUIRE(filtering);
        REQUIRE(LayerAllocationProbe::allocations == 0);
        REQUIRE(fixture.meshWork.copies == 0);
        REQUIRE(fixture.meshWork.reads == 0);
        REQUIRE(fixture.meshWork.writes == 0);
        REQUIRE(Mesh::getJsonReadCount() == 0);
        REQUIRE(fixture.library.getProps(timeGroup, 0)->active == otherTime);
        REQUIRE(fixture.library.getProps(magnGroup, 0)->mode == otherMode);
        REQUIRE(fixture.library.getProps(timeGroup, 1)->pan.getTargetValue() == pan);
        REQUIRE(fixture.library.getProps(timeGroup, 1)->scratchChan == scratch);
        REQUIRE(fixture.state->snapshot(timeGroup).target.slot == time.target.slot);
        REQUIRE(fixture.state->snapshot(magnGroup).target.slot == magnitude.target.slot);
    }
}

TEST_CASE("Source active refresh gates retain C1 global enablement and spectral mode refresh policy",
          "[oscillator-layer][headless][source-controls][refresh]") {
    // Settings outlives the borrowing repository's destructor-side property flush.
    std::unique_ptr<Settings> settings;
    Fixture fixture;
    settings = std::make_unique<Settings>(&fixture.repo);
    fixture.repo.addExternal(settings.get());
    using Edit = OscillatorLayerState::Edit;
    for (int mask = 0; mask < 8; ++mask) {
        settings->getGlobalSetting(AppSettings::TimeEnabled) = mask & 1;
        settings->getGlobalSetting(AppSettings::FilterEnabled) = mask & 2;
        settings->getGlobalSetting(AppSettings::PhaseEnabled) = mask & 4;
        REQUIRE(fixture.state->shouldRefreshGraphics(timeGroup, Edit::Active) == ((mask & 1) != 0));
        REQUIRE(fixture.state->shouldRefreshGraphics(magnGroup, Edit::Active) == ((mask & 2) != 0));
        REQUIRE(fixture.state->shouldRefreshGraphics(phaseGroup, Edit::Active) == ((mask & 4) != 0));
        REQUIRE(fixture.state->shouldRefreshGraphics(magnGroup, Edit::Mode));
        REQUIRE(fixture.state->shouldRefreshGraphics(phaseGroup, Edit::Mode));
        REQUIRE_FALSE(fixture.state->shouldRefreshGraphics(timeGroup, Edit::Mode));
        REQUIRE_FALSE(fixture.state->shouldRefreshGraphics(LayerGroups::GroupVolume, Edit::Active));
    }
}

TEST_CASE("Scratch choices include explicit null and inactive channels independently of selected Scratch layer",
          "[oscillator-layer][headless][scratch-controls][choices]") {
    Fixture fixture;
    fixture.library.getCurrentProps(timeGroup)->scratchChan = CommonEnums::Null;
    CycleMeshLibraryConfig::configure(fixture.library);
    fixture.add(LayerGroups::GroupScratch);
    fixture.library.getProps(LayerGroups::GroupScratch, 1)->active = false;
    const auto choices = fixture.state->scratchChoices();
    REQUIRE(choices.size() == 3);
    REQUIRE(choices[0].target.channel == CommonEnums::Null);
    REQUIRE(choices[0].target.slot == 0);
    REQUIRE(choices[0].target.generation == fixture.library.getLoadGeneration());
    REQUIRE(choices[1].target.channel == 0);
    REQUIRE(choices[1].active);
    REQUIRE(choices[2].target.channel == 1);
    REQUIRE_FALSE(choices[2].active);
    fixture.library.setCurrentIndex(LayerGroups::GroupScratch, 1);
    const auto source = fixture.state->snapshot(timeGroup);
    const auto assigned = fixture.state->setScratch(source.target, choices[1].target);
    REQUIRE(assigned.changed);
    REQUIRE(assigned.channel == 0);
    REQUIRE(assigned.sourceGroup == timeGroup);
    REQUIRE(assigned.speedApplicable);
    REQUIRE(fixture.state->snapshot(timeGroup).scratchChannel == 0);
    REQUIRE(fixture.state->snapshot(timeGroup).speedApplicable);
    REQUIRE(fixture.library.getCurrentIndex(LayerGroups::GroupScratch) == 1);
    REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupScratch).sources[0].contains(timeGroup));
    REQUIRE_FALSE(fixture.state->setScratch(source.target, choices[1].target));
    REQUIRE(fixture.state->setScratch(source.target, choices[2].target));
    REQUIRE_FALSE(fixture.state->snapshot(timeGroup).speedApplicable);
    REQUIRE(fixture.state->setScratch(source.target, choices[0].target));
    REQUIRE(fixture.state->snapshot(timeGroup).scratchChannel == CommonEnums::Null);
    REQUIRE_FALSE(fixture.state->snapshot(timeGroup).speedApplicable);
}

TEST_CASE("Scratch source and destination targets reject stale menus without mutating routing",
          "[oscillator-layer][headless][scratch-controls][targets]") {
    Fixture fixture;
    fixture.library.getCurrentProps(magnGroup)->scratchChan = CommonEnums::Null;
    CycleMeshLibraryConfig::configure(fixture.library);
    const auto source = fixture.state->snapshot(magnGroup);
    const auto destination = fixture.state->scratchTarget(0);
    auto forged = destination;
    ++forged.slot;
    REQUIRE_FALSE(fixture.state->setScratch(source.target, forged));
    forged = fixture.state->scratchTarget(CommonEnums::Null);
    forged.slot = 1;
    REQUIRE_FALSE(fixture.state->setScratch(source.target, forged));
    REQUIRE_FALSE(fixture.state->setScratch(source.target, OscillatorLayerState::ScratchTarget {}));
    REQUIRE(fixture.state->scratchTarget(-2).channel == -2);
    REQUIRE(fixture.state->scratchTarget(99).channel == -2);

    fixture.add(magnGroup);
    fixture.library.getProps(magnGroup, 1)->scratchChan = CommonEnums::Null;
    fixture.library.setCurrentIndex(magnGroup, 1);
    REQUIRE_FALSE(fixture.state->setScratch(source.target, destination));
    const auto currentSource = fixture.state->snapshot(magnGroup);
    REQUIRE(fixture.library.removeLayerKeepingOne(LayerGroups::GroupScratch, 0));
    REQUIRE_FALSE(fixture.state->setScratch(currentSource.target, destination));
    REQUIRE(fixture.state->snapshot(magnGroup).scratchChannel == CommonEnums::Null);

    const auto newDestination = fixture.state->scratchTarget(0);
    REQUIRE(fixture.state->setScratch(currentSource.target, newDestination));
    const auto oldNull = fixture.state->scratchTarget(CommonEnums::Null);
    const auto json = fixture.library.writeJSON();
    REQUIRE(fixture.library.readJSON(json));
    const auto loadedSource = fixture.state->snapshot(magnGroup);
    REQUIRE_FALSE(fixture.state->setScratch(loadedSource.target, newDestination));
    REQUIRE_FALSE(fixture.state->setScratch(loadedSource.target, oldNull));
    if (loadedSource.scratchChannel == CommonEnums::Null) {
        REQUIRE(fixture.state->setScratch(loadedSource.target, fixture.state->scratchTarget(0)));
    }
    REQUIRE(fixture.state->setScratch(loadedSource.target, fixture.state->scratchTarget(CommonEnums::Null)));
}

TEST_CASE("Scratch routing publishes once after both mutation gates and preserves other source properties",
          "[oscillator-layer][headless][scratch-controls][publication][complexity]") {
    for (int unrelated : { 0, 128 }) {
        Fixture fixture;
        for (int sourceGroup : { timeGroup, magnGroup, phaseGroup }) {
            fixture.library.getCurrentProps(sourceGroup)->scratchChan = CommonEnums::Null;
        }
        CycleMeshLibraryConfig::configure(fixture.library);
        for (int index = 0; index < unrelated; ++index) {
            fixture.add(LayerGroups::GroupGuideCurve, 2);
            fixture.library.getMesh(timeGroup, 0)->addVertex(new Vertex());
        }
        int accepted = 0;
        struct Listener final : MeshLibrary::Listener {
            Listener(Fixture& fixture, int& accepted) : fixture(fixture), accepted(accepted) {}
            void layerChanged(int changedGroup, int index, MeshLibrary::ChangeCause cause, int sourceGroup) override {
                ++calls;
                REQUIRE(changedGroup == LayerGroups::GroupScratch);
                REQUIRE(index == 0);
                REQUIRE(cause == MeshLibrary::ChangeCause::ScratchRoute);
                REQUIRE(sourceGroup == phaseGroup);
                REQUIRE(accepted == 1);
                REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupScratch).sources[0].contains(phaseGroup));
                auto unlocked = std::async(std::launch::async, [this] {
                    const bool audio = fixture.audio.tryEnter();
                    const bool model = fixture.library.getLock().tryEnter();
                    if (model) {
                        fixture.library.getLock().exit();
                    }
                    if (audio) {
                        fixture.audio.exit();
                    }
                    return audio && model;
                });
                REQUIRE(unlocked.get());
            }
            Fixture& fixture;
            int& accepted;
            int calls {};
        } listener(fixture, accepted);
        auto subscription = fixture.library.subscribe(listener);
        const auto source = fixture.state->snapshot(phaseGroup);
        const auto destination = fixture.state->scratchTarget(0);
        const auto pan = fixture.library.getCurrentProps(phaseGroup)->pan.getTargetValue();
        const auto range = fixture.library.getCurrentProps(phaseGroup)->range;
        fixture.meshWork = {};
        Mesh::resetJsonReadCount();
        REQUIRE(fixture.state->setScratch(source.target, destination, [&accepted] { ++accepted; }));
        REQUIRE(listener.calls == 1);
        REQUIRE_FALSE(fixture.state->setScratch(source.target, destination, [&accepted] { ++accepted; }));
        REQUIRE(listener.calls == 1);
        REQUIRE(accepted == 1);
        const auto after = fixture.state->snapshot(phaseGroup);
        REQUIRE(after.active == source.active);
        REQUIRE(after.mode == source.mode);
        REQUIRE(after.target.slot == source.target.slot);
        REQUIRE(fixture.library.getCurrentProps(phaseGroup)->pan.getTargetValue() == pan);
        REQUIRE(fixture.library.getCurrentProps(phaseGroup)->range == range);
        REQUIRE(fixture.state->snapshot(timeGroup).scratchChannel == CommonEnums::Null);
        REQUIRE(fixture.state->snapshot(magnGroup).scratchChannel == CommonEnums::Null);
        REQUIRE(fixture.meshWork.copies == 0);
        REQUIRE(fixture.meshWork.reads == 0);
        REQUIRE(fixture.meshWork.writes == 0);
        REQUIRE(Mesh::getJsonReadCount() == 0);
        REQUIRE(fixture.state->shouldRefreshGraphics(timeGroup, OscillatorLayerState::Edit::Scratch));
        REQUIRE(fixture.state->shouldRefreshGraphics(magnGroup, OscillatorLayerState::Edit::Scratch));
        REQUIRE(fixture.state->shouldRefreshGraphics(phaseGroup, OscillatorLayerState::Edit::Scratch));
    }
}

TEST_CASE("Source scalar commands retain durable slots and original smoothing without copying unrelated models",
          "[oscillator-layer][headless][source-parameters][targets][complexity]") {
    using Parameter = OscillatorLayerState::Parameter;
    for (int group : { timeGroup, magnGroup, phaseGroup }) {
        for (int unrelated : { 0, 128 }) {
            Fixture fixture;
            for (int index = 0; index < unrelated; ++index) {
                fixture.add(LayerGroups::GroupGuideCurve, 2);
                fixture.library.getMesh(group, 0)->addVertex(new Vertex());
            }
            const auto selected = fixture.state->snapshot(group);
            REQUIRE(selected.pan == 0.5);
            REQUIRE(selected.range == 0.5);
            REQUIRE(selected.rangeApplicable == (group != timeGroup));
            fixture.add(group);
            fixture.library.setCurrentIndex(group, 1);
            REQUIRE_FALSE(fixture.state->isCurrentTarget(selected.target));
            auto* props = fixture.library.getProps(group, 0);
            props->pan.setSmoothingActivity(false);
            const auto active = props->active;
            const auto mode = props->mode;
            const auto scratch = props->scratchChan;
            fixture.meshWork = {};
            Mesh::resetJsonReadCount();
            LayerAllocationProbe::allocations = 0;
            LayerAllocationProbe::enabled = true;
            const auto changed = fixture.state->setParameter(selected.target, Parameter::Pan, 0.7);
            const auto value = fixture.state->parameterValue(selected.target, Parameter::Pan);
            const auto unchanged = fixture.state->setParameter(selected.target, Parameter::Pan, 0.7);
            LayerAllocationProbe::enabled = false;
            REQUIRE(changed.accepted);
            REQUIRE(changed.targetChanged);
            REQUIRE(value == static_cast<double>(0.7f));
            REQUIRE(unchanged.accepted);
            REQUIRE_FALSE(unchanged.targetChanged);
            REQUIRE(props->pan.getCurrentValue() == (group == timeGroup ? 0.7f : 0.5f));
            REQUIRE(fixture.library.getCurrentProps(group)->pan.getTargetValue() == 0.5f);
            REQUIRE(fixture.state->setParameter(selected.target, Parameter::Pan, selected.pan).accepted);
            REQUIRE(fixture.state->parameterValue(selected.target, Parameter::Pan) == selected.pan);
            const auto range = fixture.state->setParameter(selected.target, Parameter::Range, 0.9);
            REQUIRE(range.accepted == (group != timeGroup));
            REQUIRE(range.targetChanged == (group != timeGroup));
            REQUIRE(props->range == (group == timeGroup ? 0.5f : 0.9f));
            REQUIRE(props->active == active);
            REQUIRE(props->mode == mode);
            REQUIRE(props->scratchChan == scratch);
            REQUIRE(LayerAllocationProbe::allocations == 0);
            REQUIRE(fixture.meshWork.copies == 0);
            REQUIRE(fixture.meshWork.reads == 0);
            REQUIRE(fixture.meshWork.writes == 0);
            REQUIRE(Mesh::getJsonReadCount() == 0);
        }
    }
}

TEST_CASE("Source scalar commands reject replacement load and malformed values but preserve finite replay values",
          "[oscillator-layer][headless][source-parameters][stale]") {
    using Parameter = OscillatorLayerState::Parameter;
    Fixture fixture;
    const auto original = fixture.state->snapshot(magnGroup).target;
    REQUIRE_FALSE(fixture.state->setParameter(original, Parameter::Pan, std::numeric_limits<double>::infinity()).accepted);
    REQUIRE_FALSE(fixture.state->setParameter(original, Parameter::Pan, std::numeric_limits<double>::quiet_NaN()).accepted);
    REQUIRE_FALSE(fixture.state->setParameter(original, Parameter::Pan, std::numeric_limits<double>::max()).accepted);
    REQUIRE_FALSE(fixture.state->setParameter(original, static_cast<Parameter>(99), 0.2).accepted);
    REQUIRE_FALSE(fixture.state->parameterValue(original, static_cast<Parameter>(99)).has_value());
    REQUIRE(fixture.state->setParameter(original, Parameter::Range, 1.25).accepted);
    REQUIRE(fixture.state->parameterValue(original, Parameter::Range) == 1.25);
    fixture.add(magnGroup);
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(magnGroup, 0));
    REQUIRE(fixture.library.getLayerGroup(magnGroup).size() == 1);
    REQUIRE(fixture.state->snapshot(magnGroup).range == 0.5);
    REQUIRE_FALSE(fixture.state->parameterValue(original, Parameter::Range).has_value());
    REQUIRE_FALSE(fixture.state->setParameter(original, Parameter::Range, 0.2).accepted);
    const auto replacement = fixture.state->snapshot(magnGroup).target;
    const auto document = fixture.library.writeJSON();
    REQUIRE(fixture.library.readJSON(document));
    REQUIRE_FALSE(fixture.state->parameterValue(replacement, Parameter::Pan).has_value());
    REQUIRE_FALSE(fixture.state->setParameter(replacement, Parameter::Pan, 0.2).accepted);
    REQUIRE(fixture.state->snapshot(magnGroup).pan == 0.5);
}

TEST_CASE("Source parameter refresh gates follow captured layer activity and original stage thresholds",
          "[oscillator-layer][headless][source-parameters][refresh]") {
    std::unique_ptr<Settings> settings;
    Fixture fixture;
    settings = std::make_unique<Settings>(&fixture.repo);
    fixture.repo.addExternal(settings.get());
    settings->getGlobalSetting(AppSettings::TimeEnabled) = 0;
    settings->getGlobalSetting(AppSettings::FilterEnabled) = 0;
    settings->getGlobalSetting(AppSettings::PhaseEnabled) = 0;
    for (int group : { timeGroup, magnGroup, phaseGroup }) {
        const auto target = fixture.state->snapshot(group).target;
        fixture.add(group);
        fixture.library.setCurrentIndex(group, 1);
        fixture.library.getCurrentProps(group)->active = false;
        for (int stage : { ViewStages::PreProcessing, ViewStages::PostEnvelopes,
                           ViewStages::PostSpectrum, ViewStages::PostFX }) {
            settings->getGlobalSetting(AppSettings::ViewStage) = stage;
            REQUIRE(fixture.state->shouldRefreshParameterGraphics(target)
                    == (stage >= (group == timeGroup ? ViewStages::PostEnvelopes : ViewStages::PostSpectrum)));
            REQUIRE_FALSE(fixture.state->shouldRefreshParameterGraphics(fixture.state->snapshot(group).target));
        }
        fixture.library.getProps(group, 0)->active = false;
        REQUIRE_FALSE(fixture.state->shouldRefreshParameterGraphics(target));
    }
}

TEST_CASE("Source Range and Width presentation retains the original StringFunction expressions and units",
          "[oscillator-layer][headless][source-parameters][format]") {
    namespace Presentation = OscillatorLayerParameterPresentation;
    auto pan = Presentation::pan();
    REQUIRE(pan.label == "pan");
    REQUIRE(Presentation::interval == 0.025);
    REQUIRE(Presentation::defaultValue == 0.5);
    for (bool magnitude : { true, false }) {
        auto spec = Presentation::range(magnitude);
        auto original = magnitude
                ? StringFunction().mul(12.f).sub(-4.f).powRev(2.f).abs().log().mul(6.f / logf(2.f))
                : StringFunction().mul(5.f).pow(M_E);
        auto console = original.withPostString(magnitude ? " dB" : juce::String(L" \u03c0"));
        REQUIRE(spec.label == (magnitude ? "range" : "width"));
        for (double value : { 0.0, 0.125, 0.5, 0.725, 1.0 }) {
            REQUIRE(spec.value.toString(value) == original.toString(value));
            REQUIRE(spec.console.toString(value) == console.toString(value));
            REQUIRE(pan.console.toString(value) == StringFunction().toString(value));
        }
    }
}

TEST_CASE("Pinned source layer selection has constant metadata work and preserves scalar model facts",
          "[oscillator-layer][headless][layer-selector][complexity]") {
    for (int unrelated : { 0, 64 }) {
        Fixture fixture;
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            for (int index = 1; index < 12; ++index) {
                fixture.add(group);
            }
        }
        for (int index = 0; index < unrelated; ++index) {
            fixture.add(LayerGroups::GroupGuideCurve);
        }
        const auto dependencies = fixture.library.dependencyRebuildCount();
        for (int group : { timeGroup, magnGroup, phaseGroup }) {
            const auto original = fixture.state->snapshot(group);
            const auto selection = fixture.state->selection(group);
            REQUIRE(selection.valid());
            REQUIRE(selection.count == 12);
            REQUIRE(selection.source.layer == 0);
            LayerAllocationProbe::allocations = 0;
            LayerAllocationProbe::enabled = true;
            const auto destination = fixture.state->selectionTarget(selection.source, 11);
            const bool accepted = fixture.state->selectLayer(selection.source, destination);
            const auto selected = fixture.state->selection(group);
            LayerAllocationProbe::enabled = false;
            REQUIRE(accepted);
            REQUIRE(selected.source.layer == 11);
            REQUIRE(selected.count == 12);
            REQUIRE(LayerAllocationProbe::allocations == 0);
            REQUIRE_FALSE(fixture.state->isCurrentTarget(selection.source));
            REQUIRE(fixture.state->parameterValue(selection.source, OscillatorLayerState::Parameter::Pan) == original.pan);
            REQUIRE(fixture.library.getProps(group, 0)->active == original.active);
            REQUIRE(fixture.library.getProps(group, 0)->mode == original.mode);
            REQUIRE_FALSE(fixture.state->selectLayer(selection.source, destination));
            REQUIRE(fixture.state->selectLayer(selected.source, selected.source));
            REQUIRE(fixture.state->selection(group).source.slot == selected.source.slot);
        }
        REQUIRE(fixture.library.dependencyRebuildCount() == dependencies);
        REQUIRE(fixture.meshWork.copies == 0);
        REQUIRE(fixture.meshWork.reads == 0);
        REQUIRE(fixture.meshWork.writes == 0);
        REQUIRE_FALSE(fixture.state->selection(LayerGroups::GroupScratch).valid());
    }
}
