#!/usr/bin/env python3
"""Read-only call counts for the real native multi-sample preparation contract."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys


def write_new(path, value):
    with path.open("x") as stream:
        json.dump(value, stream, indent=2)
        stream.write("\n")


def debugger_capture(gdb):
    directory = Path(os.environ["AMARANTH_PREPARATION_SAMPLES_RUN"])
    stream = (directory / "calls.jsonl").open("x")
    state = {"phase": "samples/setup", "exitCode": None, "errors": []}
    identities = {}

    def emit(event):
        if not stream.closed:
            stream.write(json.dumps(dict(event, phase=state["phase"])) + "\n")
            stream.flush()

    class Marker(gdb.Breakpoint):
        def stop(self):
            state["phase"] = gdb.parse_and_eval("phase").string()
            emit({"edge": "marker"})
            return False

    class Called(gdb.Breakpoint):
        def __init__(self, label, location):
            super().__init__(location, internal=True)
            self.label = label

        def stop(self):
            try:
                frame = gdb.newest_frame()
                caller = frame
                within_service = False
                while caller is not None:
                    if (caller.name() or "").partition("(")[0] == "CyclePresetPreparation::prepareSamplePitchPeriods":
                        within_service = True
                    caller = caller.older()
                event = {"edge": "enter", "label": self.label, "withinService": within_service}
                if self.label == "periods":
                    pointer = int(frame.read_var("this"))
                    event["sample"] = identities.setdefault(pointer, len(identities) + 1)
                    event["rasterizerType"] = str(frame.read_var("rasterizer").type)
                emit(event)
                return False
            except Exception as error:
                state["errors"].append(str(error))
                return True

    def exited(event):
        state["exitCode"] = getattr(event, "exit_code", None)

    def locations(symbol):
        _, decoded = gdb.decode_line(symbol)
        result = []
        for location in decoded or []:
            block = gdb.block_for_pc(location.pc)
            body = [entry for entry in location.symtab.linetable()
                    if block.start <= entry.pc < block.end and entry.line > location.line]
            if not body:
                raise RuntimeError(f"No post-prologue observation point for {symbol}")
            line = min(body, key=lambda entry: entry.pc).line
            result.append(f"{location.symtab.fullname()}:{line}")
        return list(dict.fromkeys(result))

    gdb.execute("set pagination off")
    gdb.execute("set confirm off")
    gdb.events.exited.connect(exited)
    try:
        source = Path(__file__).resolve().parents[1] / "TestCyclePresetPreparation.cpp"
        lines = [index for index, line in enumerate(source.read_text().splitlines(), 1)
                 if "std::atomic_signal_fence(std::memory_order_seq_cst);" in line]
        if len(lines) != 1:
            raise RuntimeError("Cannot locate sample contract marker")
        Marker(f"{source}:{lines[0]}", internal=True)
        for label, symbol in (("periods", "PitchedSample::createPeriodsFromEnv"),
                              ("update", "Multisample::performUpdate")):
            for location in locations(symbol):
                Called(label, location)
        gdb.execute("run")
        if gdb.selected_inferior().pid:
            state["stoppedProgram"] = gdb.execute("info program", to_string=True)
            gdb.execute("thread apply all bt")
    except Exception as error:
        state["errors"].append(str(error))
        if gdb.selected_inferior().pid:
            gdb.execute("thread apply all bt")
    finally:
        gdb.events.exited.disconnect(exited)
        write_new(directory / "debugger-result.json", state)
        stream.close()


def validate(events):
    reference = [event for event in events if event.get("label") == "periods"
                 and event["phase"] == "samples/reference"]
    samples = {event["sample"] for event in reference}
    errors = []
    if len(reference) != 3 or len(samples) != 3 or any(event["withinService"] for event in reference):
        errors.append("Expected three distinct independent calls to the unchanged period generator")
    counts = {}
    for phase, period_count, update_count in (("samples/reference", 3, 0), ("samples/unloaded", 0, 0),
                                              ("samples/loaded-first", 3, 1),
                                              ("samples/loaded-repeat", 3, 1), ("samples/complete", 0, 0)):
        selected = [event for event in events if event["phase"] == phase and event["edge"] == "enter"]
        totals = Counter(event["label"] for event in selected)
        per_sample = Counter(event["sample"] for event in selected if event["label"] == "periods")
        counts[phase] = {"periodCalls": totals["periods"], "updateCalls": totals["update"],
                         "perSampleCalls": dict(per_sample)}
        if totals["periods"] != period_count or totals["update"] != update_count:
            errors.append(f"{phase}: expected {period_count} period calls and {update_count} updates, got {counts[phase]}")
        if phase.startswith("samples/loaded-"):
            if dict(per_sample) != dict.fromkeys(samples, 1) or any(not event["withinService"] for event in selected):
                errors.append(f"{phase}: each real sample and current update must be delegated exactly once")
        if any("FXRasterizer" not in event["rasterizerType"] for event in selected if event["label"] == "periods"):
            errors.append(f"{phase}: unexpected pitch rasterizer overload")
    return {"passed": not errors, "errors": errors, "counts": counts}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    executable = args.executable.resolve()
    directory = args.output.resolve()
    if not executable.is_file() or directory.exists():
        parser.error("Supply an existing binary and a new output directory")
    directory.mkdir(parents=True)
    environment = dict(os.environ, AMARANTH_PREPARATION_SAMPLES_RUN=str(directory))
    environment.pop("DISPLAY", None)
    environment.pop("WAYLAND_DISPLAY", None)
    command = ["gdb", "--batch", "--nx", "-ex", "source " + str(Path(__file__).resolve()),
               "--args", str(executable), "[preset-preparation][samples]"]
    timed_out = False
    with (directory / "launch.log").open("x") as log:
        with subprocess.Popen(command, env=environment, stdout=log, stderr=subprocess.STDOUT,
                              start_new_session=True) as process:
            try:
                process.wait(timeout=90)
            except subprocess.TimeoutExpired:
                timed_out = True
                os.killpg(process.pid, signal.SIGINT)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait()
            status = process.returncode
    events = [json.loads(line) for line in (directory / "calls.jsonl").read_text().splitlines()]
    debugger = json.loads((directory / "debugger-result.json").read_text())
    verdict = validate(events)
    log = (directory / "launch.log").read_text(errors="replace")
    passed = (status == 0 and not timed_out and debugger["exitCode"] == 0 and not debugger["errors"]
              and verdict["passed"] and "Assertion failure" not in log and "FAILED:" not in log)
    root = Path(__file__).resolve().parents[5]
    generator = root / "lib/src/Audio/PitchedSample.cpp"
    write_new(directory / "result.json", {"passed": passed, "counts": verdict, "debugger": debugger,
              "timedOut": timed_out, "executableSha256": hashlib.sha256(executable.read_bytes()).hexdigest(),
              "generatorSha256": hashlib.sha256(generator.read_bytes()).hexdigest(),
              "scope": "Exact C++ periods/offsets plus read-only actual invocation/update counts; no debugger writes"})
    print(json.dumps({"passed": passed, "counts": verdict}, indent=2))
    return 0 if passed else 1


try:
    import gdb
except ImportError:
    if __name__ == "__main__":
        raise SystemExit(main())
else:
    debugger_capture(gdb)
