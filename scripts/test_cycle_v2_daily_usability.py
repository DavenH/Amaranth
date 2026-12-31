#!/usr/bin/env python3
"""Verify native node menus and audition shortcuts.

Run with cycle_automation.py exec --product cycle-v2 --clean --foreground --
python3 scripts/test_cycle_v2_daily_usability.py after building the app.
"""
import json
import os
import subprocess
import time

from cycle_automation_support.lifecycle import compiled_helper
from cycle_automation_support.profiles import ROOT
from cycle_automation_support.session import Session


def main():
    pid = os.environ["CYCLE_APP_PID"]
    with Session(os.environ["CYCLE_AGENT_SESSION"], timeout=30) as session:
        def command(payload):
            return session.command(payload)["result"]["data"]

        subprocess.run([str(compiled_helper("launch_cycle_app.swift")), "--focus", pid], check=True)
        targets = command({"command": "inspectPointerTargets"})["targets"]
        bounds = next(t["screenBounds"] for t in targets if t["id"] == "canvas")
        x = round(bounds["x"] + bounds["width"] * 0.8)
        y = round(bounds["y"] + bounds["height"] * 0.85)
        before = command({"command": "snapshotState"})
        subprocess.run(["/opt/homebrew/bin/cliclick", f"rc:{x},{y}"], check=True)
        time.sleep(0.2)
        menu = command({"command": "snapshotState"})
        assert abs(menu["popupMenuTargetScreenX"] - x) <= 1, menu
        assert abs(menu["popupMenuTargetScreenY"] - y) <= 1, menu
        region = ",".join(str(round(bounds[k])) for k in ("x", "y", "width", "height"))
        subprocess.run(["screencapture", "-x", f"-R{region}", str(ROOT / ".context/node-creation-menu.png")], check=True)
        # Context is the first submenu; its first entry creates a Voice node.
        subprocess.run(["/opt/homebrew/bin/cliclick", "kp:arrow-down", "kp:arrow-right",
                        "kp:arrow-down", "kp:return"], check=True)
        time.sleep(0.2)
        after = command({"command": "snapshotState"})
        assert after["nodeCount"] == before["nodeCount"] + 1, (before["nodeCount"], after["nodeCount"])
        command({"command": "undo"})
        restored = command({"command": "snapshotState"})
        assert restored["nodeCount"] == before["nodeCount"]
        (ROOT / ".context/node-menu-verification.json").write_text(json.dumps({
            "click": [x, y], "beforeCount": before["nodeCount"],
            "createdCount": after["nodeCount"], "undoCount": restored["nodeCount"]}, indent=2) + "\n")
        command({"command": "openGraph", "path": str(ROOT / "cycle-v2/content/presets/trombone.cyclegraph")})
        for key, playing, pattern in (("space", True, False), ("commandSpace", True, True),
                                      ("commandSpace", False, False)):
            command({"command": "key", "area": "canvas", "key": key})
            performance = command({"command": "snapshotState"})["performance"]
            assert performance["previewPlaying"] == playing, performance
            assert performance["playingPattern"] == pattern, performance
        print("Native node menu placement, creation and undo passed")


if __name__ == "__main__":
    main()
