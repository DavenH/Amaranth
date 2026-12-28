#!/usr/bin/env python3
"""Supplement the frozen pre-cut oracle with one explicit, genuine initial MIDI CC."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess


ORIGINAL_EXECUTABLE_SHA256 = "4e8bad07a2b55186b7ce459e976bf03e79c88ee85782211e9b0156e7c2892a82"
ORIGINAL_TRACE_SHA256 = "b054d2f614836310aa139ac577cfd364730f70b8942e2fa6621061f4e6af0ce4"
INITIAL_MOD_WHEEL = 32


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_frozen_sources(checkpoint):
    verified = 0
    manifest = checkpoint / "original-sources.sha256"
    for line in manifest.read_text().splitlines():
        expected, name = line.split("  ", 1)
        frozen = None
        for prefix, directory in (("cycle/src/", "original-cycle-src"),
                                  ("lib/src/", "original-lib-src")):
            if name.startswith(prefix):
                frozen = checkpoint / directory / name[len(prefix):]
        if name == "cycle/CMakeLists.txt":
            frozen = checkpoint / "original-cycle-CMakeLists.txt"
        if frozen is not None:
            if sha256(frozen) != expected:
                raise RuntimeError(f"Frozen source changed: {frozen}")
            verified += 1
    return {"manifestSha256": sha256(manifest), "verifiedFrozenFiles": verified}


def capture(executable, output, profile, rate, repeat, provenance):
    key = f"Epiano2.cyc/{profile}/{rate}"
    raw = output / f"raw-{profile}-{rate}{'-repeat' if repeat else ''}.json"
    log = raw.with_suffix(".log")
    environment = os.environ.copy()
    environment.pop("AMARANTH_REAL_SOURCE_ORACLE", None)
    environment["AMARANTH_REAL_SOURCE_PRESETS"] = "Epiano2.cyc"
    environment["AMARANTH_REAL_SOURCE_CASE"] = key
    environment["AMARANTH_REAL_SOURCE_WRITE_ORACLE"] = str(raw)
    # Exact symbol invocation avoids GDB's incorrect virtual-member expression dispatch.
    commands = [
        "set pagination off",
        "break RealSourceTrace.cpp:163",
        "break RealSourceTrace.cpp:211",
        "run '[real-source-original]'",
        "call ((void (*)(Synthesizer*, int, int, int)) "
        "'Synthesizer::handleController(int, int, int)')(&source.synth, 1, 1, 32)",
        'printf "EXPLICIT_INITIAL_CC1=%0.9f\\n", source.modwRouteAction.value',
        "disable 1",
        "continue",
        # Finalize capture storage only, after every production processBlock has completed.
        "call ((void (*)(juce::MemoryOutputStream*)) "
        "'juce::MemoryOutputStream::flush()')(&stream)",
        'printf "FINALIZED_AUDIO_BYTES=%zu\\n", samples.size',
        "disable 2",
        "continue",
    ]
    command = ["gdb", "--batch", "--nx"]
    for entry in commands:
        command.extend(("-ex", entry))
    command.append(str(executable))
    result = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=60)
    transcript = result.stdout + result.stderr
    log.write_text(transcript)
    provenance.append({"case": key, "repeat": repeat, "command": command,
                       "raw": raw.name, "log": log.name})
    if (result.returncode != 0 or not raw.is_file()
            or "EXPLICIT_INITIAL_CC1=0.251968503" not in transcript
            or "FINALIZED_AUDIO_BYTES=1048576" not in transcript
            or "exited normally" not in transcript
            or "All tests passed" not in transcript):
        raise RuntimeError(f"Original capture failed; inspect {log}")
    captured = json.loads(raw.read_text())
    if set(captured) != {key}:
        raise RuntimeError(f"Unexpected captured cases in {raw}")
    print(f"Captured {'repeat' if repeat else 'original'} {key}", flush=True)
    return captured[key]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path, help="Existing empty evidence directory")
    args = parser.parse_args()
    executable = args.executable.resolve()
    output = args.output.resolve()
    if not output.is_dir() or any(output.iterdir()):
        parser.error("Output must be an existing empty directory; evidence is never overwritten")
    if sha256(executable) != ORIGINAL_EXECUTABLE_SHA256:
        parser.error("Executable is not the immutable pre-cut oracle")
    checkpoint = executable.parent
    if sha256(checkpoint / "original-trace.cpp") != ORIGINAL_TRACE_SHA256:
        parser.error("Frozen trace source does not match the breakpoint contract")
    manifest = verify_frozen_sources(checkpoint)
    manifest.update({
        "executableSha256": sha256(executable),
        "traceSourceSha256": ORIGINAL_TRACE_SHA256,
        "initialMidi": {"channel": 1, "controller": 1, "value": INITIAL_MOD_WHEEL},
        "boundary": "After original preparation and RNG reset, before original renderTrace",
        "captureFinalization": "Original stream.flush() before encoding; exactly 1048576 written audio bytes",
        "annotation": "Merged input.initialModWheel only; finalized raw captures and all trace data unchanged",
        "scope": "Supplementary capture from frozen pre-cut executable, not cold-start determinism",
        "captures": [],
    })
    merged = {}
    repeated = {}
    for profile in ("filter", "unison"):
        for rate in (44100, 48000):
            original = capture(executable, output, profile, rate, False, manifest["captures"])
            repeat = capture(executable, output, profile, rate, True, manifest["captures"])
            if original != repeat:
                raise RuntimeError(f"Original is not deterministic: {profile}/{rate}; raw evidence retained")
            for case in (original, repeat):
                case["input"]["initialModWheel"] = INITIAL_MOD_WHEEL
            key = f"Epiano2.cyc/{profile}/{rate}"
            merged[key] = original
            repeated[key] = repeat
    for name, data in (("original-cc.json", merged), ("original-cc-repeat.json", repeated)):
        path = output / name
        path.write_text(json.dumps(data, indent=2) + "\n")
        manifest[name] = sha256(path)
    (output / "provenance.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps({key: manifest[key] for key in ("original-cc.json", "original-cc-repeat.json")}))


if __name__ == "__main__":
    main()
