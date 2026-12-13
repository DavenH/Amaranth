"""Replay a prepared graph with controlled telemetry and identical MIDI."""
import json
import subprocess
import sys
import numpy as np

from analysis import anomalies, compare_times, errors, timing


def run(directory, exe, args, mode):
    dest = directory / "graph.pcm"
    subprocess.run([exe, "graph", args.preset, str(args.voices), mode, dest], check=True)
    metrics = json.loads((directory / "graph.pcm.json").read_text())
    pcm = np.fromfile(dest, np.float32).reshape(2, 32768)
    return metrics, pcm


def graph_case(directory, binaries, args):
    modes = [(key, "off") for key in binaries] + [("candidate", "stages"), ("candidate", "sampled")]
    if "reference" in binaries:
        modes.append(("reference", "sampled"))
    times = {pair: [] for pair in modes}
    row = dict(rate=48000, signal="graph", block=256, voices=args.voices, failures=[])
    captures = {}
    replay_peak = dict.fromkeys(binaries, 0.0)
    operations = {key: {} for key in binaries}
    for index in range(args.runs):
        for key, mode in modes[::1 if index % 2 == 0 else -1]:
            metrics, pcm = run(directory, binaries[key], args, mode)
            times[key, mode].append(metrics["nsPerBlock"])
            baseline = captures.setdefault(key, pcm)
            if any(anomalies(pcm).values()):
                row["failures"].append(f"{key} invalid samples in {mode}")
            elif np.isfinite(baseline).all():
                peak = float(np.max(np.abs(baseline.astype(float) - pcm)))
                replay_peak[key] = max(replay_peak[key], peak)
                if peak > args.tolerance:
                    row["failures"].append(f"{key} inconsistent replay in {mode}")
            if mode == "sampled":
                if metrics["callbackCount"] != 128 or metrics["telemetryDrops"]:
                    row["failures"].append(key + " incomplete telemetry")
                row[key] = dict(telemetry=metrics, anomalies=anomalies(pcm))
                for name, value in metrics["workload"].items():
                    if name.startswith("total"):
                        operations[key][name] = max(operations[key].get(name, 0), value)
            for name in ("allocations", "deallocations", "locks", "waits"):
                if name in metrics:
                    operations[key][name] = max(operations[key].get(name, 0), metrics[name])
                    if key == "candidate" and metrics[name]:
                        row["failures"].append(name)
    for key in binaries:
        row[key].update(timing(times[key, "off"], 256), operations=operations[key],
                        maxReplayPeak=replay_peak[key])
        if any(row[key]["anomalies"].values()) or not captures[key].any():
            row["failures"].append(key + " invalid or silent audio")
    if "reference" in binaries:
        row["error"] = errors(captures["candidate"], captures["reference"])
        if row["error"] is None or max(row["error"]["peak"]) > args.tolerance:
            row["failures"].append("audio mismatch")
        for name, count in operations["reference"].items():
            if operations["candidate"].get(name, sys.maxsize) > count:
                row["failures"].append(name + " regression")
        row.update(compare_times(times["candidate", "off"], times["reference", "off"]))
    row["failures"] = sorted(set(row["failures"]))
    row["instrumentation"] = {mode: timing(times["candidate", mode], 256)
                              for mode in ("off", "stages", "sampled")}
    overhead = compare_times(times["candidate", "sampled"], times["candidate", "stages"])
    row["nodeOverheadPercent"] = 100 * (1 / overhead["speedup"] - 1)
    row["nodeOverheadSlowdownP"] = overhead["slowdownP"]
    return row
