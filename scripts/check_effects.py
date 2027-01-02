#!/usr/bin/env python3
"""Exercise the built VST3 bundles in Strata with an isolated plugin catalog."""

import argparse
import math
import subprocess
import tempfile
import time
from pathlib import Path

from cycle_automation_support.session import Session

ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "build/standalone-debug/daw/AmaranthDaw_artefacts/Debug/Strata.app/Contents/MacOS/Strata"
BUILD = ROOT / "build/plugin-debug"
ORIGINAL = ("Equalizer", "Distortion", "Delay", "Reverb", "Maximizer")
NAMES = ("Balance", "Ring Modulator", "Bitcrusher", "Equalizer", "Distortion", "Chorus", "Delay", "Reverb", "Maximizer")


def bundle(name):
    return BUILD / f"effects/VST3/Amaranth {name}.vst3"


def probe(name, *values):
    result = subprocess.run([HOST, "--probe-effect", bundle(name), "--temporary-catalog", *values],
                            check=True, timeout=40, text=True, stdout=subprocess.PIPE)
    print(name, *values, result.stdout, end="")
    channels = [dict((k, float(v)) for k, v in (item.split("=") for item in line.split()))
                for line in result.stdout.splitlines() if line.startswith("channel=")]
    assert len(channels) == 2
    return channels


def compact_responses():
    left, right = probe("Balance", "Pan=0.75")
    assert math.isclose(left["tone"], math.sqrt(0.5) / 2, abs_tol=0.001)
    assert math.isclose(left["tone"], right["tone"], abs_tol=0.001)
    ring, _ = probe("Ring Modulator", "Wet mix=1")
    assert math.isclose(ring["tone"], 0.5, abs_tol=0.001)
    held, _ = probe("Bitcrusher", "Wet mix=1", "Rate reduction=1")
    assert math.isclose(held["early"], math.sqrt(63 / 11999) * 127 / 128, abs_tol=0.001)
    for name in ("Ring Modulator", "Bitcrusher"):
        dry, _ = probe(name, "Wet mix=0")
        assert math.isclose(dry["tone"], math.sqrt(0.5), abs_tol=0.001)


def responses():
    compact_responses()
    coloured, _ = probe("Distortion")
    dry, _ = probe("Distortion", "Wet mix=0")
    assert math.isclose(dry["tone"], math.sqrt(0.5), abs_tol=0.001)
    assert 0 < coloured["tone"] < 0.8 * dry["tone"]
    left, right = probe("Chorus", "Center level=0", "Ducking=0")
    assert left["early"] > 0 and math.isclose(left["early"], right["early"], rel_tol=1e-5)
    assert left["late"] == right["late"] == 0
    left, right = probe("Delay", "Feedback=0.6")
    assert left["early"] < 1e-8 and math.isclose(left["tap"], 0.4, abs_tol=1e-5)
    assert math.isclose(right["repeat"], 0.108, abs_tol=1e-5)
    flat, _ = probe("Equalizer")
    boosted, _ = probe("Equalizer", "Gain 2=0.6666667")
    assert abs(flat["tone"] - math.sqrt(0.5)) < 0.001
    assert abs(20 * math.log10(boosted["tone"] / flat["tone"]) - 6) < 0.05
    room, _ = probe("Reverb")
    tail, _ = probe("Reverb", "Tail=1")
    noise, _ = probe("Reverb", "Noise seed=0.5")
    assert 0 < room["late"] < room["early"]
    assert tail["late"] > 3 * room["late"] and noise["tap"] != room["tap"]
    normal, other = probe("Maximizer")
    assert 0 < normal["tone"] < flat["tone"]
    assert math.isclose(normal["tone"], 2 * other["tone"], abs_tol=0.001)
    # Keep the detector below 0 dB and the signal clear of the final limiter.
    setup = ("Drive=0", "Mid makeup=0", "Mid threshold=0.7")
    straight, _ = probe("Maximizer", *setup)
    curved, _ = probe("Maximizer", *setup, "Mid bend X=0.75", "Mid bend Y=0.12")
    assert 0 < curved["tone"] < 0.98 * straight["tone"]
    driven, _ = probe("Maximizer", "Drive=1", "Ceiling=0.5")
    assert abs(driven["peak"] - 10 ** (-6 / 20)) < 0.0001


def render_chain(session, directory, incremental=False):
    def call(op, **args):
        return session.command(dict(type=op, **args))["result"].get("data")

    def wait(op="inspectProject", **args):
        deadline = time.monotonic() + 60
        while time.monotonic() < deadline:
            status = call(op, **args)
            if not status.get("loading") and status.get("status") != "running":
                assert not status.get("errors") and status.get("status") != "failed", status
                return status
            time.sleep(0.05)
        raise TimeoutError(op)

    # Replay the original five-insert dropout before Chorus joined the chain.
    names = ORIGINAL if incremental else NAMES
    patch = "OohAah" if incremental else "SimpleBass"
    synth = BUILD / "cycle/Cycle.vst3"
    for path in [synth, *map(bundle, names)]:
        job = call("scanPlugins", path=str(path))
        status = wait("getScanStatus", jobId=job["jobId"])
        assert status["status"] == "done"

    commands = [
        dict(type="addTrack", trackId="test"),
        dict(type="createClip", trackId="test", clipId="note", startBeat=0, lengthBeats=4,
             notes=[dict(beat=beat, pitch=60, duration=0.5, velocity=100) for beat in (0, 2)]),
        dict(type="loadInstrument", trackId="test", slotId="synth", plugin=str(synth)),
    ]
    inserts = [dict(type="addEffect", trackId="test", slotId=name, plugin=str(bundle(name)))
               for name in names]
    if not incremental:
        commands.extend(inserts)
    call("batch", commands=commands)
    wait()

    # Use the same source and headroom regardless of the instrument's startup patch.
    programs = call("listPrograms", trackId="test")
    call("selectProgram", trackId="test", index=programs.index(patch))
    if incremental:
        for insert in inserts:
            session.command(insert)
            wait()
    call("setTrackGain", trackId="test", gain=-9)

    def values(slot):
        return [p["value"] for p in call("listParameters", slotId=slot) if p["name"] != "Program"]

    for name in names:
        programs = call("listPrograms", slotId=name)
        assert 2 <= len(programs) <= 10 and len(set(programs)) == len(programs), programs
        before = values(name)
        call("selectProgram", slotId=name, index=2)
        selected = values(name)
        assert selected != before, name
        assert programs[2] in call("inspectSession")["undo"]
        call("undo")
        assert values(name) == before, name
        call("redo")
        assert values(name) == selected, name
        call("selectProgram", slotId=name, index=0)
        assert all(abs(a - b) < 0.001 for a, b in zip(before, values(name))), name
    params = call("listParameters", slotId="Equalizer")
    index = next(p["index"] for p in params if p["name"] == "Gain 2")
    call("setParameter", slotId="Equalizer", index=index, value=2 / 3)
    if "Chorus" in names:
        chorus = call("listPrograms", slotId="Chorus").index("Dense Ensemble")
        call("selectProgram", slotId="Chorus", index=chorus)
        expected_chorus = values("Chorus")
    call("selectProgram", slotId="Distortion", index=5)
    call("setParameter", slotId="Distortion", index=0, value=0.4)
    params = call("listParameters", slotId="Distortion")
    order = next(p["index"] for p in params if p["name"] == "IR first")
    assert params[order]["value"] == 0
    call("setParameter", slotId="Distortion", index=order, value=1)
    assert call("listParameters", slotId="Distortion")[order]["value"] == 1
    expected = values("Distortion")
    project = str(directory / "test.amr")
    call("saveProject", path=project)
    call("openProject", path=project)
    wait()
    assert abs(call("listParameters", slotId="Equalizer")[index]["value"] - 2 / 3) < 0.001
    assert all(abs(a - b) < 0.001 for a, b in zip(expected, values("Distortion")))
    if "Chorus" in names:
        assert values("Chorus") == expected_chorus
    assert call("inspectPlugin", slotId="Distortion")["latency"] == 65

    def render(rate, block, label):
        job = call("renderAudio", path=str(directory / f"{label}.wav"), sampleRate=rate,
                   blockSize=block, endBeat=4, tailSeconds=1)
        report = wait("getRenderStatus", jobId=job["jobId"])["report"]
        print(label, report)
        assert len(report["plugins"]) == 1 + len(names) and not report["errors"]
        assert report["nonFinite"] == report["clipped"] == 0 and 1.e-5 < report["rms"] < report["peak"] <= 1
        return report["rms"]

    render(44100, 128, "44100")
    wet = render(48000, 511, "48000")
    for name in names:
        call("bypassEffect", trackId="test", slotId=name, bypass=True)
    dry = render(48000, 511, "bypassed")
    assert not math.isclose(dry, wet, rel_tol=0.01)

    # VST3 latency notifications arrive asynchronously after a patch change.
    programs = call("listPrograms", trackId="test")
    for patch, frames in (("AcidStab", 54), ("Omnius", 62), ("FilterSquare", 0)):
        call("selectProgram", trackId="test", index=programs.index(patch))
        for _ in range(100):
            state = call("inspectPlugin", trackId="test")
            if state["latency"] == frames:
                break
            time.sleep(0.05)
        else:
            raise AssertionError((patch, frames, state))


def chain(incremental=False):
    with tempfile.TemporaryDirectory(dir="/tmp") as tmp:
        directory = Path(tmp)
        socket = directory / "test.sock"
        host = subprocess.Popen([HOST, "--headless", "--temporary-catalog", "--agent-session", socket],
                                cwd=ROOT)
        try:
            for _ in range(200):
                if socket.exists() or host.poll() is not None:
                    break
                time.sleep(0.05)
            with Session(socket, timeout=30) as session:
                render_chain(session, directory, incremental)
                session.command({"type": "quit"})
            code = host.wait(timeout=15)
            assert code == 0
        finally:
            if host.poll() is None:
                host.terminate()
                host.wait(timeout=15)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--chain", action="store_true", help="Also render Cycle through all nine inserts")
    parser.add_argument("--incremental", action="store_true",
                        help="Reload OohAah after adding the original five inserts separately")
    options = parser.parse_args()
    responses()
    if options.chain:
        chain()
    if options.incremental:
        chain(incremental=True)
