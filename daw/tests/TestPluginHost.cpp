#include <catch2/catch_test_macros.hpp>

#include "Commands/Edits.h"

#if JUCE_MAC || JUCE_LINUX
#include "../../lib/tests/Support/SocketClient.h"

namespace {

using namespace juce;
using namespace Daw;

struct Host {
    explicit Host(const File& socket) :
            client(socket.getFullPathName()) {}

    Amaranth::Tests::SocketClient client;

    var call(const var& command) {
        const auto request = JSON::toString(command, true).toStdString();
        INFO(request);
        client.send(request + "\n");
        const auto reply = client.response(30000);
        INFO(reply["result"]["message"].toString().toStdString());
        REQUIRE((bool) reply["ok"]);
        return reply["result"]["data"];
    }

    var wait(const var& command) {
        const auto deadline = Time::getMillisecondCounterHiRes() + 90000;
        for (;;) {
            const auto result = call(command);
            if (!(bool) result["loading"] && result["status"].toString() != "running") {
                INFO(JSON::toString(result, true).toStdString());
                REQUIRE(result["errors"].size() == 0);
                REQUIRE(result["status"].toString() != "failed");
                return result;
            }
            REQUIRE(Time::getMillisecondCounterHiRes() < deadline);
            Thread::sleep(50);
        }
    }

    void loadPair(const File& plugin) {
        const auto scan = call(object({ { "type", "scanPlugins" }, { "path", plugin.getFullPathName() } }));
        const auto status = wait(object({ { "type", "getScanStatus" }, { "jobId", scan["jobId"] } }));
        REQUIRE(status["status"].toString() == "done");

        Array<var> commands { object({ { "type", "setTrackGain" }, { "trackId", "master" }, { "gain", -9 } }) };
        for (const String track : { "bass", "lead" }) {
            commands.add(object({ { "type", "addTrack" }, { "trackId", track } }));
            commands.add(object({ { "type", "loadInstrument" }, { "trackId", track },
                    { "plugin", plugin.getFullPathName() }, { "slotId", track + "-slot" } }));
            const auto probe = object({ { "pitch", 48 }, { "beat", 0 }, { "duration", 0.75 }, { "velocity", 96 } });
            commands.add(object({ { "type", "createClip" }, { "trackId", track }, { "clipId", track + "-line" },
                    { "startBeat", 0 }, { "lengthBeats", 4 }, { "notes", Array<var> { probe } } }));
            const auto point = object({ { "controller", 1 }, { "beat", 0 }, { "value", 12 } });
            commands.add(object({ { "type", "createAutomationClip" }, { "trackId", track },
                    { "startBeat", 0 }, { "lengthBeats", 4 }, { "cc", Array<var> { point } } }));
        }
        call(object({ { "type", "batch" }, { "commands", commands } }));
    }

    var cycleControl(const String& track, const String& name) {
        const auto list = call(object({ { "type", "listParameters" }, { "trackId", track } }));
        REQUIRE(list.size() == 2112);
        for (const auto& item : *list.getArray()) {
            if (item["name"].toString() == name) {
                return item;
            }
        }
        FAIL("Missing Cycle control " << name);
    }

    void setControl(const String& track, const String& name, float value) {
        const auto parameter = cycleControl(track, name);
        call(object({ { "type", "setParameter" }, { "trackId", track },
                { "index", parameter["index"] }, { "value", value } }));
    }

    int select(const String& track, const String& name) {
        const auto programs = call(object({ { "type", "listPrograms" }, { "trackId", track } }));
        CAPTURE(name.toStdString());
        REQUIRE(programs.isArray());
        const int index = programs.getArray()->indexOf(name);
        REQUIRE(index >= 0);
        call(object({ { "type", "selectProgram" }, { "trackId", track }, { "index", index } }));
        REQUIRE(program(track) == index);
        return index;
    }

    int program(const String& track) {
        return call(object({ { "type", "inspectPlugin" }, { "trackId", track } }))["currentProgram"];
    }

    var render(const File& file, int rate, int block, double beats = 4., double tail = 0.25) {
        CAPTURE(file.getFileName().toStdString());
        const auto job = call(object({ { "type", "renderAudio" }, { "path", file.getFullPathName() },
                { "sampleRate", rate }, { "blockSize", block }, { "endBeat", beats }, { "tailSeconds", tail } }));
        const auto result = wait(object({ { "type", "getRenderStatus" }, { "jobId", job["jobId"] } }));
        REQUIRE(result["status"].toString() == "done");
        const auto report = result["report"];
        INFO(JSON::toString(report).toStdString());
        REQUIRE((double) report["rms"] > 0.);
        REQUIRE((double) report["peak"] > 0.);
        REQUIRE((int) report["nonFinite"] == 0);
        REQUIRE(report["errors"].size() == 0);
        REQUIRE(report["plugins"].size() == 2);
        const auto seconds = beats * 0.5 + tail;
        REQUIRE((double) report["duration"] == seconds);
        REQUIRE(file.getSize() >= seconds * 8 * rate);
        return report;
    }
};

TEST_CASE("A standalone host reloads independent VST3 states and renders at both rates", "[daw][.plugin-host]") {
    ScopedJuceInitialiser_GUI gui;
    const auto root = File::getCurrentWorkingDirectory();
    const auto executable = SystemStats::getEnvironmentVariable("DAW_HOST", "");
    const auto plugin = root.getChildFile(SystemStats::getEnvironmentVariable("DAW_PLUGIN",
            "build/plugin-debug/cycle/Cycle.vst3"));
    REQUIRE(File::isAbsolutePath(executable));
    REQUIRE(File(executable).existsAsFile());
    REQUIRE(plugin.exists());

    char path[] = "/tmp/amr-XXXXXX";
    REQUIRE(::mkdtemp(path) != nullptr);
    const File folder(path);
    const auto socket = folder.getChildFile("session");
    ChildProcess child;
    const ScopeGuard cleanup { [&] {
        if (child.isRunning()) {
            child.kill();
            child.waitForProcessToFinish(5000);
        }
        folder.deleteRecursively();
    } };
    REQUIRE(child.start(StringArray { executable, "--headless", "--temporary-catalog",
            "--agent-session", socket.getFullPathName() }, 0));
    for (int i = 0; i < 500 && !socket.exists() && child.isRunning(); ++i) {
        Thread::sleep(20);
    }
    REQUIRE(socket.exists());
    Host host(socket);
    host.loadPair(plugin);
    const auto inspect = object({ { "type", "inspectProject" } });
    const auto original = host.wait(inspect);
    REQUIRE((bool) original["modified"]);
    const bool cycle = plugin.getFileName() == "Cycle.vst3";
    const bool cycleV2 = plugin.getFileName() == "CycleV2.vst3";
    int bass = -1;
    int lead = -1;
    if (cycle) {
        // The open editor refreshes the spectrogram for presets with more than ten voices.
        host.call(object({ { "type", "openPluginEditor" }, { "trackId", "lead" } }));
        for (const auto* name : { "SnappySaw", "AngryLead", "Plucked", "SnappySaw" }) {
            host.select("lead", name);
        }
        host.call(object({ { "type", "closePluginEditor" }, { "trackId", "lead" } }));
        bass = host.select("bass", "SimpleBass");
        lead = host.select("lead", "Plucked");
        host.setControl("lead", "Modulation Utility 01", 0.25f);
        host.setControl("bass", "Modulation Utility 01", 0.75f);
        host.setControl("lead", "Delay Wet", 0.375f);
        host.setControl("lead", "Unison Detune", 0.625f);
        host.setControl("lead", "Morph Blue (Mod Wheel)", 0.125f);
    }
    if (cycleV2) {
        host.call(object({ { "type", "openPluginEditor" }, { "trackId", "lead" } }));
        const auto before = (float) host.cycleControl("lead", "Unison Detune")["value"];
        host.setControl("lead", "Unison Detune", 0.75f);
        const auto status = host.call(object({ { "type", "inspectSession" } }));
        REQUIRE(status["undo"].toString().contains("Unison Detune"));
        const auto journal = host.call(object({ { "type", "inspectEditHistory" }, { "review", true } }));
        const auto& review = journal["entries"].getArray()->getLast()["pluginReview"];
        REQUIRE((int) review["count"] == 1);
        REQUIRE(review["parameters"][0]["name"] == "Unison Detune");
        REQUIRE((float) review["parameters"][0]["from"] == before);
        REQUIRE((float) review["parameters"][0]["to"] == .75f);
        host.call(object({ { "type", "undo" } }));
        REQUIRE((float) host.cycleControl("lead", "Unison Detune")["value"] == before);
        host.call(object({ { "type", "redo" } }));
        REQUIRE((float) host.cycleControl("lead", "Unison Detune")["value"] == 0.75f);
        host.setControl("bass", "Unison Detune", 0.125f);
        host.setControl("lead", "Morph Blue (Mod Wheel)", 0.5f);
        host.setControl("lead", "Delay Feedback", 0.25f);
        host.setControl("lead", "Modulation Utility 20", 0.375f);
        host.call(object({ { "type", "closePluginEditor" }, { "trackId", "lead" } }));
    }
    const auto file = folder.getChildFile("test.amr");
    host.call(object({ { "type", "selectClip" }, { "clipId", "lead-line" } }));
    host.call(object({ { "type", "saveProject" }, { "path", file.getFullPathName() } }));
    REQUIRE_FALSE((bool) host.wait(inspect)["modified"]);
    Tree saved;
    REQUIRE(readProject(file, saved).wasOk());
    REQUIRE(saved["selectedClip"].toString() == "lead-line");
    saved.removeProperty("selectedClip", nullptr);
    const auto archived = describe(saved);
    for (const auto* slot : { "bass-slot", "lead-slot" }) {
        const auto state = locate(saved, slot)["state"];
        REQUIRE(state.isBinaryData());
        REQUIRE(state.getBinaryData()->getSize() > 0);
        // Save adds build provenance to loaded slots. Check it on reopen, and
        // compare the remaining score with the one before capture.
        auto node = locate(saved, slot);
        node.removeProperty("savedBuild", nullptr);
        if (cycleV2 || cycle) {
            REQUIRE(node["pluginSetting"].toString().isNotEmpty());
            REQUIRE(node["pluginEditId"].toString().length() == 64);
            node.removeProperty("pluginSetting", nullptr);
            node.removeProperty("pluginEditId", nullptr);
        }
    }
    REQUIRE(JSON::toString(describe(saved)) == JSON::toString(original["project"]));
    const auto first = host.render(folder.getChildFile("first.wav"), 48000, 512);
    host.call(object({ { "type", "newProject" } }));
    host.wait(inspect);
    host.call(object({ { "type", "openProject" }, { "path", file.getFullPathName() } }));
    const auto reopened = host.wait(inspect);
    REQUIRE(JSON::toString(reopened["project"]) == JSON::toString(archived));
    REQUIRE(reopened["selected"].toString() == "lead-line");
    if (cycle) {
        REQUIRE(host.program("bass") == bass);
        REQUIRE(host.program("lead") == lead);
        REQUIRE((float) host.cycleControl("lead", "Modulation Utility 01")["value"] == 0.25f);
        REQUIRE((float) host.cycleControl("bass", "Modulation Utility 01")["value"] == 0.75f);
        REQUIRE((float) host.cycleControl("lead", "Delay Wet")["value"] == 0.375f);
        REQUIRE((float) host.cycleControl("lead", "Unison Detune")["value"] == 0.625f);
        REQUIRE((float) host.cycleControl("lead", "Morph Blue (Mod Wheel)")["value"] == 0.125f);
    }
    if (cycleV2) {
        REQUIRE((float) host.cycleControl("lead", "Unison Detune")["value"] == 0.75f);
        REQUIRE((float) host.cycleControl("bass", "Unison Detune")["value"] == 0.125f);
        REQUIRE((float) host.cycleControl("lead", "Morph Blue (Mod Wheel)")["value"] == 0.5f);
        REQUIRE((float) host.cycleControl("lead", "Delay Feedback")["value"] == 0.25f);
        REQUIRE((float) host.cycleControl("lead", "Modulation Utility 20")["value"] == 0.375f);
        const auto log = host.call(object({ { "type", "inspectEditHistory" }, { "review", true } }));
        const auto& edit = log["entries"].getArray()->getLast();
        REQUIRE(edit["pluginReview"]["parameters"][0]["name"] == "Modulation Utility 20");
        REQUIRE_FALSE(edit.hasProperty("pluginEdit"));
        REQUIRE(host.call(object({ { "type", "inspectSession" } }))["undo"].toString().contains("Modulation Utility 20"));
        host.call(object({ { "type", "undo" } }));
        REQUIRE((float) host.cycleControl("lead", "Modulation Utility 20")["value"] != 0.375f);
        host.call(object({ { "type", "redo" } }));
        REQUIRE((float) host.cycleControl("lead", "Modulation Utility 20")["value"] == 0.375f);
        host.setControl("bass", "Output Level", 0.25f);
        host.setControl("lead", "Output Level", 0.25f);
        const auto quieter = host.render(folder.getChildFile("quiet.wav"), 48000, 512);
        REQUIRE((double) quieter["rms"] < 0.4 * (double) first["rms"]);
    }
    const auto second = host.render(folder.getChildFile("second.wav"), 44100, 128);
    if (cycle) {
        REQUIRE((int) first["clipped"] == 0);
        REQUIRE((int) second["clipped"] == 0);
        // Isolate the lowest test pitch so the other instance cannot mask a silent voice.
        host.call(object({ { "type", "setSolo" }, { "trackId", "bass" }, { "solo", true } }));
        host.call(object({ { "type", "editNotes" }, { "clipId", "bass-line" },
                { "edits", Array<var> { object({ { "index", 0 }, { "pitch", 28 } }) } } }));
        const auto low = host.render(folder.getChildFile("low.wav"), 48000, 512, 0.75, 0.);
        REQUIRE((double) low["rms"] > 0.001);
    }
    host.call(object({ { "type", "quit" } }));
    REQUIRE(child.waitForProcessToFinish(15000));
    REQUIRE(child.getExitCode() == 0);
}

}
#endif
