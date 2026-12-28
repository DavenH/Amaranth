#!/usr/bin/env python3
"""Run the real VST3 lifecycle host; exit-zero with a JUCE assertion is a failure."""

import argparse
import json
from pathlib import Path
import subprocess
import sys


FAILURE_MARKERS = (
    "JUCE Assertion failure", "ASSERT:", "ASSERT failure", "Segmentation fault",
    "Floating point exception", "AddressSanitizer", "ThreadSanitizer",
    "Timers cannot be stopped from another thread", "Timers cannot be started from another thread",
    "Cannot create children for a parent that is in a different thread",
    "Socket notifiers cannot be enabled or disabled from another thread",
    "Timers can only be used with threads started with QThread",
    "QBasicTimer can only be used with threads started with QThread",
    "QApplication was not created in the main() thread", "QQmlApplicationEngine failed to load component",
    "Cannot load the shared Qt Quick workbench", "Qt hosting editor failed", "QML failed",
)


def validate_native_report(result, plugin):
    if not isinstance(result, dict) or result.get("status") != "passed":
        raise ValueError("Native report must be an object with status 'passed'")
    checks = result.get("checks")
    if not isinstance(checks, dict) or not checks or any(
        not name.strip() or passed is not True for name, passed in checks.items()
    ):
        raise ValueError("Native report must contain named, boolean-true checks")
    if result.get("exceptions") != []:
        raise ValueError("Native report must contain an empty exceptions array")
    if result.get("plugin") != str(plugin):
        raise ValueError("Native report plugin does not match the requested plugin path")


def write_report(path, report):
    temporary = path.with_suffix(".json.tmp")
    try:
        temporary.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--plugin", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--repeat", type=int, default=3)
    args = parser.parse_args()
    if not 1 <= args.repeat <= 20:
        parser.error("--repeat must be between 1 and 20")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    path = output / "result.json"
    path.unlink(missing_ok=True)
    host = args.host.resolve(strict=True)
    plugin = args.plugin.resolve(strict=True)
    runs = []
    for index in range(1, args.repeat + 1):
        directory = output / f"run-{index}"
        directory.mkdir(exist_ok=True)
        native_report = directory / "result.json"
        native_report.unlink(missing_ok=True)
        log = directory / "host.log"
        entry = {"run": index, "status": "failed", "log": str(log)}
        try:
            with log.open("w") as stream:
                process = subprocess.run(
                    [str(host), "--plugin", str(plugin), "--output", str(directory)],
                    stdout=stream, stderr=subprocess.STDOUT, timeout=40,
                )
            text = log.read_text(errors="replace")
            failures = [line for line in text.splitlines()
                        if any(marker in line for marker in FAILURE_MARKERS)]
            result = json.loads(native_report.read_text()) if native_report.exists() else {}
            entry.update(returncode=process.returncode, findings=failures, nativeResult=result)
            validate_native_report(result, plugin)
            if process.returncode == 0 and not failures:
                entry["status"] = "passed"
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            entry["error"] = str(error)
        runs.append(entry)
        print(f"run {index}: {entry['status']} ({log})", flush=True)
        if entry["status"] != "passed":
            break
    passed = len(runs) == args.repeat and all(run["status"] == "passed" for run in runs)
    report = {"status": "passed" if passed else "failed", "requestedRuns": args.repeat,
              "runs": runs, "boundary": "Real VST3 loading and offline audio; not general DAW/unload proof"}
    write_report(path, report)
    print(f"{report['status']}: {path}")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
