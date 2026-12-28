#!/usr/bin/env python3
"""Capture genuine pre-extraction morph output in fresh, isolated processes."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess


CASES = (
    "defaults", "codecs", "migrations", "positions-depths", "flags", "quiet-live",
    "async", "graphic-scratch", "multisample-ranges", "yellow-cost", "movement-cost",
    "audio/filter/44100", "audio/filter/48000", "audio/unison/44100", "audio/unison/48000",
)

GDB_OBSERVER = r'''
import gdb
import json
import os

records = []
errors = []
phase = "unmarked"
exit_status = 1
output = os.environ["AMARANTH_MORPH_DOCUMENT_RANGES"]

def flush():
    with open(output, "w") as stream:
        json.dump({"records": records, "errors": errors}, stream, indent=2)
        stream.flush()

class Phase(gdb.Breakpoint):
    def stop(self):
        global phase
        try:
            # This breakpoint is at entry, before GCC has spilled the parameter.
            # Read the host ABI argument register, not an uninitialized stack home.
            architecture = gdb.newest_frame().architecture().name()
            if architecture != "i386:x86-64":
                raise RuntimeError("Range observer requires the recorded Linux x86-64 ABI: " + architecture)
            phase = gdb.parse_and_eval("$rdi").cast(gdb.lookup_type("char").pointer()).string()
        except Exception as error:
            errors.append("phase: " + str(error))
            flush()
        return False

class RangeReturn(gdb.FinishBreakpoint):
    def __init__(self, frame):
        super().__init__(frame, internal=True)
        self.notes = frame.read_var("noteRange")
        self.velocity = frame.read_var("velRange")
        self.phase = phase

    def stop(self):
        try:
            records.append({
                "phase": self.phase,
                "notes": [int(self.notes["start"]), int(self.notes["end"])],
                "velocity": [float(self.velocity["start"]), float(self.velocity["end"])],
            })
        except Exception as error:
            errors.append("range return: " + str(error))
        flush()
        return False

class RangeEntry(gdb.Breakpoint):
    def stop(self):
        try:
            RangeReturn(gdb.newest_frame())
        except Exception as error:
            errors.append("range entry: " + str(error))
            flush()
        return False

def exited(event):
    global exit_status
    exit_status = getattr(event, "exit_code", 1)
    flush()

gdb.execute("set pagination off")
gdb.execute("set confirm off")
gdb.execute("set print thread-events off")
Phase("amaranthMorphProofPhase", internal=True)
RangeEntry("Multisample::getModRanges", internal=True)
gdb.events.exited.connect(exited)
gdb.execute("run")
flush()
gdb.execute("quit " + str(exit_status if not errors else 91))
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def capture(binary, directory, name, reference, debugger):
    directory.mkdir(parents=True, exist_ok=False)
    home = directory / "home"
    home.mkdir()
    (home / "Documents").mkdir()
    work = directory / "work"
    work.mkdir()
    output = directory / "output.json"
    environment = os.environ.copy()
    environment.update({
        "HOME": str(home),
        "XDG_CONFIG_HOME": str(home / ".config"),
        "XDG_CACHE_HOME": str(home / ".cache"),
        "AMARANTH_MORPH_DOCUMENT_CASE": name,
        "AMARANTH_MORPH_DOCUMENT_OUTPUT": str(output),
        "AMARANTH_MORPH_DOCUMENT_WORK": str(work),
    })
    if reference is not None:
        environment["AMARANTH_MORPH_DOCUMENT_REFERENCE"] = str(reference)
    else:
        environment.pop("AMARANTH_MORPH_DOCUMENT_REFERENCE", None)
    command = [str(binary), "[morph-document-proof]"]
    range_output = None
    if debugger and name == "multisample-ranges":
        observer = directory / "range-observer.py"
        observer.write_text(GDB_OBSERVER)
        range_output = directory / "private-range-returns.json"
        environment["AMARANTH_MORPH_DOCUMENT_RANGES"] = str(range_output)
        command = ["gdb", "--batch", "--quiet", "-x", str(observer), "--args"] + command
    log = directory / "capture.log"
    with log.open("w") as stream:
        process = subprocess.run(command, env=environment, stdout=stream,
                                 stderr=subprocess.STDOUT, timeout=90, check=False)
    text = log.read_text(errors="replace")
    diagnostics = [line for line in text.splitlines()
                   if "Assertion failure" in line or "contains NaN" in line]
    result = {"case": name, "exitCode": process.returncode,
              "diagnostics": diagnostics, "command": command}
    (directory / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    if process.returncode != 0 or diagnostics:
        raise RuntimeError(f"Capture failed: {name}: exit={process.returncode}; inspect {log}")
    if not output.is_file():
        raise RuntimeError(f"No capture output: {output}")
    payload = json.loads(output.read_text())
    if set(payload) != {name}:
        raise RuntimeError(f"Unexpected selected-case output: {name}")
    if range_output is not None:
        ranges = json.loads(range_output.read_text())
        phases = [record["phase"] for record in ranges["records"]]
        if ranges["errors"] or phases != [f"range-mask-{mask}" for mask in range(8)]:
            raise RuntimeError(f"Incomplete genuine range observation: {range_output}")
        result["privateRangeReturns"] = ranges["records"]
    if "All tests passed" not in text or "SKIPPED" in text:
        raise RuntimeError(f"No positive assertion result: {log}")
    result["assertionSummary"] = next(line for line in text.splitlines() if "All tests passed" in line)
    result["payloadSha256"] = sha256(output)
    waves = {wave.name: sha256(wave) for wave in sorted(work.glob("*.wav"))}
    if waves:
        result["waveFilesSha256"] = waves
    (directory / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    print(name, result["assertionSummary"], flush=True)
    return payload[name], result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--approved-model-intent", type=Path)
    parser.add_argument("--case", choices=CASES, action="append")
    parser.add_argument("--no-debugger", action="store_true")
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    destination = args.output.resolve()
    destination.mkdir(parents=True, exist_ok=False)
    reference = args.reference.resolve(strict=True) if args.reference else None
    if args.approved_model_intent:
        approved = args.approved_model_intent.resolve(strict=True)
        if reference is None or json.loads(approved.read_text())["originalCorpusSha256"] != sha256(reference):
            raise RuntimeError("Approved model intent does not name this immutable original corpus")
        os.environ["AMARANTH_MORPH_DOCUMENT_APPROVED"] = str(approved)
    corpus = {}
    runs = []
    for name in args.case or CASES:
        value, result = capture(binary, destination / name.replace("/", "-"), name,
                                reference, not args.no_debugger)
        corpus[name] = value
        runs.append(result)
    output = destination / "corpus.json"
    output.write_text(json.dumps(corpus, indent=2) + "\n")
    (destination / "capture-manifest.json").write_text(json.dumps({
        "binary": str(binary), "binarySha256": sha256(binary),
        "corpusSha256": sha256(output), "runs": runs,
        "profile": "Actual original CycleTestHarness, original Document/panel/callers; standard preset-load UI propagation suppression; no production algorithm replacements",
        "scope": "Does not certify scheduled startup or concurrent original Slider reads/writes; prepared VisualDsp scratch-grid output is recorded separately from explicit policy inputs and empty-grid fallback",
    }, indent=2) + "\n")


if __name__ == "__main__":
    main()
