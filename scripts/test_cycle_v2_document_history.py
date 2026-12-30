#!/usr/bin/env python3
"""Exercise Cycle's history API in a clean standalone automation session."""

import os
from pathlib import Path

from cycle_automation_support.session import Session


ROOT = Path(__file__).resolve().parents[1]


def invoke(client, command, **fields):
    result = client.command({"command": command, **fields})["result"]
    return result.get("data", {})


def check_history(writer, reader):
    methods = invoke(reader, "inspectSynthesisCapabilities")["documentHistory"]
    assert {"readDocumentEdits", "describeDocumentAt", "compareDocumentEdits"} <= set(methods)
    invoke(writer, "openGraph", path=str(ROOT / "cycle-v2/content/presets/ooh-aah.cyclegraph"))
    start = invoke(reader, "readDocumentEdits")
    epoch = start["epoch"]
    cursor = start["through"]

    def edit(wet):
        invoke(writer, "setNodeParameter", nodeId="delay", parameterId="wet", label="Wet", value=wet)

    def poll(client, after=cursor, **options):
        return invoke(client, "readDocumentEdits", epoch=epoch, after=after, **options)

    edit("0.83")
    first = poll(reader)
    assert len(first["events"]) == 1
    invoke(writer, "undo")
    invoke(writer, "redo")
    invoke(writer, "undo")
    page = poll(reader, limit=2)
    assert page["hasMore"]
    edit("0.42")
    assert poll(reader, through=first["through"]) == first
    branch = poll(writer)
    assert poll(reader) == branch
    events = branch["events"]
    assert [e["operation"] for e in events] == ["edit", "undo", "redo", "undo", "edit"]
    rest = poll(reader, after=page["next"], through=page["through"], limit=2)
    assert not rest["hasMore"] and rest["next"] == page["through"]
    assert page["events"] + rest["events"] == events[:4]
    assert poll(reader, after=rest["next"])["events"] == events[4:]
    assert all(e["of"] == events[0]["seq"] for e in events[1:4])
    assert events[0]["before"] == events[-1]["before"] == start["head"]
    assert first["head"] == events[2]["after"]
    abandoned = invoke(reader, "describeDocumentAt", epoch=epoch, point=first["head"])["document"]
    delay = next(n for n in abandoned["nodes"] if n["id"] == "delay")
    assert delay["parameters"]["wet"] == 0.83
    diff = invoke(reader, "compareDocumentEdits", epoch=epoch, before=first["head"], after=branch["head"])
    assert len(diff["changes"]) == 1
    row = diff["changes"][0]
    assert (row["owner"], row["field"], row["before"], row["after"]) == ("delay", "wet", 0.83, 0.42)
    assert poll(writer) == branch
    print("Two readers verified five events, frozen pagination and the abandoned delay setting.")


if __name__ == "__main__":
    if os.environ.get("CYCLE_AUTOMATION_SCOPED") != "1":
        raise SystemExit("Run via scripts/cycle_automation.py exec --product cycle-v2 --clean -- python3 " + __file__)
    path = os.environ["CYCLE_AGENT_SESSION"]
    with Session(path, timeout=120) as writer, Session(path, timeout=120) as reader:
        check_history(writer, reader)
