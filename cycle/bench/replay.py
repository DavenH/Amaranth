"""Run paired Cycle 1 offline voice benchmarks and compare planar float PCM."""
import argparse
import array
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
DEFAULT = ROOT / "build/standalone-release/cycle/Cycle1Bench"


def run(binary, args, mode, pcm):
    result = subprocess.run([binary, args.preset, str(args.block), str(args.voices), mode, pcm],
                            capture_output=True, text=True, check=True)
    rows = list(csv.DictReader(io.StringIO(result.stdout)))
    if len(rows) != 768 or rows[0]["phase"] != "cold" or pcm.stat().st_size != len(rows) * args.block * 8:
        raise ValueError("Incomplete Cycle 1 replay")
    return rows


def summarize(runs, block):
    summary = {}
    for phase in ("cold", "sustain", "repeat", "change", "all"):
        times = sorted(float(row["us"]) for rows in runs for row in rows
                       if phase == "all" or row["phase"] == phase)
        summary[phase] = dict(count=len(times), mean_us=statistics.mean(times),
                              median_us=statistics.median(times), p99_us=times[math.ceil(.99 * len(times)) - 1],
                              max_us=max(times), misses=sum(t > block * 1e6 / 48000 for t in times))
    return summary


def compare(args):
    binaries = {"current": args.binary}
    if args.reference:
        binaries["reference"] = args.reference
    runs = {name: [] for name in binaries}
    report = dict(preset=str(args.preset), rate=48000, block=args.block, voices=args.voices,
                  preset_sha256=hashlib.sha256(args.preset.read_bytes()).hexdigest())
    with tempfile.TemporaryDirectory() as folder:
        pcm = Path(folder) / "audio.f32"
        baseline = None
        for index in range(args.pairs + 1):
            probe = index == 0
            for name in list(binaries)[::1 if index % 2 else -1]:
                rows = run(binaries[name], args, "probe" if probe else "timing", pcm)
                if probe:
                    report[name] = dict(binary=str(binaries[name]), peak_error=0,
                                        sha256=hashlib.sha256(binaries[name].read_bytes()).hexdigest())
                    report[name]["operations"] = {
                        key: sum(int(row[key]) for row in rows) for key in rows[0] if key not in ("us", "phase")}
                else:
                    runs[name].append(rows)
                audio = pcm.read_bytes()
                if baseline is None:
                    baseline = audio
                if audio != baseline:
                    peak = max(abs(x - y) for x, y in zip(array.array("f", baseline), array.array("f", audio)))
                    report[name]["peak_error"] = max(report[name]["peak_error"], peak)
    for name in runs:
        report[name]["times"] = summarize(runs[name], args.block)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("preset", type=Path)
    parser.add_argument("--binary", type=Path, default=DEFAULT)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--block", type=int, default=256)
    parser.add_argument("--voices", type=int, default=8)
    parser.add_argument("--pairs", type=int, default=5)
    options = parser.parse_args()
    if options.pairs < 1:
        parser.error("At least one measurement is required")
    result = compare(options)
    print(json.dumps(result, indent=2))
    if any(entry.get("peak_error", 0) > 1e-6 for entry in result.values() if isinstance(entry, dict)):
        raise SystemExit("PCM comparison failed (includes repeatability checks)")
