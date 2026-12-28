#!/usr/bin/env python3
"""Measure the two top-level factory libraries with the Release replay drivers."""
import argparse
import csv
import hashlib
import math
import os
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

from migrate_cycle_v1_preset_library import kebab_case

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/standalone-release"
LIBRARIES = {
    "v1": ("cycle/content/presets/*.cyc", BUILD / "cycle/Cycle1Bench"),
    "v2": ("cycle-v2/content/presets/*.cyclegraph", BUILD / "cycle-v2/CycleBench"),
}
PROBES = {f"note{n}": str(n) for n in (36, 48, 60, 72)}
PROBES.update(chord="48,55,60,64", stress="36,43,48,52,55,60,64,67")
RATE = 48000
HOLD = 480 * 256
FRAMES = 768 * 256
FIELDS = ["version", "preset", "key", "probe", "notes", "peak", "peak_dbfs", "peak_ms",
          "held_rms_dbfs", "max_200ms_rms_dbfs", "release_peak_dbfs", "over_frames",
          "status", "sha256"]


def db(value):
    return round(20 * math.log10(value), 5) if value > 0 else "-inf"


def measure(path):
    audio = np.fromfile(path, dtype="<f4").reshape(2, FRAMES)
    if not np.isfinite(audio).all():
        raise ValueError("nonfinite PCM")
    peaks = np.max(np.abs(audio), axis=0)
    peak = float(peaks.max())
    energy = np.mean(np.square(audio, dtype=np.float64), axis=0)
    # Use rolling 200 ms windows so the measurement is independent of attack alignment.
    width = RATE // 5
    integrated = np.cumsum(np.r_[0., energy])
    strongest = (integrated[width:] - integrated[:-width]).max() / width
    return dict(peak=peak, peak_dbfs=db(peak), peak_ms=round(peaks.argmax() * 1000 / RATE, 3),
                held_rms_dbfs=db(np.sqrt(energy[:HOLD].mean())),
                max_200ms_rms_dbfs=db(np.sqrt(strongest)), release_peak_dbfs=db(peaks[HOLD:].max()),
                over_frames=int(np.count_nonzero(peaks > 1)), status="ok" if peak else "silent")


def render(job):
    version, preset, probe, digest, directory = job
    notes = PROBES[probe]
    key = kebab_case(preset.stem) if version == "v1" else preset.stem
    row = dict(version=version, preset=preset.stem, key=key, probe=probe, notes=notes, sha256=digest)
    with tempfile.TemporaryDirectory(dir=directory) as work:
        pcm = Path(work) / "stereo.f32"
        cmd = [LIBRARIES[version][1], "levels", preset, notes, pcm]
        try:
            result = subprocess.run(cmd, cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                                    env=dict(os.environ, MallocNanoZone="0", VECLIB_MAXIMUM_THREADS="1"),
                                    timeout=60)
            if result.returncode:
                detail = result.stderr.decode(errors="replace").strip().splitlines()
                row["status"] = f"exit {result.returncode} " + (detail[-1][:180] if detail else "")
            else:
                row.update(measure(pcm))
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            row["status"] = str(error)
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--preset", action="append", help="Exact file stem, repeatable")
    args = parser.parse_args()
    temp = ROOT / ".context/tmp"
    temp.mkdir(parents=True, exist_ok=True)
    tasks = []
    for version, (pattern, binary) in LIBRARIES.items():
        if not binary.is_file():
            parser.error(f"Build {binary.name} with the standalone-release preset first")
        for preset in sorted(ROOT.glob(pattern)):
            if not args.preset or preset.stem in args.preset:
                digest = hashlib.sha256(preset.read_bytes()).hexdigest()
                tasks.extend((version, preset, probe, digest, temp) for probe in PROBES)
    if not tasks or args.jobs < 1:
        parser.error("Provide a matching preset and a positive job count")
    with args.output.open("w", newline="") as stream, ThreadPoolExecutor(args.jobs) as pool:
        writer = csv.DictWriter(stream, FIELDS)
        writer.writeheader()
        failures = 0
        for index, row in enumerate(pool.map(render, tasks), 1):
            writer.writerow(row)
            if row["status"] not in ("ok", "silent"):
                failures += 1
                print(row["version"], row["preset"], row["probe"], row["status"], flush=True)
            if index % 60 == 0 or index == len(tasks):
                stream.flush()
                print(f"{index}/{len(tasks)} renders, {failures} errors", flush=True)
    return int(failures > 0)


if __name__ == "__main__":
    raise SystemExit(main())
