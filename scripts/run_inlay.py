#!/usr/bin/env python3
"""Open the workspace's Inlay VST3 in a new Strata window on macOS."""

import subprocess
import time

from cycle_automation_support.lifecycle import strata_sessions
from cycle_automation_support.profiles import ROOT
from cycle_automation_support.session import Session

BUILD = ROOT / "build/plugin-release"
HOST = BUILD / "daw/AmaranthDaw_artefacts/Release/Strata.app/Contents/MacOS/Strata"
INLAY = BUILD / "inlay/Inlay.vst3"


def wait_for(description, poll):
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        result = poll()
        if result:
            return result
        time.sleep(.05)
    raise TimeoutError(f"Timed out waiting for {description}")


def open_inlay(session):
    def call(op, **args):
        return session.command(dict(type=op, **args))["result"].get("data")

    job = call("scanPlugins", path=str(INLAY))

    def scanned():
        scan = call("getScanStatus", jobId=job["jobId"])
        if scan["status"] == "running":
            return False
        if scan["status"] != "done" or not scan["found"]:
            raise RuntimeError(f"Cannot scan {INLAY}: {scan}")
        return True

    def loaded():
        project = call("inspectProject")
        if project["loading"]:
            return False
        if project["errors"]:
            raise RuntimeError(project["errors"])
        return True

    wait_for("Inlay scan", scanned)
    call("batch", commands=[
        dict(type="addTrack", trackId="inlay", name="Inlay"),
        dict(type="loadInstrument", trackId="inlay", plugin=str(INLAY)),
    ])
    wait_for("Inlay to load", loaded)
    call("openPluginEditor", trackId="inlay")


def main():
    if not HOST.is_file() or not INLAY.is_dir():
        raise SystemExit("Build the plugin-release Inlay and AmaranthDaw targets first.")
    child = subprocess.Popen([HOST, "--temporary-catalog"], cwd=ROOT)

    def discover():
        if child.poll() is not None:
            raise RuntimeError(f"Strata exited during launch ({child.returncode})")
        return strata_sessions(child.pid)

    try:
        host, = wait_for("Strata", discover)
        with Session(host["socket"]) as session:
            open_inlay(session)
    except Exception:
        if child.poll() is None:
            child.terminate()
            child.wait()
        raise
    print(f"Opened {INLAY} in Strata (PID {child.pid})", flush=True)
    return child.wait()


if __name__ == "__main__":
    raise SystemExit(main())
