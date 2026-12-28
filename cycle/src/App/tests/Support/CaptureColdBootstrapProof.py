#!/usr/bin/env python3
"""Freeze actual MainAppWindow cold state without dispatch, activation, or reference writes."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

import CapturePresetPreparationProof as preparation


def capture(executable, output):
    output.mkdir()
    (output / "home").mkdir()
    (output / "config").mkdir()
    environment = {key: value for key, value in os.environ.items()
                   if not key.startswith("AMARANTH_") and not key.startswith("CYCLE_AGENT_")}
    environment.update({"HOME": str(output / "home"), "XDG_CONFIG_HOME": str(output / "config"),
                        "AMARANTH_PRESET_PREPARATION_RUN": str(output),
                        "AMARANTH_PRESET_PREPARATION_OUTPUT": str(output / "observations"),
                        "AMARANTH_PRESET_PREPARATION_DEBUGGER": "1"})
    script = Path(preparation.__file__).resolve()
    command = ["gdb", "--batch", "--nx", "-ex", "source " + str(script), "--args",
               str(executable), "[cold-bootstrap-original]"]
    with (output / "launch.log").open("x") as log:
        result = subprocess.run(command, env=environment, stdout=log, stderr=subprocess.STDOUT, timeout=120)
    debugger = json.loads((output / "debugger-result.json").read_text())
    completion = json.loads((output / "observations/proof-complete.json").read_text())
    events = [json.loads(line) for line in (output / "phases.jsonl").read_text().splitlines()]
    assert result.returncode == 0 and debugger["exitCode"] == 0, debugger
    assert not debugger["errors"] and debugger["deviceSuppressionWrites"] == 1, debugger
    assert completion["runtimeAssertionLines"] == 0, completion
    assert not any(event.get("label") in ("host/select", "source/drain", "document/open")
                   for event in events), events
    return {"exitCode": result.returncode, "debugger": debugger, "completion": completion}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    executable = args.executable.resolve()
    output = args.output.resolve()
    assert executable.is_file() and not output.exists()
    assert os.environ.get("DISPLAY") and not os.environ.get("CYCLE_PANEL_ABLATE")
    root = Path(__file__).resolve().parents[5]
    production = {str(path.relative_to(root)): hashlib.sha256(path.read_bytes()).hexdigest()
                  for tree in (root / "cycle/src", root / "lib/src") for path in tree.rglob("*")
                  if path.suffix in (".cpp", ".h") and "tests" not in path.parts}
    result = capture(executable, output)
    result["sourceHashes"] = production
    result["executableSha256"] = hashlib.sha256(executable.read_bytes()).hexdigest()
    result["revision"] = subprocess.check_output(["git", "--no-pager", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    result["boundary"] = "Actual MainAppWindow return before dispatch, preset open, host prepare, or processor selection"
    (output / "provenance.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps({"complete": True, "output": str(output)}, indent=2))


if __name__ == "__main__":
    main()
