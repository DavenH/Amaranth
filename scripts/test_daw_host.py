#!/usr/bin/env python3
"""Exercise real instrument hosting in a disposable Amaranth DAW process per case."""

import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time
import zipfile

from cycle_automation_support.profiles import PRODUCTS, ROOT
from cycle_automation_support.session import Session


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def wait(read, ready):
    deadline = time.monotonic() + 90
    while time.monotonic() < deadline:
        value = read()
        if ready(value):
            return value
        time.sleep(0.05)
    raise TimeoutError("DAW job timed out")


def check_unison_programs(call):
    # The editor refreshes the spectrogram on preset load. Individual voices
    # can exceed the group slider's ten-voice limit (12 and 36 here).
    programs = call("listPrograms", trackId="lead")
    call("openPluginEditor", trackId="lead")
    for name in ("SnappySaw", "AngryLead", "Plucked", "SnappySaw"):
        index = programs.index(name)
        call("selectProgram", trackId="lead", index=index)
        info = call("inspectPlugin", trackId="lead")
        require(info["currentProgram"] == index, f"Failed to load {name}: {info}")
    call("closePluginEditor", trackId="lead")


def exercise(call, plugin, directory):
    def job(name, status, **args):
        token = call(name, **args)["jobId"]
        return wait(lambda: call(status, jobId=token), lambda data: data["status"] != "running")

    def ready():
        data = wait(lambda: call("inspectProject"), lambda data: not data["loading"])
        require(not data["errors"], data["errors"])
        return data

    scan = job("scanPlugins", "getScanStatus", path=str(plugin))
    require(scan["status"] == "done", scan)
    commands = [dict(type="setTrackGain", trackId="master", gain=-9)]
    for track, key in [("bass", 48), ("lead", 67)]:
        commands.extend([
            dict(type="addTrack", trackId=track, name=track.title()),
            dict(type="loadInstrument", trackId=track, plugin=str(plugin), slotId=track + "-slot"),
            dict(type="createClip", trackId=track, clipId=track + "-line", startBeat=0, lengthBeats=4,
                 notes=[dict(beat=i, pitch=key + offset, duration=0.75, velocity=96)
                        for i, offset in enumerate([0, 7, 3, 5])]),
            dict(type="createAutomationClip", trackId=track, clipId=track + "-mod", startBeat=0, lengthBeats=4,
                 cc=[dict(controller=1, beat=0, value=12), dict(controller=1, beat=3, value=110)]),
        ])
    call("batch", commands=commands)
    original = ready()["project"]
    require(call("inspectPlugin", trackId="bass")["slotId"] == "bass-slot", "Wrong instrument")
    call("batch", commands=[dict(type="setTempo", tempo=145),
                            dict(type="duplicateClip", clipId="bass-line", startBeat=1)], reject=True)
    require(ready()["project"] == original, "Rejected batch leaked an edit")
    call("batch", commands=[
        dict(type="editNotes", clipId="lead-line", edits=[dict(index=1, pitch=73)]),
        dict(type="editCCPoints", clipId="lead-mod", edits=[dict(index=0, value=35)]),
        dict(type="setTempo", tempo=145),
    ])
    line = call("inspectClip", clipId="lead-line")
    require(line["notes"][1]["pitch"] == 73 and line["notes"][1]["beat"] == 1
            and call("inspectCCLane", clipId="lead-mod")[0]["value"] == 35, "Partial event edit changed timing or wrong values")
    call("undo")
    require(ready()["project"] == original, "Event edits leaked into undo state")
    call("splitClip", clipId="lead-line", startBeat=2, newId="second")
    call("undo")
    require(ready()["project"] == original, "Split undo lost clip data")
    call("redo")
    require(call("inspectClip", clipId="second")["offset"] == 2, "Split offset lost")
    call("undo")
    programs = {}
    if plugin.name == "Cycle.vst3":
        check_unison_programs(call)
        for track, name in [("bass", "SimpleBass"), ("lead", "Plucked")]:
            index = call("listPrograms", trackId=track).index(name)
            call("selectProgram", trackId=track, index=index)
            programs[track] = index
    path = directory / "test.amr"
    call("selectClip", clipId="lead-line")
    require(ready()["modified"], "Missing dirty flag")
    call("saveProject", path=str(path))
    require(not ready()["modified"], "Save did not clear dirty flag")
    with zipfile.ZipFile(path) as archive:
        states = [name for name in archive.namelist() if name.startswith("states/")]
        require(len(states) == 2 and all(archive.read(name) for name in states), "Missing plugin states")
    for rate, block in [(48000, 512), (44100, 128)]:
        output = directory / f"mix-{rate}.wav"
        result = job("renderAudio", "getRenderStatus", path=str(output), sampleRate=rate,
                     blockSize=block, tailSeconds=0.25)
        require(result["status"] == "done", result)
        report = result["report"]
        require(report["peak"] > 0 and report["rms"] > 0 and report["nonFinite"] == 0
                and not report["errors"] and len(report["plugins"]) == 2, report)
        if programs:
            require(report["clipped"] == 0, report)
        require(report["duration"] == 2.25 and output.stat().st_size >= 2.25 * 8 * rate, "Short WAV")
        if rate == 48000:
            call("newProject")
            call("openProject", path=str(path))
            reopened = ready()
            require(reopened["project"] == original and reopened["selected"] == "lead-line",
                    "Project round trip changed the arrangement or selection")
            for track, index in programs.items():
                info = call("inspectPlugin", trackId=track)
                require(info["currentProgram"] == index, f"{track} program lost after reload: {info}")
    if programs:
        # MIDI 28 needs Cycle's largest FFT and crossfade tables. Isolate it
        # so the lead and subsequent bass notes cannot mask a silent voice.
        call("setSolo", trackId="bass", solo=True)
        call("editNotes", clipId="bass-line", edits=[dict(index=0, pitch=28)])
        low = job("renderAudio", "getRenderStatus", path=str(directory / "low.wav"),
                  sampleRate=48000, startBeat=0, endBeat=0.75, tailSeconds=0)
        require(low["status"] == "done" and low["report"]["rms"] > 0.001
                and low["report"]["nonFinite"] == 0, low)
    check_missing_plugin(call, path, directory)


def check_missing_plugin(call, path, directory):
    damaged = directory / "missing.amr"
    saved = directory / "recovered.amr"
    with zipfile.ZipFile(path) as source, zipfile.ZipFile(damaged, "w") as fixture:
        manifest = json.loads(source.read("manifest.json"))
        track = next(t for t in manifest["children"] if t["id"] == "bass")
        slot = next(s for s in track["children"] if s["kind"] == "instrument")
        slot["plugin"] = "unavailable"
        slot.pop("description")
        fixture.writestr("manifest.json", json.dumps(manifest))
        states = {s: source.read(s) for s in source.namelist() if s.startswith("states/")}
        for name, data in states.items():
            fixture.writestr(name, data)
    call("openProject", path=str(damaged))
    status = wait(lambda: call("inspectProject"), lambda data: not data["loading"])
    require(len(status["errors"]) == 1 and "unavailable" in status["errors"][0], status["errors"])
    call("saveProject", path=str(saved))
    with zipfile.ZipFile(saved) as restored:
        name = next(s for s in states if bytes.fromhex(Path(s).stem).decode() == slot["id"])
        require(restored.read(name) == states[name], "Missing plugin lost its state")


def run_case(plugin, directory):
    directory.mkdir(parents=True, exist_ok=True)
    replies = []
    with tempfile.TemporaryDirectory(prefix="daw-", dir="/tmp") as temp, (directory / "host.log").open("w") as log:
        sock = Path(temp) / "session"
        host = subprocess.Popen([str(PRODUCTS["daw"].executable), "--agent-session", str(sock), "--headless",
                                 "--temporary-catalog"],
                                cwd=ROOT, stdout=log, stderr=log)
        try:
            wait(lambda: host.poll() is not None or sock.is_socket(), bool)
            require(host.poll() is None, f"Host exited with {host.returncode}")
            with Session(sock, timeout=30) as session:
                def call(op, reject=False, **args):
                    response = session.command(dict(type=op, **args), require_ok=False)
                    replies.append(dict(command=op, **response))
                    require(response["ok"] != reject, response)
                    return response["result"].get("data")

                exercise(call, plugin, directory)
                call("quit")
            require(host.wait(15) == 0, "Host failed at shutdown")
        finally:
            if host.poll() is None:
                host.kill()
                host.wait()
            (directory / "report.json").write_text(json.dumps(replies, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plugins", nargs="*", type=Path, default=[ROOT / "build/plugin-debug/cycle/Cycle.vst3"])
    args = parser.parse_args()
    failed = False
    for index, plugin in enumerate(args.plugins):
        directory = ROOT / ".context/tmp/daw-tests" / str(index)
        try:
            run_case(plugin.resolve(), directory)
            print("PASS", plugin, directory)
        except Exception as error:
            failed = True
            print("FAIL", plugin, error, directory)
    raise SystemExit(int(failed))


if __name__ == "__main__":
    main()
