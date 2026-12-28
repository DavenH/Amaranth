#!/usr/bin/env python3
"""Exercise a real SDK AudioPluginHost with X11/XTest, not a Qt test host.

Usage: python3 run_sdk_host.py --host /path/to/AudioPluginHost \
    --graph /path/to/hosting.filtergraph --output /path/to/artifacts \
    [--close-method wm|alt-f4]

Requires a compiled diagnostic-enabled plugin publishing nativeWindowId for each
view, a generated graph with uiopen_Normal=1, libX11, libXtst and an unlocked X11
desktop at DPR 1. This intentionally takes foreground focus and types real keys:
do not use the keyboard/mouse during the run. The pointer is restored; only
keys/buttons pressed by this runner are released. No QApplication, Qt bindings or synthetic
Qt events are used. gnome-screenshot captures desktop evidence; Pillow optionally
crops the parented view at native 1x.

The default close method sends WM_PROTOCOLS/WM_DELETE_WINDOW to the PID- and
title-validated SDK plugin editor client. This exercises its native WM close
handler, not Qt event injection or the host's Alt+F4 shortcut. --close-method
alt-f4 retains that shortcut for reproduction: known failed runs also lost the
host main window while its process stayed alive. Alt+F4 remains unproved; a
passing WM close must not be reported as shortcut proof. Only a new successful
alt-f4 run can report that shortcut as observed passing for that run. Both methods
require a surviving visible PID-owned main window and native Ctrl+Q followed by
exit 0, clean input/process cleanup, and no actionable SDK log failures.

Desktop captures can contain unrelated private windows. They stay in the output
artifact directory, protected by local ignore rules, and are never displayed
inline or uploaded by this runner.
"""

import argparse
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

from native_x11 import (
    NativeX11, POLL_INTERVAL, XClientMessageData, XClientMessageEvent,
    XErrorEvent, XEvent, XWindowAttributes, require, timestamp,
)


TIMEOUT = 60.0
CONTROLS = (
    "nameField", "orbitArea", "heightSlider", "animationToggle",
    "wireframeToggle", "annotation", "resetView", "textMode",
)
ALT_F4_LIMIT = "host Alt+F4 shortcut correctness (known failed runs; requires a new passing alt-f4 run)"
PRIVATE_ARTIFACTS = (
    "sdk-host-desktop.png", "sdk-host-view.png", "sdk-host-failure-desktop.png",
    "sdk-host.log", "state.json", "result.json", "result.json.tmp",
)
SDK_LOG_FAILURES = tuple((category, re.compile(pattern, re.IGNORECASE)) for category, pattern in (
    ("juceAssertion", r"\bJUCE Assertion failure\b"),
    ("qmlLoadFailure", r"\bQML failed\b|\bQQmlApplicationEngine failed to load component\b"
                       r"|\bCannot load the shared Qt Quick workbench\b"),
    ("nativeCrash", r"\bSegmentation fault\b|\b(?:Aborted|Bus error|Illegal instruction)\s*\(core dumped\)"),
    ("qtFatal", r"\bQFATAL\b|\bASSERT failure in\b|\bASSERT:\s*\"|\bQt fatal:"),
    ("uncaughtException", r"\bterminate called (?:after throwing|without an active exception)\b"),
    ("sanitizerFailure", r"\bERROR: (?:AddressSanitizer|LeakSanitizer|ThreadSanitizer)\b"
                         r"|\bAddressSanitizer:DEADLYSIGNAL\b"),
))


def atomic_json(path, value):
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, allow_nan=False) + "\n")
    temporary.replace(path)


def protect_private_artifacts(output):
    ignore = output / ".gitignore"
    rules = "# Local SDK-host evidence may contain unrelated private desktop/window data.\n"
    rules += "".join("/" + name + "\n" for name in PRIVATE_ARTIFACTS)
    with ignore.open("a+", encoding="utf-8") as stream:
        stream.seek(0)
        existing = stream.read()
        if not existing.endswith(rules):
            if existing and not existing.endswith("\n"):
                stream.write("\n")
            stream.write(rules)


def sdk_log_findings(path):
    findings = []
    with path.open(encoding="utf-8", errors="replace") as stream:
        for line_number, line in enumerate(stream, 1):
            categories = [category for category, pattern in SDK_LOG_FAILURES if pattern.search(line)]
            if categories:
                findings.append({"line": line_number, "categories": categories, "message": line.rstrip()})
    return findings


def number(value):
    return isinstance(value, (float, int)) and not isinstance(value, bool) and math.isfinite(value)


def rectangle(value):
    return (isinstance(value, dict)
            and all(number(value.get(key)) for key in ("x", "y", "width", "height"))
            and value["width"] > 0 and value["height"] > 0)


def point(bounds, x=0.5, y=0.5):
    return (round(bounds["x"] + bounds["width"] * x),
            round(bounds["y"] + bounds["height"] * y))


def contains(bounds, position, margin=0):
    x, y = position
    return (bounds["x"] - margin <= x < bounds["x"] + bounds["width"] + margin
            and bounds["y"] - margin <= y < bounds["y"] + bounds["height"] + margin)


def view_of(state):
    views = state.get("views", [])
    return views[0] if len(views) == 1 else None


class SDKHostRun:
    def __init__(self, host, graph, output, close_method="wm"):
        require(close_method in ("wm", "alt-f4"), "Unsupported editor close method")
        self.host, self.graph, self.output = host, graph, output
        self.close_method = close_method
        self.execution_complete = False
        self.started = time.monotonic()
        self.cleanup_deadline = self.started + TIMEOUT
        self.deadline = self.cleanup_deadline - 4.0  # Reserve bounded TERM/KILL cleanup inside 60 seconds.
        self.process = None
        self.native = None
        self.last_state = None
        self.last_stamp = None
        self.trace = output / "state.json"
        self.log_path = output / "sdk-host.log"
        self.report = {
            "status": "running", "startedAt": timestamp(), "timeoutSeconds": TIMEOUT,
            "host": str(host), "graph": str(graph), "closeMethod": close_method, "checks": [], "events": [],
            "proofBoundaries": {
                "input": "Real X11/XTest keyboard and pointer events in SDK AudioPluginHost; trace is read-only.",
                "coordinates": "Native desktop coordinates, DPR 1 only; no guessed inspector geometry.",
                "focus": "Activate the PID-verified outer JUCE editor, never the Qt child; clicks must acquire Qt focus.",
                "lifecycle": ("Editor close while animating via the recorded closeMethod; "
                              "visible main-window and process survival required."),
                "wmClose": ("WM_PROTOCOLS/WM_DELETE_WINDOW targets the PID- and title-validated "
                            "SDK plugin editor client, not Qt."),
                "hostShortcutAltF4": ("Unproved; known failed runs lost the main window despite views=[] "
                                     "and a live host process. WM close is not shortcut proof."),
                "shutdown": "Only native Ctrl+Q followed by exit status 0 proves graceful SDK host shutdown.",
                "logValidation": ("Exit 0 is insufficient: JUCE assertions, explicit QML load failures "
                                  "and crash/fatal markers fail verification."),
                "hostShortcutAltF4Result": "not-tested" if close_method == "wm" else "pending",
                "notProved": ["realtime audio", "DAW coexistence", "dlclose/unload", "DPR other than 1",
                              "editor reopen (covered separately by LifecycleHost)", "visual rendering correctness",
                              ALT_F4_LIMIT],
            },
            "cleanup": {"forced": False, "gracefulExit": False, "exitStatus": None},
            "artifactPrivacy": {"desktopCaptures": "Full desktop; may contain unrelated private windows",
                                "ignoreFile": str(output / ".gitignore"), "inlineDisplay": False},
        }

    def record(self, event, **details):
        self.report["events"].append({"event": event, "timestamp": timestamp(),
                                      "elapsedMs": round((time.monotonic() - self.started) * 1000),
                                      **details})

    def guard(self):
        require(time.monotonic() < self.deadline,
                "Global timeout (4 seconds reserved for cleanup); host log: " + str(self.log_path))
        if self.process is not None:
            status = self.process.poll()
            require(status is None, "SDK host exited unexpectedly with status {} (log: {})".format(
                status, self.log_path))

    def pause(self, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.guard()
            time.sleep(min(POLL_INTERVAL, max(0, end - time.monotonic())))
        self.guard()

    def read_state(self):
        try:
            with self.trace.open() as stream:
                state = json.load(stream)
                stat = os.fstat(stream.fileno())
            require(isinstance(state, dict) and isinstance(state.get("views"), list),
                    "Invalid diagnostic trace schema: expected object with views array")
            self.last_stamp = (stat.st_ino, stat.st_mtime_ns, stat.st_size)
            self.last_state = state
            return state
        except FileNotFoundError:
            return None
        except (json.JSONDecodeError, UnicodeError) as error:
            raise RuntimeError("Diagnostics must publish atomic JSON: " + str(error)) from error

    def wait(self, label, predicate, timeout=5.0, fresh=False):
        end = min(self.deadline, time.monotonic() + timeout)
        previous = self.last_stamp
        while time.monotonic() < end:
            self.guard()
            state = self.read_state()
            if state is not None and (not fresh or self.last_stamp != previous) and predicate(state):
                self.record("trace", label=label, state=state)
                return state
            self.pause(POLL_INTERVAL)
        raise RuntimeError("Timed out waiting for {} (trace: {}, log: {})".format(label, self.trace, self.log_path))

    def check(self, name, condition, **evidence):
        self.report["checks"].append({"name": name, "passed": bool(condition),
                                      "timestamp": timestamp(), **evidence})
        require(condition, "Check failed: " + name)

    def view(self):
        state = self.wait("one visible view", lambda s: self.ready_view(s), fresh=True)
        return view_of(state)

    @staticmethod
    def ready_view(state):
        view = view_of(state)
        return (isinstance(view, dict) and view.get("visible", True) is not False
                and number(view.get("width")) and number(view.get("height"))
                and view["width"] > 0 and view["height"] > 0
                and all(rectangle(view.get("controls", {}).get(name)) for name in CONTROLS))

    def activated_view(self):
        view = self.view()
        native_window = view.get("nativeWindowId")
        client = self.native.activate_editor(native_window, self.process.pid)
        view = self.view()  # Activation may change placement; use freshly published bounds.
        require(view.get("nativeWindowId") == native_window, "Editor changed during native activation")
        return view, client

    def control(self, name, x=0.5, y=0.5):
        view, client = self.activated_view()
        position = point(view["controls"][name], x, y)
        self.record("target", control=name, bounds=view["controls"][name], native=position)
        self.native.click(position)
        require(self.native.client_has_focus(client), "Editor lost focus after click; refusing further input")
        return view

    def validate_view(self, view):
        native_window = view.get("nativeWindowId")
        require(isinstance(native_window, int) and not isinstance(native_window, bool) and native_window > 1,
                "Diagnostic trace is missing nativeWindowId; rebuild the diagnostic-enabled plugin")
        self.check("oneVisibleViewAtDpr1", view.get("devicePixelRatio") == 1, view=view)
        for key in ("globalX", "globalY", "yaw", "pitch", "heightScale", "phase"):
            require(number(view.get(key)), "Missing/invalid numeric view field: " + key)
        for key in ("animation", "wireframe"):
            require(isinstance(view.get(key), bool), "Missing/invalid boolean view field: " + key)
        require(isinstance(view.get("name"), str), "Missing view name string")
        bounds = {"x": view["globalX"], "y": view["globalY"],
                  "width": view["width"], "height": view["height"]}
        desktop = {"x": 0, "y": 0, "width": self.native.size[0], "height": self.native.size[1]}
        require(contains(desktop, point(bounds, 0, 0))
                and contains(desktop, (math.ceil(bounds["x"] + bounds["width"]) - 1,
                                       math.ceil(bounds["y"] + bounds["height"]) - 1)),
                "The full parented Qt view must fit on the desktop at 1x")
        for name, control in view["controls"].items():
            if name in CONTROLS:
                require(contains(bounds, point(control)), "Control is outside the parented view: " + name)

    def counters(self):
        state = self.wait("Qt timer/queued/deferred delivery", lambda s: all(
            number(s.get(key)) and s[key] > 0 for key in ("timerTicks", "queuedCalls", "deferredDeletes")))
        initial = state["timerTicks"]
        state = self.wait("Qt timer advances", lambda s: s.get("timerTicks", 0) > initial, fresh=True)
        self.check("pluginDrivenQtDelivery", True, state=state)

    def test_name(self):
        self.control("nameField")
        self.native.chord("Control_L", "a")
        self.native.type_ascii("Native Qt input")
        state = self.wait("native text input", lambda s: view_of(s) is not None
                          and view_of(s).get("name") == "Native Qt input")
        self.check("nativeNameField", True, state=state)

    def drag(self, positions, label):
        self.record("drag", label=label, native=positions)
        self.native.move(positions[0])
        try:
            self.native.button(True)
            for index, position in enumerate(positions[1:], 1):
                self.native.move(position)
                self.wait(label + " movement " + str(index), lambda s: view_of(s) is not None, fresh=True)
        finally:
            if 1 in self.native.buttons_down:
                self.native.button(False)

    def test_orbit(self):
        before, _ = self.activated_view()
        area, annotation = (before["controls"][key] for key in ("orbitArea", "annotation"))
        path = None
        for x, y in ((0.65, 0.65), (0.4, 0.75), (0.75, 0.35)):
            start = point(area, x, y)
            candidate = [start, (start[0] + 25, start[1] + 15), (start[0] + 60, start[1] + 35)]
            if all(contains(area, p, -8) and not contains(annotation, p, 12) for p in candidate):
                path = candidate
                break
        require(path is not None, "No safe orbit drag path outside the annotation")
        self.drag(path, "orbit")
        state = self.wait("orbit yaw and pitch", lambda s: view_of(s) is not None
                          and abs(view_of(s)["yaw"] - before["yaw"]) > 0.1
                          and abs(view_of(s)["pitch"] - before["pitch"]) > 0.1)
        self.check("nativeOrbitTwoMoves", True, before=before, after=view_of(state))

    def test_annotation(self):
        before, _ = self.activated_view()
        annotation, area = (before["controls"][key] for key in ("annotation", "orbitArea"))
        start = point(annotation)
        dx = 60 if annotation["x"] + annotation["width"] + 80 < area["x"] + area["width"] else -60
        dy = 35 if annotation["y"] + annotation["height"] + 55 < area["y"] + area["height"] else -35
        self.drag([start, (start[0] + dx // 2, start[1] + dy // 2),
                   (start[0] + dx, start[1] + dy)], "annotation")
        state = self.wait("annotation moved", lambda s: view_of(s) is not None and any(
            abs(view_of(s)["controls"]["annotation"][key] - annotation[key]) > 1 for key in ("x", "y")))
        after = view_of(state)
        self.check("nativeAnnotationWithoutOrbit", abs(after["yaw"] - before["yaw"]) < 1e-6
                   and abs(after["pitch"] - before["pitch"]) < 1e-6, before=before, after=after)

    def test_controls(self):
        before = self.control("heightSlider", 0.75)
        state = self.wait("height slider changed", lambda s: view_of(s) is not None
                          and abs(view_of(s)["heightScale"] - before["heightScale"]) > 1e-4)
        self.check("nativeHeightSliderAt75Percent", True, before=before["heightScale"],
                   after=view_of(state)["heightScale"])
        before = self.control("wireframeToggle", 0.65)
        state = self.wait("wireframe checkbox toggled", lambda s: view_of(s) is not None
                          and view_of(s)["wireframe"] is (not before["wireframe"]))
        self.check("nativeWireframeBodyClick", True, before=before["wireframe"],
                   after=view_of(state)["wireframe"])

    def set_animation(self, enabled):
        view = self.view()
        if view["animation"] != enabled:
            self.control("animationToggle")
        state = self.wait("animation=" + str(enabled), lambda s: view_of(s) is not None
                          and view_of(s)["animation"] is enabled, fresh=True)
        return view_of(state)

    def sample_phase(self, duration, label):
        state = self.wait(label, lambda s: view_of(s) is not None, timeout=1, fresh=True)
        start = time.monotonic()
        end = start + duration
        samples = [{"elapsedMs": 0, "phase": view_of(state)["phase"],
                    "animation": view_of(state)["animation"]}]
        while time.monotonic() < end:
            state = self.wait(label, lambda s: view_of(s) is not None, timeout=1, fresh=True)
            samples.append({"elapsedMs": round((time.monotonic() - start) * 1000),
                            "phase": view_of(state)["phase"], "animation": view_of(state)["animation"]})
        return samples

    def test_animation(self):
        self.set_animation(True)
        samples = self.sample_phase(0.5, "running phase")
        self.check("nativeAnimationAdvances500ms", all(s["animation"] for s in samples)
                   and max(s["phase"] for s in samples) - min(s["phase"] for s in samples) > 1e-4,
                   samples=samples)
        self.set_animation(False)
        self.pause(0.15)  # Allow the 100 ms diagnostic publication to catch up with the click.
        samples = self.sample_phase(0.3, "stopped phase")
        self.check("nativeAnimationStable300ms", all(not s["animation"] for s in samples)
                   and max(s["phase"] for s in samples) - min(s["phase"] for s in samples) < 1e-6,
                   samples=samples)

    def capture_desktop(self, filename, report_key, timeout):
        screenshot = self.output / filename
        evidence = {"timestamp": timestamp(), "path": str(screenshot), "status": "unavailable"}
        self.report[report_key] = evidence
        try:
            protect_private_artifacts(self.output)
            tool = shutil.which("gnome-screenshot")
            require(tool, "gnome-screenshot is required for desktop evidence")
            result = subprocess.run([tool, "-f", str(screenshot)], capture_output=True, text=True, timeout=timeout)
            evidence.update(exitStatus=result.returncode, stdout=result.stdout, stderr=result.stderr)
            require(result.returncode == 0 and screenshot.is_file(), "Desktop screenshot failed")
            evidence["status"] = "captured"
        except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
            evidence.update(status="unavailable", reason=str(error))
            raise
        return screenshot, evidence

    def screenshot(self):
        view = self.view()
        screenshot, evidence = self.capture_desktop("sdk-host-desktop.png", "screenshot",
                                                    max(0.01, min(10, self.deadline - time.monotonic())))
        self.crop_screenshot(screenshot, view, evidence)
        self.guard()
        self.check("desktopScreenshot", True, **evidence)

    def failure_screenshot(self):
        # No trace/focus/liveness waits here: preserve the failing desktop before cleanup,
        # including when the host crashed or the normal run deadline was reached.
        timeout = min(10, self.cleanup_deadline - time.monotonic() - 1.1)
        if timeout <= 0:
            self.report["failureScreenshot"] = {"status": "skipped", "reason": "Cleanup deadline exhausted"}
            return
        try:
            self.capture_desktop("sdk-host-failure-desktop.png", "failureScreenshot", timeout)
        except Exception as error:
            self.record("failureScreenshotUnavailable", message=str(error))

    def crop_screenshot(self, screenshot, view, evidence):
        try:
            from PIL import Image
        except ImportError:
            evidence["crop"] = "skipped: Pillow is not installed"
            return
        bounds = (round(view["globalX"]), round(view["globalY"]),
                  round(view["globalX"] + view["width"]), round(view["globalY"] + view["height"]))
        with Image.open(screenshot) as image:
            require(image.size == self.native.size, "Desktop screenshot is not native 1x; refusing a scaled crop")
            image.crop(bounds).save(self.output / "sdk-host-view.png")
            evidence.update(crop=str(self.output / "sdk-host-view.png"), nativeBounds=bounds,
                            desktopSize=image.size)

    def close_editor(self):
        view = self.set_animation(True)
        self.record("editorCloseRequested", method=self.close_method, animation=view["animation"],
                    nativeWindowId=view["nativeWindowId"])
        if self.close_method == "wm":
            self.native.close_editor_wm(view["nativeWindowId"], self.process.pid)
            check_name = "nativeWmEditorCloseWhileAnimatingHostAlive"
        else:
            # Reproduce the shortcut path without silently substituting WM_DELETE_WINDOW.
            self.control("nameField")
            self.native.chord("Alt_L", "F4")
            check_name = "altF4ReproductionEditorCloseWhileAnimatingHostAlive"
        state = self.wait("editor destroyed via " + self.close_method, lambda s: s["views"] == [], fresh=True)
        self.pause(0.5)
        # The final destructor snapshot is authoritative; Qt pumping may stop after detachment.
        self.wait("editor remains closed", lambda s: s["views"] == [])

        # views=[] plus a live process is insufficient: Alt+F4 has also closed the main window.
        main = self.native.select_host_main(self.process.pid)
        self.check(check_name, self.process.poll() is None, state=state, method=self.close_method,
                   mainWindow=main["window"], mainTitle=main["title"])

    def graceful_shutdown(self):
        self.guard()
        self.native.focus_host_main(self.process.pid)
        self.native.chord("Control_L", "q", settle=False)
        end = min(self.deadline, time.monotonic() + 3)
        while self.process.poll() is None and time.monotonic() < end:
            time.sleep(POLL_INTERVAL)
        status = self.process.poll()
        self.report["cleanup"].update(gracefulExit=status == 0, exitStatus=status)
        self.check("sdkHostGracefulShutdown", status == 0, exitStatus=status,
                   method="native Ctrl+Q; no SIGTERM counted as shutdown proof")

    def execute(self):
        require(self.host.is_file() and os.access(self.host, os.X_OK), "--host must be an executable file")
        require(self.graph.is_file(), "--graph must be a generated hosting.filtergraph file")
        graph = ET.parse(self.graph).getroot()
        require(graph.tag == "FILTERGRAPH" and any(node.get("uiopen_Normal") == "1"
                for node in graph.findall("FILTER")), "Graph must contain an editor-open FILTER (uiopen_Normal=1)")
        self.trace.unlink(missing_ok=True)
        for name in ("sdk-host-desktop.png", "sdk-host-view.png", "sdk-host-failure-desktop.png"):
            (self.output / name).unlink(missing_ok=True)
        self.native = NativeX11(self.record, self.pause)
        environment = os.environ.copy()
        environment["AMARANTH_QT_HOSTING_TRACE"] = str(self.trace)
        environment["QT_QPA_PLATFORM"] = "xcb"
        command = [str(self.host), str(self.graph)]
        with self.log_path.open("w") as log:
            self.process = subprocess.Popen(command, env=environment, stdout=log, stderr=subprocess.STDOUT)
        self.report.update(pid=self.process.pid, command=command, log=str(self.log_path),
                           diagnosticEnvironment={key: environment[key] for key in
                                                  ("AMARANTH_QT_HOSTING_TRACE", "QT_QPA_PLATFORM")})
        self.record("hostLaunched", pid=self.process.pid, command=command)
        state = self.wait("generated graph opens one visible editor", self.ready_view, timeout=20)
        self.validate_view(view_of(state))
        self.counters()
        self.test_name()
        self.test_orbit()
        self.test_annotation()
        self.test_controls()
        self.test_animation()
        self.screenshot()
        self.close_editor()
        self.graceful_shutdown()

    def verify_sdk_log(self):
        if self.process is None:
            self.report["sdkLog"] = {"status": "not-run", "reason": "SDK host was not launched"}
            return
        evidence = {"path": str(self.log_path), "status": "unavailable"}
        self.report["sdkLog"] = evidence
        require(self.process.poll() is not None, "Cannot verify SDK log while the host process remains alive")
        findings = sdk_log_findings(self.log_path)
        evidence.update(status="failed" if findings else "clean", findings=findings)
        try:
            self.check("sdkHostLogFreeOfAssertionsAndCrashes", not findings, **evidence)
        except RuntimeError as error:
            first = findings[0]
            raise RuntimeError("SDK host log failure at {}:{}: {}".format(
                self.log_path, first["line"], first["message"])) from error

    def finalize_status(self):
        cleanup = self.report["cleanup"]
        clean_exit = cleanup["gracefulExit"] and not cleanup["forced"] and cleanup["exitStatus"] == 0
        log_clean = self.report.get("sdkLog", {}).get("status") == "clean"
        if self.execution_complete and clean_exit and log_clean and self.report["status"] != "failed":
            self.report["status"] = "passed"
            if self.close_method == "alt-f4":
                boundaries = self.report["proofBoundaries"]
                boundaries["hostShortcutAltF4Result"] = "passed-this-run"
                boundaries["hostShortcutAltF4"] = (
                    "Observed passing in this alt-f4 run: editor closed, main window survived, "
                    "Ctrl+Q exited 0, cleanup/log checks passed. Prior failed runs remain known."
                )
                boundaries["notProved"].remove(ALT_F4_LIMIT)
        else:
            self.report["status"] = "failed"
            self.report.setdefault("error", "Run verification or graceful process cleanup did not complete")
            if self.close_method == "alt-f4":
                self.report["proofBoundaries"]["hostShortcutAltF4Result"] = "failed-this-run"

    def cleanup(self):
        if self.report["status"] == "failed" and self.process is not None:
            self.failure_screenshot()
        if self.native is not None:
            try:
                self.native.close()
            except Exception as error:
                self.report["cleanup"]["inputError"] = str(error)
                self.report["status"] = "failed"
            self.report["x11Errors"] = self.native.errors
        try:
            self.cleanup_process()
        except Exception as error:
            self.report["cleanup"]["processError"] = str(error)
            self.report["status"] = "failed"
        try:
            self.verify_sdk_log()
        except Exception as error:
            self.report["status"] = "failed"
            self.report.setdefault("error", str(error))
            self.record("sdkLogVerificationFailed", message=str(error))
        self.finalize_status()
        self.report["lastState"] = self.last_state
        self.report["finishedAt"] = timestamp()
        self.report["elapsedMs"] = round((time.monotonic() - self.started) * 1000)
        atomic_json(self.output / "result.json", self.report)

    def cleanup_process(self):
        if self.process is None:
            return
        if self.process.poll() is None:
            self.report["status"] = "failed"
            self.report["cleanup"].update(forced=True, gracefulExit=False,
                                          method="SIGTERM fallback (not graceful shutdown proof)")
            try:
                self.process.terminate()
            except ProcessLookupError:
                pass
            try:
                self.process.wait(timeout=min(3, max(0.01, self.cleanup_deadline - time.monotonic() - 1)))
            except subprocess.TimeoutExpired:
                self.report["cleanup"]["method"] = "SIGKILL fallback (not graceful shutdown proof)"
                try:
                    self.process.kill()
                except ProcessLookupError:
                    pass
                self.process.wait(timeout=min(1, max(0.01, self.cleanup_deadline - time.monotonic())))
        self.report["cleanup"]["exitStatus"] = self.process.poll()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", required=True, type=Path, help="SDK AudioPluginHost executable (not LifecycleHost)")
    parser.add_argument("--graph", required=True, type=Path, help="Generated hosting.filtergraph with uiopen_Normal=1")
    parser.add_argument("--output", required=True, type=Path, help="Artifact directory; existing trace/images are replaced")
    parser.add_argument("--close-method", choices=("wm", "alt-f4"), default="wm",
                        help="Editor close: native WM_DELETE_WINDOW (default), or Alt+F4 for shortcut reproduction")
    args = parser.parse_args(argv)
    output = args.output.expanduser().resolve()
    output.mkdir(parents=True, exist_ok=True)
    host, graph = args.host.expanduser().resolve(), args.graph.expanduser().resolve()
    artifacts = {output / name for name in (*PRIVATE_ARTIFACTS, ".gitignore")}
    require(host not in artifacts and graph not in artifacts, "Input paths must not collide with runner artifacts")
    protect_private_artifacts(output)
    run = SDKHostRun(host, graph, output, close_method=args.close_method)
    try:
        run.execute()
        run.execution_complete = True
    except (Exception, KeyboardInterrupt) as error:
        run.report.update(status="failed", error=str(error) or type(error).__name__)
        run.record("failure", message=run.report["error"])
        print("SDK host test failed: {} (log: {})".format(run.report["error"], run.log_path), file=sys.stderr)
    finally:
        run.cleanup()
    print("{}: {}".format(run.report["status"], output / "result.json"))
    return 0 if run.report["status"] == "passed" else 1


if __name__ == "__main__":
    sys.exit(main())
