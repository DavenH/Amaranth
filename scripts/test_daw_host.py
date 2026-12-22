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
    commands = []
    for track, key in [("bass", 48), ("lead", 67)]:
        commands.extend([
            dict(type="addTrack", trackId=track, name=track.title()),
            dict(type="loadInstrument", trackId=track, plugin=str(plugin), slotId=track + "-slot"),
            dict(type="createClip", trackId=track, clipId=track + "-line", startBeat=0, lengthBeats=4,
                 notes=[dict(beat=i, pitch=key + offset, duration=0.75, velocity=96)
                        for i, offset in enumerate([0, 7, 3, 5])],
                 cc=[dict(controller=1, beat=0, value=12), dict(controller=1, beat=3, value=110)]),
        ])
    call("batch", commands=commands)
    original = ready()["project"]
    require(call("inspectPlugin", trackId="bass")["slotId"] == "bass-slot", "Wrong instrument")
    call("batch", commands=[dict(type="setTempo", tempo=145),
                            dict(type="duplicateClip", clipId="bass-line", startBeat=1)], reject=True)
    require(ready()["project"] == original, "Rejected batch leaked an edit")
    call("splitClip", clipId="lead-line", startBeat=2, newId="second")
    call("undo")
    require(ready()["project"] == original, "Split undo lost clip data")
    call("redo")
    require(call("inspectClip", clipId="second")["offset"] == 2, "Split offset lost")
    call("undo")
    path = directory / "test.amaranthdaw"
    call("saveProject", path=str(path))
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
        require(report["duration"] == 2.25 and output.stat().st_size >= 2.25 * 8 * rate, "Short WAV")
        if rate == 48000:
            call("newProject")
            call("openProject", path=str(path))
            require(ready()["project"] == original, "Project round trip changed the arrangement")


def run_case(plugin, directory):
    directory.mkdir(parents=True, exist_ok=True)
    replies = []
    with tempfile.TemporaryDirectory(prefix="daw-", dir="/tmp") as temp, (directory / "host.log").open("w") as log:
        sock = Path(temp) / "session"
        host = subprocess.Popen([str(PRODUCTS["daw"].executable), "--agent-session", str(sock), "--headless"],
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
                session.command({"command": "quit"}, require_ok=False)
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
