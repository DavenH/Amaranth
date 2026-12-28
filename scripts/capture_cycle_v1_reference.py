#!/usr/bin/env python3
"""Ubuntu/X11 OS capture, including GL panels; never a Component screenshot.

Requires ffmpeg, xprop, xwininfo (x11-utils) and libX11. Run sequentially without
switching apps. Existing Cycle instances and output artifacts are never reused.
Reports/logs/state/metadata are saved beside --output. Assertions return nonzero
unless --allow-assertions; even then this is not a certified clean pixel baseline.
"""

import argparse
from contextlib import closing
import ctypes as C
import ctypes.util
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / "scripts/fixtures/cycle-agent-qt-parity-reference.json"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def remaining(deadline):
    seconds = deadline - time.monotonic()
    if seconds <= 0:
        raise TimeoutError("Reference capture deadline expired")
    return seconds


def run_text(command, env, deadline):
    return subprocess.run(command, env=env, capture_output=True, text=True,
                          check=True, timeout=min(2, remaining(deadline))).stdout


def property_values(text):
    match = re.search(r"(?:=|#)\s*((?:0x[0-9a-fA-F]+|[0-9]+)(?:,\s*(?:0x[0-9a-fA-F]+|[0-9]+))*)\s*$", text)
    return [int(value.strip(), 16 if value.strip().startswith("0x") else 10)
            for value in match[1].split(",")] if match else []


def window_info(text):
    values = []
    for label in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height", "Map State", "Class"):
        matches = re.findall(r"^\s*" + label + r":\s*([^\n]+)$", text, re.MULTILINE)
        require(len(matches) == 1, f"Missing/ambiguous xwininfo field: {label}")
        values.append(matches[0].strip())
    return tuple(map(int, values[:4])), values[4:] == ["IsViewable", "InputOutput"]


def contains(outer, inner):
    x, y, w, h = inner
    return w > 0 and h > 0 and x >= outer[0] and y >= outer[1] and x + w <= outer[0] + outer[2] and y + h <= outer[1] + outer[3]


def overlaps(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


class ClientMessage(C.Structure):
    _fields_ = [("type", C.c_int), ("serial", C.c_ulong), ("send_event", C.c_int),
                ("display", C.c_void_p), ("window", C.c_ulong), ("message_type", C.c_ulong),
                ("format", C.c_int), ("data", C.c_long * 5)]


class Event(C.Union):
    _fields_ = [("client", ClientMessage), ("pad", C.c_long * 24)]


class CaptureDisplay:
    def __init__(self, env, deadline):
        self.env = env
        self.deadline = deadline
        self.x = C.CDLL(ctypes.util.find_library("X11"))
        p = C.c_void_p
        u = C.c_ulong
        signatures = {
            "XOpenDisplay": (p, [C.c_char_p]), "XDefaultRootWindow": (u, [p]),
            "XQueryTree": (C.c_int, [p, u, p, p, p, p]), "XFree": (C.c_int, [p]),
            "XInternAtom": (u, [p, C.c_char_p, C.c_int]),
            "XSendEvent": (C.c_int, [p, u, C.c_int, C.c_long, p]),
            "XSelectInput": (C.c_int, [p, u, C.c_long]), "XSync": (C.c_int, [p, C.c_int]),
            "XPending": (C.c_int, [p]), "XNextEvent": (C.c_int, [p, p]),
            "XCloseDisplay": (C.c_int, [p]), "XSetErrorHandler": (p, [p]),
        }
        for name, (result, arguments) in signatures.items():
            getattr(self.x, name).restype = result
            getattr(self.x, name).argtypes = arguments
        self.d = self.x.XOpenDisplay(env["DISPLAY"].encode())
        require(self.d, "Cannot open X11 display")
        self.root = self.x.XDefaultRootWindow(self.d)
        self.error_handler = C.CFUNCTYPE(C.c_int, p, p)(lambda *_: 0)
        self.previous_handler = self.x.XSetErrorHandler(C.cast(self.error_handler, p))

    def close(self):
        self.x.XCloseDisplay(self.d)
        self.x.XSetErrorHandler(self.previous_handler)

    def property(self, window, name):
        return property_values(run_text(["xprop", "-id", hex(window), name], self.env, self.deadline))

    def info(self, window):
        return window_info(run_text(["xwininfo", "-id", hex(window), "-stats"], self.env, self.deadline))

    def tree(self, window):
        root = C.c_ulong()
        parent = C.c_ulong()
        children = C.POINTER(C.c_ulong)()
        count = C.c_uint()
        ok = self.x.XQueryTree(self.d, window, C.byref(root), C.byref(parent), C.byref(children), C.byref(count))
        require(ok, "X11 window disappeared during tree inspection")
        try:
            return parent.value, list(children[:count.value])
        finally:
            self.x.XFree(children)

    def activate(self, window, pid):
        require(self.property(window, "_NET_WM_PID") == [pid], "Refusing to activate an unrelated window")
        event = Event()
        event.client = ClientMessage(33, 0, 1, self.d, window,
                                    self.x.XInternAtom(self.d, b"_NET_ACTIVE_WINDOW", 0), 32,
                                    (C.c_long * 5)(2, 0, 0, 0, 0))
        require(self.x.XSendEvent(self.d, self.root, 0, (1 << 20) | (1 << 19), C.byref(event)), "EWMH activation failed")
        self.x.XSync(self.d, 0)

    def scene(self, process, window, crop):
        require(process.poll() is None, "Spawned Cycle process exited")
        require(self.property(window, "_NET_WM_PID") == [process.pid], "Window PID is not the spawned process")
        require(self.property(self.root, "_NET_ACTIVE_WINDOW") == [window], "Foreground window changed; no capture")
        desktop, _ = self.info(self.root)
        bounds, visible = self.info(window)
        require(visible and contains(desktop, crop) and contains(bounds, crop), "Capture bounds outside desktop/visible owned window")
        frame = window
        for _ in range(32):
            parent, _ = self.tree(frame)
            if parent == self.root:
                break
            require(parent not in (0, frame), "Cannot resolve owned window frame")
            frame = parent
        else:
            raise RuntimeError("Window ancestry exceeds safety bound")
        _, stacking = self.tree(self.root)
        require(frame in stacking, "Owned frame missing from root stacking order")
        for above in stacking[stacking.index(frame) + 1:]:
            rectangle, showing = self.info(above)
            require(not showing or not overlaps(rectangle, crop), "Overlay obscures owned capture rectangle")
        return {"xid": hex(window), "pid": process.pid, "window_pixels": bounds, "desktop_pixels": desktop}

    def watch(self, start=False):
        if start:
            self.x.XSelectInput(self.d, self.root, (1 << 22) | (1 << 19))
            self.x.XSync(self.d, 1)
            return
        atoms = {self.x.XInternAtom(self.d, name, 0) for name in (b"_NET_ACTIVE_WINDOW", b"_NET_CLIENT_LIST_STACKING")}
        self.x.XSync(self.d, 0)
        event = Event()
        while self.x.XPending(self.d):
            self.x.XNextEvent(self.d, C.byref(event))
            require(event.client.type not in (16, 17, 18, 19, 21, 22, 26)
                    and not (event.client.type == 28 and event.client.message_type in atoms),
                    "Window/focus/stacking changed during capture; discarded")


def wait_for(probe, process, deadline):
    while True:
        require(process.poll() is None, "Spawned Cycle exited before capture completed")
        remaining(deadline)
        value = probe()
        if value is not None:
            return value
        time.sleep(min(0.05, remaining(deadline)))


def pending_report(path):
    try:
        return json.loads(path.read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return None


def report_area(report):
    results = report["results"]
    require([item["type"] for item in results] == ["waitForIdle", "snapshotState", "inspectTree"]
            and all(item["ok"] is True for item in results), "Agent fixture failed or unexpected commands ran")
    area = results[-1]["data"]["root"]
    require(area["area"] == "AreaMain" and area["showing"] is True and area["visible"] is True, "AreaMain is not visible")
    crop = tuple(area["screenBounds"][key] for key in ("x", "y", "width", "height"))
    require(all(type(value) is int for value in crop) and min(crop[:2]) >= 0 and min(crop[2:]) > 0, "Invalid report bounds")
    require(isinstance(report["snapshot"], dict) and bool(report["snapshot"].get("document")), "Missing captured document state")
    local = tuple(area["localBounds"][key] for key in ("x", "y", "width", "height"))
    require(all(type(value) is int for value in local) and min(local[2:]) > 0, "Invalid local bounds metadata")
    return area, crop


def close_owned(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=2)


def filter_log(raw, filtered):
    lines = raw.read_text(errors="replace").splitlines()
    selected = [line for line in lines if re.search(r"JUCE v|AppClass::|MainAppWindow|FileManager::|CycleAutomation|assert|warn|error|fail|exception|crash|NaN", line, re.I)]
    filtered.write_text("\n".join(selected) + "\n")
    assertions = [line for line in selected if re.search(r"assert.*fail|jassert", line, re.I)]
    for line in assertions:
        print("WARNING: " + line + " (not a clean pixel baseline)", file=sys.stderr)
    return assertions


def capture(args):
    env = dict(os.environ, DISPLAY=args.display, LC_ALL="C")
    deadline = time.monotonic() + args.timeout
    output = args.output.absolute()
    paths = {name: output.with_suffix(suffix) for name, suffix in (
        ("report", ".agent.json"), ("state", ".state.json"), ("raw", ".log.raw"),
        ("log", ".log"), ("metadata", ".capture.json"))}
    require(not any(path.exists() or path.is_symlink() for path in [output, *paths.values()]), "Refusing to overwrite capture artifacts")
    fixture = json.loads(FIXTURE.read_text())
    require(fixture.get("quit") is False and [item["command"] for item in fixture["commands"]]
            == ["waitForIdle", "snapshotState", "inspectTree"]
            and fixture["commands"][-1].get("area") == "AreaMain", "Unsafe reference fixture")
    for comm in Path("/proc").glob("[0-9]*/comm"):
        try:
            require(comm.read_text().strip() != "Cycle", "Existing Cycle instance: refusing second-instance preset forwarding")
        except FileNotFoundError:
            pass
    metadata = {"binary": str(args.binary), "binary_sha256": hashlib.sha256(args.binary.read_bytes()).hexdigest(),
                "preset": str(args.preset), "preset_sha256": hashlib.sha256(args.preset.read_bytes()).hexdigest(),
                "display": args.display, "paths": {key: str(path) for key, path in paths.items()}}
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="cycle-reference-", dir=output.parent) as directory, paths["raw"].open("xb") as log:
        process = subprocess.Popen([str(args.binary), str(args.preset), "--agent-script", str(FIXTURE),
                                    "--agent-report", str(paths["report"])], stdout=log, stderr=subprocess.STDOUT, env=env)
        captured = False
        try:
            report = wait_for(lambda: pending_report(paths["report"]), process, deadline)
            require(report["script"] == str(FIXTURE), "Unexpected agent report provenance")
            area, crop = report_area(report)
            with closing(CaptureDisplay(env, deadline)) as display:
                def own_window():
                    matches = [window for window in display.property(display.root, "_NET_CLIENT_LIST_STACKING")
                               if display.property(window, "_NET_WM_PID") == [process.pid]]
                    require(len(matches) <= 1, "Ambiguous spawned-process windows")
                    return matches[0] if matches else None
                window = wait_for(own_window, process, deadline)
                if display.property(display.root, "_NET_ACTIVE_WINDOW") != [window]:
                    display.activate(window, process.pid)
                    wait_for(lambda: window if display.property(display.root, "_NET_ACTIVE_WINDOW") == [window] else None, process, deadline)
                display.watch(start=True)
                before = display.scene(process, window, crop)
                temporary = Path(directory) / "frame.png"
                x, y, width, height = crop
                subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-f", "x11grab", "-draw_mouse", "0",
                                "-video_size", f"{width}x{height}", "-i", f"{args.display}+{x},{y}",
                                "-frames:v", "1", "-update", "1", str(temporary)], env=env, check=True,
                               stdout=subprocess.DEVNULL, stderr=log, timeout=remaining(deadline))
                require(display.scene(process, window, crop) == before, "Window geometry changed during capture")
                display.watch()
                require(process.poll() is None, "Spawned process exited during capture")
                png = temporary.read_bytes()
                require(png[:8] == b"\x89PNG\r\n\x1a\n" and len(png) >= 24
                        and struct.unpack(">II", png[16:24]) == (width, height), "Unexpected framebuffer PNG dimensions")
                temporary.replace(output)
                captured = True
        finally:
            if not args.keep_open or not captured:
                close_owned(process)
            log.flush()
            assertions = filter_log(paths["raw"], paths["log"])
    paths["state"].write_text(json.dumps(report["snapshot"], indent=2) + "\n")
    metadata.update({"output": str(output), "method": "ffmpeg X11 root framebuffer; includes composited GL",
                     "window": before, "capture_pixels": crop, "component_local_bounds": area["localBounds"],
                     "reported_dpr": {key: area[key] for key in ("devicePixelRatio", "dpr", "scaleFactor") if key in area} or None,
                     "assertions": assertions, "clean_pixel_baseline_certified": False, "kept_open": args.keep_open})
    paths["metadata"].write_text(json.dumps(metadata, indent=2) + "\n")
    print(json.dumps(metadata, indent=2))
    return 1 if assertions and not args.allow_assertions else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--binary", type=Path, default=ROOT / "build/standalone-debug/cycle/Cycle")
    parser.add_argument("--preset", type=Path, default=ROOT / "cycle/content/presets/SimpleBass.cyc")
    parser.add_argument("--display", default=os.environ.get("DISPLAY", ":1"))
    parser.add_argument("--timeout", type=float, default=30)
    parser.add_argument("--keep-open", action="store_true")
    parser.add_argument("--allow-assertions", action="store_true")
    args = parser.parse_args(argv)
    try:
        require(0 < args.timeout <= 120, "Timeout must be finite and within (0, 120] seconds")
        require(re.fullmatch(r":\d+(?:\.\d+)?", args.display), "A local X11 DISPLAY is required")
        args.display += ".0" if "." not in args.display else ""
        require(os.environ.get("XDG_SESSION_TYPE") != "wayland", "Use an X11 session, not Wayland")
        require(args.output.suffix.lower() == ".png", "Output must be an explicit PNG path")
        args.binary = args.binary.resolve(strict=True)
        args.preset = args.preset.resolve(strict=True)
        require(os.access(args.binary, os.X_OK) and args.preset.is_file(), "Executable/preset unavailable")
        require(all(shutil.which(tool) for tool in ("ffmpeg", "xprop", "xwininfo")) and ctypes.util.find_library("X11"), "Missing X11 capture dependencies")
        return capture(args)
    except (OSError, RuntimeError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        print(f"Reference capture refused/failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
