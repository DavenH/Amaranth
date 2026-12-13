"""Cycle DSP benchmark and audio regression runner."""
import argparse
import datetime
import itertools
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from build import ROOT, TEMP, build, hardware, sha

try:
    import numpy as np
except ImportError:
    sys.exit("cycle-bench needs NumPy. Install with python3 -m pip install 'numpy>=1.24,<3'")
from analysis import anomalies, compare_times, errors, timing

FRAMES = 32768
REPEATS = 4
RATES = (44100, 48000, 96000)
BLOCKS = (16, 32, 64, 128, 256, 512, 1024, 2048)
SIGNALS = ("silence", "transients", "sustain", "automation", "preset")
PRESETS = ROOT / "cycle-v2/content/presets"


def inputs(directory, exe, preset, rate):
    t = np.arange(FRAMES)
    tone = np.sin(2 * np.pi * 220 * t / rate)
    for name in SIGNALS:
        path = directory / f"{rate}-{name}"
        if name == "preset":
            subprocess.run([exe, "render", preset, str(rate), str(FRAMES), path], check=True)
            pcm = np.fromfile(path, np.float32)
            if pcm.size != 2 * FRAMES or not np.isfinite(pcm).all() or not pcm.any():
                raise ValueError(f"Invalid or silent preset input at {rate} Hz")
        else:
            level = {"silence": 0, "transients": np.where(t % 4096 < 384, 1, 0.01),
                     "sustain": 0.8, "automation": 0.8}[name]
            np.array([tone * level, -0.37 * tone * level], dtype=np.float32).tofile(path)
        yield (rate, name), sha(path)


def execute(directory, exe, processor, cases, label, capture):
    commands = []
    for rate, name, block in cases:
        dest = f"{label}-{rate}-{name}-{block}" if capture else "-"
        commands.append(f"{rate} {FRAMES} {block} {int(name == 'automation')} {REPEATS} {rate}-{name} {dest}\n")
    result = subprocess.run([exe, processor], cwd=directory, input="".join(commands),
                            text=True, stdout=subprocess.PIPE, check=True)
    lines = result.stdout.splitlines()
    if len(lines) != len(cases):
        raise ValueError("Incomplete benchmark output")
    for case, line in zip(cases, lines):
        elapsed, calls, alloc, frees, locks, waits = map(int, line.split())
        if calls != FRAMES // case[2] or elapsed <= 0:
            raise ValueError("Invalid processing count or timing")
        operations = dict(calls=calls, allocations=alloc, deallocations=frees)
        if sys.platform == "darwin":
            operations.update(locks=locks, waits=waits)
        yield case, elapsed / (REPEATS * calls), operations


def measure(directory, binaries, args, cases):
    samples = {key: {case: [] for case in cases} for key in binaries}
    counts = {key: {} for key in binaries}
    for index in range(args.runs):
        order = list(binaries)[::1 if index % 2 == 0 else -1]
        for key in order:
            for case, ns, ops in execute(directory, binaries[key], args.processor, cases, key, index == 0):
                samples[key][case].append(ns)
                prior = counts[key].setdefault(case, ops)
                for operation, value in ops.items():
                    prior[operation] = max(value, prior[operation])
    return samples, counts


def assess(row, tolerance):
    failures = []
    for key in ("candidate", "reference"):
        if key not in row:
            continue
        data = row[key]
        if any(data["anomalies"].values()):
            failures.append(key + " invalid samples")
        if key == "candidate" and any(v for k, v in data["operations"].items() if k != "calls"):
            failures.append("realtime operation")
        if data["partition"] is None or max(data["partition"]["peak"]) > tolerance:
            failures.append(key + " block dependence")
    if "reference" in row and (row["error"] is None or max(row["error"]["peak"]) > tolerance):
        failures.append("audio mismatch")
    return failures


def suite(directory, binaries, args):
    rates = [48000] if args.quick else RATES
    blocks = [32, 256] if args.quick else BLOCKS
    hashes = dict(item for rate in rates for item in inputs(directory, binaries["candidate"], args.preset, rate))
    cases = list(itertools.product(rates, SIGNALS, blocks))
    samples, counts = measure(directory, binaries, args, cases)
    for case in cases:
        rate, name, block = case
        row = dict(rate=rate, signal=name, block=block, inputSha256=hashes[rate, name])
        captures = {}
        for key in binaries:
            def read(size):
                return np.fromfile(directory / f"{key}-{rate}-{name}-{size}", np.float32).reshape(2, FRAMES)
            pcm = captures[key] = read(block)
            row[key] = dict(**timing(samples[key][case], block), operations=counts[key][case],
                            anomalies=anomalies(pcm), partition=errors(pcm, read(blocks[-1])))
        if "reference" in binaries:
            row["error"] = errors(captures["candidate"], captures["reference"])
            row.update(compare_times(samples["candidate"][case], samples["reference"][case]))
        row["failures"] = assess(row, args.tolerance)
        yield row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("processor", choices=("compressor", "gain", "graph"))
    parser.add_argument("--trace", action="store_true", help="Record graph replay in Instruments")
    parser.add_argument("--voices", type=int, choices=range(1, 9))
    parser.add_argument("--compare", metavar="GIT_REV")
    parser.add_argument("--quick", action="store_true", help="48 kHz, 32 and 256 frames")
    parser.add_argument("--preset", type=Path)
    parser.add_argument("--runs", type=int, default=11)
    parser.add_argument("--tolerance", type=float, default=1e-6)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.runs < 1 or not np.isfinite(args.tolerance) or args.tolerance < 0:
        parser.error("Expected positive runs and finite nonnegative tolerance")
    if args.processor != "graph" and args.voices is not None:
        parser.error("--voices requires graph")
    args.voices = args.voices or 3
    if args.trace:
        if args.processor != "graph":
            parser.error("--trace requires graph")
        from instruments import developer_environment, record
        env = developer_environment()
    TEMP.mkdir(exist_ok=True, parents=True)
    default = "acoustic-2.cyclegraph" if args.processor == "graph" else "acid-stab.cyclegraph"
    args.preset = (args.preset or PRESETS / default).resolve(strict=True)
    date = datetime.datetime.now(datetime.timezone.utc)
    report = dict(schema="cycle-bench.v1", utc=date.isoformat(), hardware=hardware(),
                  seed=42, processor=args.processor, preset=args.preset.name, presetSha256=sha(args.preset),
                  frames=FRAMES, repeats=REPEATS, runs=args.runs, tolerance=args.tolerance)
    binaries = {}
    binaries["candidate"], report["candidate"] = build()
    if args.compare:
        binaries["reference"], report["reference"] = build(args.compare)
        for field in ("compiler", "configuration", "flags"):
            if report["candidate"][field] != report["reference"][field]:
                parser.error(f"Build mismatch for {field}. See the CMake caches.")
    with tempfile.TemporaryDirectory(dir=TEMP) as directory:
        if args.processor == "graph":
            from graph import graph_case
            report["repeats"] = 1
            report["cases"] = [graph_case(Path(directory), binaries, args)]
        else:
            report["cases"] = list(suite(Path(directory), binaries, args))
    commit = report["candidate"]["commit"][:12]
    path = args.output or ROOT / ".context/bench-history" / f"{date:%Y%m%dT%H%M%S.%fZ}-{commit}-{args.processor}.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
    if args.trace:
        print(f"Benchmark saved to {path}. Starting Time Profiler.", flush=True)
        report["instruments"] = record(env, binaries["candidate"], args, path)
        path.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
    print("Hz    signal       block median µs   p95 µs ns/sample speedup")
    for row in report["cases"]:
        data = row["candidate"]
        ratio = f"{row['speedup']:.3f}x" if "speedup" in row else ""
        status = " ".join(row["failures"]) or ("slower" if row.get("warning") else "")
        print(f"{row['rate']} {row['signal']:12} {row['block']:5} {data['medianUs']:9.3f} "
              f"{data['p95Us']:8.3f} {data['nsPerSample']:9.3f} {ratio:>7} {status}")
    if args.processor == "graph":
        row = report["cases"][0]
        print(f"Maximum absolute replay variation {row['candidate']['maxReplayPeak']:.6g}")
        print(f"Sampled node timing overhead vs stages {row['nodeOverheadPercent']:+.2f}%")
        nodes = row["candidate"]["telemetry"]["nodePerformance"]
        print(f"{nodes['sampledBlocks']} sampled blocks, {nodes['omittedCalls']} omitted calls")
        print("Step Node                      µs/block  % node time  calls/block")
        for n in sorted(nodes["nodes"], key=lambda n: -n["microsecondsPerBlock"]):
            print(f"{n['step']:4} {n['kind']:24} {n['microsecondsPerBlock']:9.3f} "
                  f"{n['percentOfNodeTime']:12.2f} {n['callsPerBlock']:12.2f}")
    if args.compare:
        peaks = [max(row["error"]["peak"]) for row in report["cases"] if row["error"]]
        if peaks:
            print(f"Maximum absolute reference error {max(peaks):.6g}")
    print(path)
    return int(any(row["failures"] for row in report["cases"]))


if __name__ == "__main__":
    sys.exit(main())
