#!/usr/bin/env python3
"""Compare complete cold captures; only isolated HOME prefixes are normalized."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path


SNAPSHOTS = ("boot-cold-state.json", "boot-uncommanded-defaults.json",
             "boot-work-before-observers.json")


def read_capture(directory, name):
    text = (directory / "observations" / name).read_text()
    return json.loads(text.replace(str(directory / "home"), "<ISOLATED_HOME>"))


def check_capture(directory):
    provenance = json.loads((directory / "provenance.json").read_text())
    assert provenance["completion"]["complete"]
    assert provenance["completion"]["meshDiagnosticsEnabled"]
    assert provenance["completion"]["runtimeAssertionLines"] == 0
    assert provenance["debugger"]["exitCode"] == 0
    assert not provenance["debugger"]["errors"]
    events = [json.loads(line) for line in (directory / "phases.jsonl").read_text().splitlines()]
    counts = Counter(event.get("label") for event in events if event.get("edge") == "enter")
    assert counts["source/init"] == 1
    assert counts["boot/repository-init"] == 1
    assert all(counts[name] == 0 for name in ("source/drain", "document/open", "host/select", "host/prepare"))
    return dict(counts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", required=True, type=Path)
    parser.add_argument("--actual", required=True, type=Path)
    args = parser.parse_args()
    reference, actual = args.reference.resolve(), args.actual.resolve()
    assert reference != actual
    result = {"reference": str(reference), "actual": str(actual), "snapshots": {}}
    for directory in (reference, actual):
        result[str(directory)] = check_capture(directory)
    for name in SNAPSHOTS:
        assert read_capture(reference, name) == read_capture(actual, name), name
        result["snapshots"][name] = {
            "equalAfterHomeNormalization": True,
            "referenceSha256": hashlib.sha256((reference / "observations" / name).read_bytes()).hexdigest(),
            "actualSha256": hashlib.sha256((actual / "observations" / name).read_bytes()).hexdigest()}
    state = read_capture(actual, "boot-cold-state.json")
    assert len(state["groups"]) == 11
    assert sum(len(group["layers"]) for group in state["groups"]) == 10
    assert not state["groups"][7]["layers"] and state["groups"][7]["type"] == 2
    assert len(state["groups"][8]["layers"]) == 1 and state["groups"][8]["type"] == 0
    assert all(value == 0 for value in read_capture(actual, "boot-work-before-observers.json").values())
    result["completeColdParity"] = True
    result["normalization"] = "Only each capture's isolated HOME prefix; no numeric, ordering, geometry, or policy tolerance"
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
