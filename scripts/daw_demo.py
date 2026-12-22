"""Shared setup for the DAW example projects."""

import time

from cycle_automation_support.profiles import ROOT

CYCLE = str(ROOT / "build/plugin-debug/cycle/Cycle.vst3")


def populate_instruments(session, commands, plugins, presets):
    def call(op, **kwargs):
        return session.command(dict(type=op, **kwargs), timeout=60)["result"]["data"]

    def wait(op, **kwargs):
        deadline = time.monotonic() + 120
        while time.monotonic() < deadline:
            state = call(op, **kwargs)
            if not state.get("loading") and state.get("status") != "running":
                if state.get("error") or state.get("errors"):
                    raise RuntimeError(state.get("error") or state.get("errors"))
                return
            time.sleep(.2)
        raise TimeoutError(op)

    if len(call("inspectProject")["project"]["children"]) > 1:
        raise ValueError("This demo needs an empty project")
    known = {p["path"] for p in call("listPlugins")["plugins"]}
    for path in plugins:
        if path not in known:
            wait("getScanStatus", **call("scanPlugins", path=path))
    call("batch", commands=commands)
    wait("inspectProject")
    for track, name in presets.items():
        programs = call("listPrograms", trackId=track)
        call("selectProgram", trackId=track, index=programs.index(name))
