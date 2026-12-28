#!/usr/bin/env python3
"""Capture the actual production boot/load protocol; never builds or rewrites references.

After parent-authorized CMake discovery/build, for example:
  python3 cycle/src/App/tests/Support/CapturePresetPreparationProof.py \
      --executable build/standalone-debug/cycle/Cycle_tests \
      --output build/preset-preparation-before --scope both

The executable path is explicit: use the actual configured Cycle_tests location.
Each rate/scope/repeat uses a fresh process, isolated HOME/XDG_CONFIG_HOME, the
real MainAppWindow, and its unmodified Initializer/FileManager implementation.
The sole debugger write sets the existing suppressAudioDeviceInit flag at the
first Initializer::init entry, before Settings can open hardware. No other init,
registration, topology, preparation, pending action, controller or RNG is injected.
The C++ proof supplies the real initial CC and declares its later trace RNG input.
Its Linux host calls the real XInitThreads before GUI initialization, retaining
libX11 through GUI teardown; Catch does not enter JUCE's standalone startup.
The scheduled-startup entry queues MainAppWindow::openFile after showing and
before dispatch, like AppClass. The separate synchronous-command entry calls
FileManager::openPreset on the visible, fully constructed original window before
any message dispatch. It characterizes that command, not scheduled startup.

Model capture runs independently before audio. Failures/timeouts retain flushed
C++ observations, GDB phase entries/exits and backtraces; no fallback disables GL,
removes the original component tree, manually prepares the source, or settles DSP.
Reference directories are optional/read-only. Source/binary fingerprints are
provenance, not a claim that an arbitrary supplied binary was built from this tree.
"""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import struct
import subprocess
import sys


PHASES = [
    ("boot/initializer", "Initializer::init", {}),
    ("boot/constants", "Initializer::setConstants", {}),
    ("boot/settings", "Initializer::setDefaultSettings", {}),
    ("boot/construct", "Initializer::instantiate", {}),
    ("boot/seed", "Initializer::seedMeshLibrary", {}),
    ("boot/repository-init", "SingletonRepo::init", {}),
    ("boot/default-mesh", "MeshDefaults::initialiseIfNeeded", {"group": "layerType"}),
    ("document/open", "Document::open", {}),
    ("document/sections", "Document::applyJsonRoot", {}),
    ("document/library", "MeshLibrary::readJSON", {}),
    ("document/envelopes", "CycleMeshDocument::readJSON", {}),
    ("document/guides-complete", "GuideCurveRuntime::documentHasLoaded", {}),
    ("document/modulation-complete", "ModulationService::documentHasLoaded", {}),
    ("document/envelopes-complete", "CycleMeshDocument::documentHasLoaded", {}),
    ("host/startup-open", "MainAppWindow::openFile", {}),
    ("host/message-dispatch", "juce::detail::dispatchNextMessageOnSystemQueue", {}),
    ("load/open-preset", "FileManager::openPreset", {}),
    ("load/file-manager", "FileManager::openCurrentPreset", {}),
    ("load/post", "FileManager::doPostPresetLoad", {}),
    ("load/render-locks", "Initializer::takeLocks", {}),
    ("load/render-unlocks", "Initializer::releaseLocks", {}),
    ("load/migrate-padding", "CycleEffectMeshDefaults::migrateWaveshaperPaddingIfNeeded", {"group": "9"}),
    ("load/migrate-padding", "CycleEffectMeshDefaults::migrateIrModellerPaddingIfNeeded", {"group": "10"}),
    ("service/migrate", "CyclePresetPreparation::migrateEffectMeshPadding", {}),
    ("service/voices", "CyclePresetPreparation::prepareVoices", {}),
    ("service/scratch", "CyclePresetPreparation::validateScratchRoutes", {}),
    ("service/effects", "CyclePresetPreparation::prepareEffectMeshes", {}),
    ("service/samples", "CyclePresetPreparation::prepareSamplePitchPeriods", {}),
    ("service/dependencies", "CyclePresetPreparation::rebuildLayerDependencies", {}),
    ("service/spectral-scratch", "OscillatorLayerState::validateSpectralScratchChannels", {}),
    ("service/time-scratch", "OscillatorLayerState::validateTimeScratchChannels", {}),
    ("source/init", "SynthAudioSource::init", {}),
    ("source/envelopes", "SynthAudioSource::setEnvelopeMeshes", {"lock": "lock"}),
    ("source/enablement", "SynthAudioSource::enablementChanged", {}),
    ("source/control-frequency", "SynthAudioSource::controlFreqChanged", {}),
    ("source/pending-global", "SynthAudioSource::setPendingGlobalChange", {}),
    ("source/pending-mod-route", "SynthAudioSource::setPendingModRoute", {}),
    ("source/tempo", "SynthAudioSource::updateTempoScale", {}),
    ("source/voice-preparation", "SynthAudioSource::prepNewVoice", {}),
    ("layers/spectrum-scratch", "Spectrum3D::validateScratchChannels", {}),
    ("layers/time-scratch", "Waveform3D::validateScratchChannels", {}),
    ("effects/ir-mesh", "IrModeller::setMeshAndUpdate", {"meshPresent": "mesh != 0"}),
    ("effects/waveshaper-mesh", "Waveshaper::setMeshAndUpdate", {"meshPresent": "mesh != 0"}),
    ("effects/ir-sync", "IrModeller::updateDspSync", {}),
    ("effects/waveshaper-sync", "Waveshaper::updateDspSync", {}),
    ("samples/update", "Multisample::performUpdate", {}),
    ("layers/dependencies", "MeshLibrary::layerChanged", {"group": "layerGroup", "index": "index"}),
    ("load/reset-consumers", "Initializer::resetAll", {"performUpdate": "performUpdate"}),
    ("host/select", "AudioSourceRepo::setAudioProcessor", {"source": "source"}),
    ("host/bind", "AudioHub::setAudioSourceProcessor", {}),
    ("host/prepare", "AudioHub::prepareToPlay", {"blockSize": "newBlockSize", "sampleRate": "sampleRate"}),
    ("source/prepare", "SynthAudioSource::prepareToPlay", {"blockSize": "samplesPerBlockExpected", "sampleRate": "sampleRate"}),
    ("source/drain", "SynthAudioSource::doAudioThreadUpdates", {}),
    ("host/suspend", "AudioHub::suspendAudio", {}),
    ("host/resume", "AudioHub::resumeAudio", {}),
]


LOADS = ("default", "A1", "B", "A2")
SERVICE_COUNTS = {
    "service/migrate": 1, "service/voices": 1, "service/scratch": 0,
    "service/effects": 1, "service/samples": 1, "service/dependencies": 1,
    "service/spectral-scratch": 1, "service/time-scratch": 1,
}
ACTIVATION_LABELS = ("host/select", "host/bind", "source/prepare", "source/drain", "host/resume")


def observed_phases(implementation):
    if implementation == "extracted":
        return PHASES
    result = []
    for phase in PHASES:
        label, _, _ = phase
        if label.startswith("service/"):
            continue
        if label == "load/migrate-padding":
            if not any(entry[0] == label for entry in result):
                result.append((label, "MeshDefaults::migrateLegacyPaddingIfNeeded", {"group": "layerType"}))
        else:
            result.append(phase)
    return result


def cardinality_result(events, implementation="extracted"):
    errors = []
    services = [event for event in events if event.get("label", "").startswith("service/")]
    unknown = sorted({event["label"] for event in services} - SERVICE_COUNTS.keys())
    if unknown:
        errors.append(f"Unknown service observations cannot be excluded from parity: {unknown}")
    per_load = {}
    for load in LOADS:
        counts = {edge: Counter(event["label"] for event in events
                               if event.get("edge") == edge and event.get("load") == load)
                  for edge in ("enter", "return")}
        per_load[load] = {edge: {label: values[label] for label in SERVICE_COUNTS}
                          for edge, values in counts.items()}
        for label, expected in SERVICE_COUNTS.items():
            expected = expected if implementation == "extracted" else 0
            for edge in counts:
                if counts[edge][label] != expected:
                    errors.append(f"{load}: {label} {edge} expected {expected}, observed {counts[edge][label]}")
        for label in ACTIVATION_LABELS:
            for edge in counts:
                if counts[edge][label] != 1:
                    errors.append(f"{load}: {label} {edge} expected 1, observed {counts[edge][label]}")
    for label, expected in SERVICE_COUNTS.items():
        expected = expected * len(LOADS) if implementation == "extracted" else 0
        for edge in ("enter", "return"):
            actual = sum(event.get("edge") == edge and event.get("label") == label for event in services)
            if actual != expected:
                errors.append(f"Whole command sequence: {label} {edge} expected {expected}, observed {actual}")
    for event in services:
        if event.get("load") not in LOADS or event.get("thread") != "control" or not event.get("withinPostLoad"):
            errors.append(f"Service observation outside the original serialized post-load boundary: {event}")
    # The real AudioSourceRepo destructor clears the binding once, after all four activations.
    teardown_unbinds = [event for event in events
                        if event.get("label") == "host/bind" and event.get("load") == ""
                        and event.get("phase") == "teardown/begin" and event.get("thread") == "control"
                        and not event.get("withinPostLoad")
                        and event.get("arguments", {}).get("synthProcessor") is False
                        and event.get("caller", "").partition("(")[0] == "AudioSourceRepo::~AudioSourceRepo"]
    teardown_counts = {edge: sum(event.get("edge") == edge for event in teardown_unbinds)
                       for edge in ("enter", "return")}
    if teardown_counts != {"enter": 1, "return": 1}:
        errors.append(f"Expected one real teardown unbind and return, observed {teardown_counts}")
    activations = {}
    for label in ACTIVATION_LABELS:
        activations[label] = {}
        for edge in ("enter", "return"):
            count = sum(event.get("edge") == edge and event.get("label") == label
                        for event in events if event not in teardown_unbinds)
            activations[label][edge] = count
            if count != len(LOADS):
                errors.append(f"Whole command sequence: {label} {edge} expected 4, observed {count}")
    return {"passed": not errors, "errors": errors, "perLoadServiceCounts": per_load,
            "activationCounts": activations, "teardownUnbindCounts": teardown_counts}


def write_new(path, value):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2)
        stream.write("\n")


def read_json(path, errors):
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text())
    except (json.JSONDecodeError, UnicodeDecodeError) as error:
        errors.append(f"{path}: {error}")
        return None


def read_events(path, errors):
    result = []
    if path.is_file():
        for index, line in enumerate(path.read_text().splitlines(), 1):
            try:
                result.append(json.loads(line))
            except json.JSONDecodeError as error:
                errors.append(f"{path}:{index}: {error}")
                break
    return result


def debugger_capture(gdb):
    directory = Path(os.environ["AMARANTH_PRESET_PREPARATION_RUN"])
    stream = (directory / "phases.jsonl").open("x", encoding="utf-8")
    state = {"phase": "not-started", "load": "", "controllerDefined": False,
             "deviceSuppressionWrites": 0, "exitCode": None, "stopSignal": None,
             "errors": [], "observationLocations": [], "xlibInitReturns": 0,
             "xlibThreadingReady": False}
    control_thread = None
    source_pointer = None
    sequence = 0

    def emit(event):
        nonlocal sequence
        if stream.closed:
            return
        sequence += 1
        event = dict(event, sequence=sequence)
        stream.write(json.dumps(event, sort_keys=True) + "\n")
        stream.flush()

    def frames():
        result = []
        frame = gdb.newest_frame()
        while frame is not None:
            result.append(frame.name() or "<unnamed>")
            frame = frame.older()
        return result

    def read(expression):
        value = gdb.parse_and_eval(expression)
        if value.type.code == gdb.TYPE_CODE_FLT:
            return float(value)
        if value.type.code == gdb.TYPE_CODE_BOOL:
            return bool(value)
        return int(value)

    def pending(pointer):
        owner = f"((SynthAudioSource*){pointer})"
        result = {"globalPending": read(owner + "->globalChangeAction.pending"),
                  "globalRasterPending": read(owner + "->globalRasterAction.pending"),
                  "modRoutePending": read(owner + "->modwRouteAction.pending")}
        if state["controllerDefined"]:
            result["modWheel"] = read(owner + "->modwRouteAction.value")
        return result

    def failure(error):
        state["errors"].append(str(error))
        emit({"edge": "observation-error", "phase": state["phase"], "error": str(error)})
        return True

    class Marker(gdb.Breakpoint):
        def stop(self):
            nonlocal control_thread
            try:
                if control_thread is None:
                    control_thread = gdb.selected_thread().global_num
                phase = gdb.parse_and_eval("phase").string()
                state["phase"] = phase
                if phase.startswith("load/") and phase.endswith("/begin"):
                    state["load"] = phase.split("/")[1]
                if phase == "input/initial-cc-defined":
                    state["controllerDefined"] = True
                if phase == "host/xlib-threading-ready":
                    state["xlibThreadingReady"] = True
                emit({"edge": "marker", "phase": phase, "load": state["load"]})
                if phase.startswith("load/") and phase.endswith("/returned"):
                    state["load"] = ""
                return False
            except Exception as error:
                return failure(error)

    class Returned(gdb.FinishBreakpoint):
        def __init__(self, event, pointer=None):
            super().__init__(gdb.newest_frame(), internal=True)
            self.event = event
            self.pointer = pointer

        def stop(self):
            try:
                event = dict(self.event, edge="return")
                if self.event["label"] == "host/xlib-init-threads":
                    state["xlibInitReturns"] += 1
                if self.pointer is not None:
                    event["pending"] = pending(self.pointer)
                emit(event)
                return False
            except Exception as error:
                return failure(error)

        def out_of_scope(self):
            emit(dict(self.event, edge="unwound"))

    class XlibCall(gdb.Breakpoint):
        def __init__(self, label, symbol):
            super().__init__(symbol, internal=True)
            self.label = label

        def stop(self):
            try:
                stack = frames()
                event = {"edge": "enter", "label": self.label, "phase": state["phase"],
                         "load": state["load"], "function": stack[0],
                         "caller": stack[1] if len(stack) > 1 else "",
                         "thread": "control" if gdb.selected_thread().global_num == control_thread else "other",
                         "withinPostLoad": False, "arguments": {}}
                emit(event)
                if (self.label == "host/xlib-open-display"
                        and (state["xlibInitReturns"] == 0 or not state["xlibThreadingReady"])):
                    raise RuntimeError("XOpenDisplay precedes successful proof-host XInitThreads")
                Returned(event)
                return False
            except Exception as error:
                return failure(error)

    def observation_locations(label, symbol, needs_arguments):
        _, locations = gdb.decode_line(symbol)
        result = []
        for location in locations or []:
            block = gdb.block_for_pc(location.pc)
            body = [entry for entry in location.symtab.linetable()
                    if block.start <= entry.pc < block.end and entry.line > location.line]
            if body:
                line = min(body, key=lambda entry: entry.pc).line
            elif not needs_arguments:
                line = location.line
            else:
                raise RuntimeError(f"No post-prologue argument observation point for {symbol}")
            target = f"{location.symtab.fullname()}:{line}"
            if target not in result:
                result.append(target)
                state["observationLocations"].append({"label": label, "symbol": symbol, "location": target})
        if not result:
            raise RuntimeError(f"No debug locations for {symbol}")
        return result

    class Entered(gdb.Breakpoint):
        def __init__(self, label, location, arguments):
            super().__init__(location, internal=True)
            self.label = label
            self.arguments = arguments

        def stop(self):
            nonlocal source_pointer
            try:
                # The reused audio trace observes blocks itself; this debugger captures preparation, not each block.
                if self.label == "source/drain" and state["phase"].startswith("audio/"):
                    return False
                stack = frames()
                event = {"edge": "enter", "label": self.label, "phase": state["phase"],
                         "load": state["load"], "function": stack[0],
                         "caller": stack[1] if len(stack) > 1 else "",
                         "thread": "control" if gdb.selected_thread().global_num == control_thread else "other",
                         "withinPostLoad": any(name.partition("(")[0] == "FileManager::doPostPresetLoad" for name in stack),
                         "arguments": {key: read(expression) for key, expression in self.arguments.items()}}
                if self.label == "boot/initializer" and state["deviceSuppressionWrites"] == 0:
                    gdb.execute("set variable this->repo.object->suppressAudioDeviceInit = true", to_string=True)
                    if not read("this->repo.object->suppressAudioDeviceInit"):
                        raise RuntimeError("The documented audio-device suppression input was not installed")
                    state["deviceSuppressionWrites"] += 1
                    event["input"] = "existing suppressAudioDeviceInit flag only"
                if self.label == "source/init":
                    source_pointer = read("this")
                if self.label == "host/bind":
                    event["arguments"]["synthProcessor"] = read("processor") == source_pointer
                pointer = None
                if self.label == "source/drain":
                    if not state["controllerDefined"]:
                        emit(dict(event, edge="blocked-before-undefined-drain"))
                        raise RuntimeError("Production drain precedes the proof's genuine initial CC; do not inject a repair")
                    pointer = read("this")
                    event["pending"] = pending(pointer)
                emit(event)
                Returned(event, pointer)
                return False
            except Exception as error:
                return failure(error)

    def exited(event):
        state["exitCode"] = getattr(event, "exit_code", None)
        emit({"edge": "inferior-exited", "exitCode": state["exitCode"]})

    def stopped(event):
        if isinstance(event, gdb.SignalEvent):
            state["stopSignal"] = event.stop_signal
            emit({"edge": "inferior-signal", "signal": event.stop_signal,
                  "phase": state["phase"], "load": state["load"]})

    gdb.execute("set pagination off")
    gdb.execute("set confirm off")
    gdb.execute("set breakpoint pending off")
    gdb.events.exited.connect(exited)
    gdb.events.stop.connect(stopped)
    try:
        marker_source = Path(__file__).with_name("PresetPreparationProofTrace.cpp")
        marker_lines = [index for index, line in enumerate(marker_source.read_text().splitlines(), 1)
                        if "std::atomic_signal_fence(std::memory_order_seq_cst);" in line]
        if len(marker_lines) != 1:
            raise RuntimeError("Cannot identify the proof marker's post-prologue observation line")
        Marker(f"{marker_source}:{marker_lines[0]}", internal=True)
        # These public Xlib symbols are loaded dynamically, before either function is called.
        gdb.execute("set breakpoint pending on")
        XlibCall("host/xlib-init-threads", "XInitThreads")
        XlibCall("host/xlib-open-display", "XOpenDisplay")
        gdb.execute("set breakpoint pending off")
        implementation = os.environ.get("AMARANTH_PRESET_PREPARATION_IMPLEMENTATION", "extracted")
        for label, symbol, arguments in observed_phases(implementation):
            needs_arguments = bool(arguments) or label in ("boot/initializer", "source/init", "host/bind", "source/drain")
            for location in observation_locations(label, symbol, needs_arguments):
                Entered(label, location, arguments)
        gdb.execute("run")
        if gdb.selected_inferior().pid:
            state["stoppedProgram"] = gdb.execute("info program", to_string=True)
            emit({"edge": "inferior-stopped", "phase": state["phase"], "load": state["load"],
                  "description": state["stoppedProgram"]})
            gdb.execute("thread apply all bt")
    except Exception as error:
        failure(error)
        if gdb.selected_inferior().pid:
            gdb.execute("thread apply all bt")
    finally:
        gdb.events.exited.disconnect(exited)
        gdb.events.stop.disconnect(stopped)
        write_new(directory / "debugger-result.json", state)
        stream.close()


def protocol_result(events, entry_profile="scheduled-startup", implementation="extracted"):
    entries = [event for event in events if event.get("edge") == "enter"]
    cardinality = cardinality_result(events, implementation)
    errors = list(cardinality["errors"])
    init = [event["sequence"] for event in entries if event["label"] == "host/xlib-init-threads"]
    init_returns = [event["sequence"] for event in events
                    if event.get("edge") == "return" and event.get("label") == "host/xlib-init-threads"]
    ready = [event["sequence"] for event in events
             if event.get("edge") == "marker" and event["phase"] == "host/xlib-threading-ready"]
    display = [event["sequence"] for event in entries if event["label"] == "host/xlib-open-display"]
    if (not init or not init_returns or len(ready) != 1 or not display
            or not init[0] < init_returns[0] < ready[0] < display[0]):
        errors.append("Successful proof-host XInitThreads before first XOpenDisplay was not observed")
    cc = [event["sequence"] for event in events
          if event.get("edge") == "marker" and event["phase"] == "input/initial-cc-defined"]
    drains = [event for event in entries if event["label"] == "source/drain"]
    if len(cc) != 1 or not drains or cc[0] >= drains[0]["sequence"]:
        errors.append("No single genuine initial CC before the first observed production drain")
    boot = ["boot/constants", "boot/settings", "boot/construct", "boot/seed", "boot/repository-init", "source/init"]
    cursor = 0
    for event in entries:
        if cursor < len(boot) and event["label"] == boot[cursor]:
            cursor += 1
    if cursor != len(boot):
        errors.append(f"Actual production bootstrap order was not observed at {boot[cursor]}")
    startup = [event for event in entries if event["label"] == "host/startup-open"]
    if entry_profile == "synchronous-command":
        markers = {event["phase"]: event["sequence"] for event in events if event.get("edge") == "marker"}
        commands = [event for event in entries if event["label"] == "load/open-preset"]
        begin = markers.get("host/synchronous-command-begin", 0)
        end = markers.get("host/synchronous-command-returned", 0)
        host_ready = markers.get("host/prepare-returned", 0)
        showing = markers.get("host/showing", 0)
        if (startup or not 0 < host_ready < showing < begin < end
                or [event["load"] for event in commands] != ["default", "A1", "B", "A2"]
                or any(not begin < event["sequence"] < end for event in commands)
                or any(event["label"] == "host/message-dispatch" for event in entries)):
            errors.append("Direct FileManager commands did not complete on the visible host before all message dispatch")
    elif len(startup) != 1 or startup[0]["load"] != "default":
        errors.append("Default startup did not use the real MainAppWindow::openFile boundary")
    if any(event["label"] == "source/prepare" and not event["withinPostLoad"] for event in entries):
        errors.append("Source preparation occurred outside the production post-load activation path")
    required = ["source/envelopes", "source/enablement", "source/control-frequency",
                "source/pending-global", "source/pending-mod-route", "source/tempo",
                "source/voice-preparation", "layers/spectrum-scratch", "layers/time-scratch",
                "effects/ir-mesh", "effects/waveshaper-mesh", "effects/ir-sync", "effects/waveshaper-sync",
                "layers/dependencies", "layers/dependencies", "load/reset-consumers", "host/select",
                "host/bind", "source/prepare", "source/drain", "host/resume"]
    expected_mod_wheel = struct.unpack("f", struct.pack("f", 32 / 127))[0]
    for load in LOADS:
        post = [event for event in entries if event["load"] == load and event["withinPostLoad"]
                and event["thread"] == "control"]
        cursor = 0
        for event in post:
            if cursor < len(required) and event["label"] == required[cursor]:
                cursor += 1
        if cursor != len(required):
            errors.append(f"{load}: incomplete production preparation/activation order at {required[cursor]}")
        migrations = [event["arguments"]["group"] for event in post if event["label"] == "load/migrate-padding"]
        dependencies = [event["arguments"]["group"] for event in post if event["label"] == "layers/dependencies"]
        # These are the production group IDs recorded by the C++ inventory, not a corrected fixture topology.
        if not migrations or migrations != sorted(migrations) or set(migrations) != {9, 10}:
            errors.append(f"{load}: Waveshaper then IR migration order was not observed: {migrations}")
        if dependencies != [2, 3]:
            errors.append(f"{load}: Scratch then GuideCurve dependency rebuild was not observed: {dependencies}")
        load_drains = [event for event in post if event["label"] == "source/drain"]
        returned = [event for event in events if event.get("edge") == "return"
                    and event.get("label") == "source/drain" and event.get("load") == load]
        if len(load_drains) != 1 or len(returned) != 1:
            errors.append(f"{load}: expected exactly one activation drain, including its return")
        elif (not load_drains[0]["pending"]["globalPending"]
              or not load_drains[0]["pending"]["modRoutePending"]
              or load_drains[0]["pending"]["modWheel"] != expected_mod_wheel
              or returned[0]["pending"]["globalPending"]
              or returned[0]["pending"]["modRoutePending"]):
            errors.append(f"{load}: defined pending actions were not consumed at activation")
    return {"passed": not errors, "errors": errors, "cardinality": cardinality,
            "otherThreadEntries": sum(event["thread"] != "control" for event in entries
                                      if not event["label"].startswith("host/xlib-")),
            "xlibOtherThreadEntries": sum(event["thread"] != "control" for event in entries
                                          if event["label"].startswith("host/xlib-"))}


def fingerprint(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_case(executable, directory, rate, scope, timeout, entry_profile="scheduled-startup",
             implementation="extracted"):
    directory.mkdir()
    home = directory / "home"
    config = directory / "config"
    home.mkdir()
    config.mkdir()
    environment = {key: value for key, value in os.environ.items()
                   if not key.startswith("AMARANTH_") and not key.startswith("CYCLE_AGENT_")}
    xauthority = Path.home() / ".Xauthority"
    if "XAUTHORITY" not in environment and xauthority.is_file():
        environment["XAUTHORITY"] = str(xauthority)
    environment.update({"HOME": str(home), "XDG_CONFIG_HOME": str(config),
                        "AMARANTH_PRESET_PREPARATION_RUN": str(directory),
                        "AMARANTH_PRESET_PREPARATION_OUTPUT": str(directory / "observations"),
                        "AMARANTH_PRESET_PREPARATION_RATE": str(rate),
                        "AMARANTH_PRESET_PREPARATION_SCOPE": scope,
                        "AMARANTH_PRESET_PREPARATION_ENTRY_PROFILE": entry_profile,
                        "AMARANTH_PRESET_PREPARATION_IMPLEMENTATION": implementation,
                        "AMARANTH_PRESET_PREPARATION_DEBUGGER": "1"})
    script = Path(__file__).resolve()
    command = ["gdb", "--batch", "--nx", "-ex", "source " + str(script), "--args",
               str(executable), "[preset-preparation-proof]"]
    result = {"rate": rate, "scope": scope, "entryProfile": entry_profile,
              "implementation": implementation,
              "command": command, "timedOut": False,
              "observationErrors": []}
    with (directory / "launch.log").open("x", encoding="utf-8") as log:
        with subprocess.Popen(command, env=environment, stdout=log, stderr=subprocess.STDOUT,
                              start_new_session=True) as process:
            try:
                process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                result["timedOut"] = True
                # Let GDB interrupt the inferior and save all thread stacks before bounding cleanup.
                os.killpg(process.pid, signal.SIGINT)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait()
            result["gdbExitCode"] = process.returncode
    launch_log = (directory / "launch.log").read_text(errors="replace")
    result["launchAssertionLines"] = sum(
        "assertion failure" in line.lower() or ("assertion" in line.lower() and "failed." in line.lower())
        for line in launch_log.splitlines())
    events = read_events(directory / "phases.jsonl", result["observationErrors"])
    result["protocol"] = protocol_result(events, entry_profile, implementation)
    result["launchNaNDiagnostics"] = [line for line in launch_log.splitlines()
                                      if re.search(r"\bnan\b", line, re.IGNORECASE)]
    runtime_log = directory / "observations/runtime.log"
    result["runtimeNaNDiagnostics"] = ([line for line in runtime_log.read_text(errors="replace").splitlines()
                                        if re.search(r"\bnan\b", line, re.IGNORECASE)]
                                       if runtime_log.is_file() else [])
    result["uiNaNClean"] = not result["launchNaNDiagnostics"] and not result["runtimeNaNDiagnostics"]
    result["servicePhaseCounts"] = {
        label: sum(event.get("edge") == "enter" and event.get("label") == label for event in events)
        for label, _, _ in PHASES if label.startswith("service/")}
    result["debugger"] = read_json(directory / "debugger-result.json", result["observationErrors"])
    result["completion"] = read_json(directory / "observations/proof-complete.json", result["observationErrors"])
    result["completed"] = (not result["timedOut"] and result.get("gdbExitCode") == 0
                           and result["debugger"] is not None
                           and result["debugger"]["exitCode"] == 0
                           and not result["debugger"]["errors"]
                           and result["debugger"]["deviceSuppressionWrites"] == 1
                           and result["completion"] is not None
                           and not result["observationErrors"])
    data = read_json(directory / "observations/boot-uncommanded-defaults.json", result["observationErrors"])
    if data is not None:
        result["bootstrapGroupFacts"] = {
            name: next(group for group in data["groups"] if group["id"] == data[key])
            for name, key in (("oscillatorPhase", "oscillatorPhaseGroupId"), ("wavePitch", "wavePitchGroupId"))}
    result["loadModelSnapshotsComplete"] = all(
        (directory / "observations" / f"load-{load}-returned.json").is_file()
        for load in ("default", "A1", "B", "A2"))
    result["completed"] = result["completed"] and not result["observationErrors"]
    write_new(directory / "run-result.json", result)
    return result


def compare_captures(actual, expected):
    result = {"modelMismatches": [], "audioMismatches": [], "workMismatches": [], "observationErrors": []}
    actual_files = set((actual / "observations").glob("*.json"))
    names = {path.name for path in actual_files} | {path.name for path in (expected / "observations").glob("*.json")}
    for name in sorted(names - {"proof-complete.json"}):
        first = actual / "observations" / name
        second = expected / "observations" / name
        first_data = read_json(first, result["observationErrors"])
        second_data = read_json(second, result["observationErrors"])
        equal = first_data is not None and second_data is not None and first_data == second_data
        if not equal:
            category = "audioMismatches" if name.endswith("-source-trace.json") else "modelMismatches"
            if name.endswith("-work-including-observers.json"):
                category = "workMismatches"
            result[category].append(name)
    required_models = {"boot-uncommanded-defaults.json", "load-default-returned.json",
                       "load-A1-returned.json", "load-B-returned.json", "load-A2-returned.json"}
    required_work = {f"load-{load}-work-including-observers.json" for load in ("default", "A1", "B", "A2")}
    required_audio = {f"load-{load}-source-trace.json" for load in ("A1", "B", "A2")}
    result["modelRepeated"] = required_models <= names and not result["modelMismatches"]
    result["workRepeated"] = required_work <= names and not result["workMismatches"]
    result["audioRepeated"] = required_audio <= names and not result["audioMismatches"]
    def protocol(path):
        if not path.is_file():
            return None
        events = read_events(path, result["observationErrors"])
        # Preserve raw stack identities, but compare the semantic protocol across an extraction's changed callers.
        return [{key: value for key, value in event.items() if key not in ("sequence", "function", "caller")}
                for event in events
                if (event.get("thread") == "control" or event.get("edge") == "marker")
                and event.get("label") not in SERVICE_COUNTS]
    first_protocol = protocol(actual / "phases.jsonl")
    second_protocol = protocol(expected / "phases.jsonl")
    cardinality_valid = []
    for directory in (actual, expected):
        metadata = read_json(directory / "run-result.json", result["observationErrors"]) or {}
        events = read_events(directory / "phases.jsonl", result["observationErrors"])
        cardinality_valid.append(cardinality_result(events, metadata.get("implementation", "original"))["passed"])
    result["serviceCardinalityValid"] = all(cardinality_valid)
    result["protocolRepeated"] = (bool(first_protocol) and first_protocol == second_protocol
                                  and result["serviceCardinalityValid"] and not result["observationErrors"])
    return result


def entry_passed(entry):
    for run in entry["runs"]:
        completion = run.get("completion") or {}
        if not (run["completed"] and run["protocol"]["passed"]
                and run["protocol"]["otherThreadEntries"] == 0
                and completion.get("runtimeAssertionLines") == 0
                and run["launchAssertionLines"] == 0 and completion.get("meshDiagnosticsEnabled") is True):
            return False
    for comparison in (entry["repeat"],) + ((entry["reference"],) if "reference" in entry else ()):
        if not (comparison["modelRepeated"] and comparison["workRepeated"] and comparison["protocolRepeated"]
                and (not entry["case"].startswith("audio-") or comparison["audioRepeated"])):
            return False
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="New evidence directory, never an existing artifact")
    parser.add_argument("--reference", type=Path, help="Read-only previous capture directory")
    parser.add_argument("--scope", choices=("model", "audio", "both"), default="both")
    parser.add_argument("--entry-profile", choices=("scheduled-startup", "synchronous-command"),
                        default="scheduled-startup")
    parser.add_argument("--implementation", choices=("extracted", "original"), default="extracted")
    parser.add_argument("--sealed-before", type=Path,
                        help="Required for original-binary replay: immutable baseline root with provenance")
    parser.add_argument("--rate", type=int, choices=(44100, 48000), action="append")
    parser.add_argument("--timeout", type=int, default=120, help="Per-process bound in seconds")
    args = parser.parse_args()
    executable = args.executable.resolve()
    output = args.output.resolve()
    if not executable.is_file() or output.exists() or args.timeout <= 0:
        parser.error("Supply an existing executable, a new output directory and a positive timeout")
    if sys.platform != "linux":
        parser.error("This production GDB/display capture currently targets Linux only")
    if not os.environ.get("DISPLAY"):
        parser.error("A real X11 display is required; do not bypass the production UI/GL lifecycle")
    if os.environ.get("CYCLE_PANEL_ABLATE"):
        parser.error("Remove CYCLE_PANEL_ABLATE: ablated production presentation is not a baseline")
    if args.reference is not None:
        reference = args.reference.resolve()
        if not reference.is_dir() or reference == output or reference in output.parents:
            parser.error("The reference must exist and output must not be inside that read-only directory")
        reference_profile = json.loads((reference / "provenance.json").read_text()).get(
            "entryProfile", "scheduled-startup")
        if reference_profile != args.entry_profile:
            parser.error("Reference and capture must use the same explicit entry profile")
    root = Path(__file__).resolve().parents[5]
    head = subprocess.run(["git", "--no-pager", "rev-parse", "HEAD"], cwd=root,
                          capture_output=True, text=True, check=True).stdout.strip()
    collector_head = head
    if args.implementation == "original":
        if args.sealed_before is None:
            parser.error("Original replay requires --sealed-before; do not attribute an old binary to live sources")
        sealed = args.sealed_before.resolve()
        sealed_provenance = json.loads((sealed / "model/provenance.json").read_text())
        if fingerprint(executable) != sealed_provenance["executableSha256"]:
            parser.error("Executable does not match the sealed original binary")
        sources = sealed_provenance["sourcesSha256"]
        head = sealed_provenance["revision"]
    else:
        if args.sealed_before is not None:
            parser.error("--sealed-before is only for an original-binary replay")
        source_files = [path for tree in (root / "cycle/src", root / "lib/src")
                        for path in tree.rglob("*") if path.suffix in (".cpp", ".h")]
        sources = {str(path.relative_to(root)): fingerprint(path) for path in sorted(source_files)}
    output.mkdir(parents=True)
    write_new(output / "provenance.json", {"revision": head, "executable": str(executable),
              "executableSha256": fingerprint(executable), "sourcesSha256": sources,
              "collectorSha256": fingerprint(Path(__file__).resolve()),
              "collectorRevision": collector_head, "implementation": args.implementation,
              "sealedBefore": str(args.sealed_before.resolve()) if args.sealed_before is not None else None,
              "acceptanceScope": "Command state/work/phase/audio only; UI NaN diagnostics are separate and never suppressed",
              "entryProfile": args.entry_profile,
              "entryBoundary": ("Direct FileManager::openPreset on original visible window before any message dispatch"
                                if args.entry_profile == "synchronous-command"
                                else "Queued MainAppWindow::openFile after showing; original scheduled startup"),
              "display": os.environ["DISPLAY"], "deviceSuppression": "single existing repository flag at initializer entry",
              "hostThreading": "real XInitThreads before ScopedJuceInitialiser_GUI and first XOpenDisplay; libX11 retained through GUI teardown",
              "debuggerTiming": "Intrusive phase observation; not a wall-clock or uninstrumented scheduling proof",
              "scope": "actual production MainAppWindow/Initializer/FileManager; no test bootstrap or source preparation"})
    scopes = ("model", "audio") if args.scope == "both" else (args.scope,)
    summary = []
    for scope in scopes:
        if scope == "audio" and any(not entry_passed(entry) for entry in summary):
            print("Audio not attempted: model/phase gate did not complete", flush=True)
            break
        for rate in args.rate or (44100, 48000):
            base = f"{scope}-{rate}"
            first = output / (base + "-first")
            repeat = output / (base + "-repeat")
            runs = [run_case(executable, path, rate, scope, args.timeout, args.entry_profile,
                             args.implementation) for path in (first, repeat)]
            comparison = compare_captures(first, repeat)
            entry = {"case": base, "runs": runs, "repeat": comparison,
                     "uiNaNClean": all(run["uiNaNClean"] for run in runs)}
            if args.reference is not None:
                entry["reference"] = compare_captures(first, args.reference.resolve() / (base + "-first"))
            summary.append(entry)
            print(base, json.dumps({"completed": [run["completed"] for run in runs], "repeat": comparison,
                                    "launchNaNCounts": [len(run["launchNaNDiagnostics"]) for run in runs],
                                    "uiNaNClean": entry["uiNaNClean"]}), flush=True)
    write_new(output / "summary.json", summary)
    passed = all(entry_passed(entry) for entry in summary)
    write_new(output / "acceptance.json", {
        "commandProtocolPassed": passed, "uiNaNClean": all(entry["uiNaNClean"] for entry in summary),
        "scope": "Exact state/work/phase/audio acceptance is not a NaN-clean UI certificate",
        "nanRunCount": sum(not run["uiNaNClean"] for entry in summary for run in entry["runs"])})
    return 0 if passed else 1


try:
    import gdb
except ImportError:
    if __name__ == "__main__":
        raise SystemExit(main())
else:
    debugger_capture(gdb)
