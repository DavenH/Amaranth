#!/usr/bin/env python3

import json
import math
import os
import socket
import struct
import subprocess
import sys
import time

from cycle_automation_support.identity import workspace, valid_instance
from cycle_automation_support.lifecycle import compiled_helper, owned_record
from cycle_automation_support.profiles import PRODUCTS
from cycle_automation_support.registry import instance_key, lease


REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLICK = "/opt/homebrew/bin/cliclick"
SETTLE_SECONDS = 0.08


class NativeEditSmoke:
    def __init__(self):
        self.socket_path = None
        self.request_id = 0
        self.app_pid = None
        self.record = None
        self.render_capture_dir = os.path.join(
            REPO, ".context", "cycle-automation", "cycle-v2", f"native-{os.getpid()}")
        os.makedirs(self.render_capture_dir, exist_ok=True)

    def start(self, require_native_pointer=True):
        if require_native_pointer:
            pointer_probe = subprocess.run(
                [CLICK, "p"],
                check=False,
                capture_output=True,
                text=True,
            )
            if (pointer_probe.returncode != 0
                    or "Accessibility privileges not enabled" in pointer_probe.stderr):
                raise AssertionError(
                    "CycleV2 native edit smoke requires Accessibility permission for cliclick"
                )

        result = subprocess.run(
            [sys.executable, os.path.join(REPO, "scripts/cycle_automation.py"),
             "start", "--product", "cycle-v2", "--json"],
            cwd=REPO, check=True, capture_output=True, text=True)
        started = json.loads(result.stdout)
        self.socket_path = started["socket"]
        self.app_pid = started["pid"]
        self.record = owned_record(PRODUCTS["cycle-v2"], workspace()[2])
        assert self.record and valid_instance(self.record)

    def stop(self):
        subprocess.run(
            [sys.executable, os.path.join(REPO, "scripts/cycle_automation.py"),
             "stop", "--product", "cycle-v2", "--owned"],
            cwd=REPO, check=True)

    def command(self, command):
        self.request_id += 1
        request = {"id": str(self.request_id), "command": command}
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as connection:
            connection.connect(self.socket_path)
            connection.sendall((json.dumps(request, separators=(",", ":")) + "\n").encode())
            response = b""
            while b"\n" not in response:
                response += connection.recv(65536)
        decoded = json.loads(response.split(b"\n", 1)[0])
        if not decoded.get("ok") or not decoded["result"].get("ok"):
            raise AssertionError(decoded)
        return decoded["result"].get("data", {})

    def focus_app(self):
        if self.record is None or not valid_instance(self.record):
            raise AssertionError("CycleV2 process identity is unavailable")
        subprocess.run(
            [str(compiled_helper("launch_cycle_app.swift")), "--focus", str(self.app_pid)],
            check=True)
        time.sleep(0.1)

    def click(self, *commands):
        self.focus_app()
        subprocess.run([CLICK, "-w", "20", *commands], check=True)
        time.sleep(SETTLE_SECONDS)

    def primary_click(self, point):
        self.focus_app()
        subprocess.run([
            CLICK,
            "-w",
            "20",
            f"m:{point[0] + 2},{point[1]}",
            "w:10",
            f"m:{point[0]},{point[1]}",
            "w:20",
            f"dd:{point[0]},{point[1]}",
        ], check=True)
        time.sleep(0.04)
        subprocess.run([CLICK, "-w", "20", f"du:{point[0]},{point[1]}"], check=True)
        time.sleep(SETTLE_SECONDS)

    def double_click(self, point):
        self.focus_app()
        subprocess.run([
            CLICK,
            "-w",
            "20",
            f"m:{point[0] + 2},{point[1]}",
            f"m:{point[0]},{point[1]}",
            f"c:{point[0]},{point[1]}",
            "w:40",
            f"c:{point[0]},{point[1]}",
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def move_pointer(self, point):
        self.focus_app()
        self.move_pointer_in_focused_app(point)

    @staticmethod
    def move_pointer_in_focused_app(point):
        subprocess.run([
            CLICK,
            "-w",
            "20",
            f"m:{point[0]},{point[1]}",
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def drag(
            self,
            source,
            destination,
            force_curve_reshape=False,
            steps=6,
            step_wait_ms=4):
        self.focus_app()
        moves = []
        for step in range(1, steps + 1):
            x = round(source[0] + (destination[0] - source[0]) * step / steps)
            y = round(source[1] + (destination[1] - source[1]) * step / steps)
            moves.append(f"dm:{x},{y}")
            moves.append(f"w:{step_wait_ms}")
        down_commands = [
            CLICK,
            "-w",
            "20",
            f"m:{source[0] + 2},{source[1]}",
            "w:10",
            f"m:{source[0]},{source[1]}",
            "w:20",
        ]
        if force_curve_reshape:
            down_commands.extend(["kd:cmd", "w:10"])
        down_commands.append(f"dd:{source[0]},{source[1]}")
        drag_commands = down_commands + moves + [
            f"du:{destination[0]},{destination[1]}"
        ]
        if force_curve_reshape:
            drag_commands.extend(["w:10", "ku:cmd"])
        subprocess.run(drag_commands, check=True)
        time.sleep(SETTLE_SECONDS)

    def drag_and_hold(self, source, destination):
        self.focus_app()
        moves = []
        for step in range(1, 7):
            x = round(source[0] + (destination[0] - source[0]) * step / 6)
            y = round(source[1] + (destination[1] - source[1]) * step / 6)
            moves.extend((f"dm:{x},{y}", "w:4"))
        subprocess.run([
            CLICK,
            "-w",
            "20",
            f"m:{source[0] + 2},{source[1]}",
            "w:10",
            f"m:{source[0]},{source[1]}",
            "w:20",
            f"dd:{source[0]},{source[1]}",
        ], check=True)
        time.sleep(0.04)
        subprocess.run([
            CLICK,
            "-w",
            "20",
            *moves,
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def begin_drag(self, source):
        self.focus_app()
        subprocess.run([
            CLICK,
            "-w",
            "20",
            f"m:{source[0] + 2},{source[1]}",
            "w:10",
            f"m:{source[0]},{source[1]}",
            "w:20",
            f"dd:{source[0]},{source[1]}",
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def release_drag(self, destination):
        subprocess.run([
            CLICK,
            "-w",
            "20",
            f"du:{destination[0]},{destination[1]}",
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def move_held_drag(self, source, destination, steps=12):
        moves = []
        for step in range(1, steps + 1):
            x = round(source[0] + (destination[0] - source[0]) * step / steps)
            y = round(source[1] + (destination[1] - source[1]) * step / steps)
            moves.extend((f"dm:{x},{y}", "w:6"))
        subprocess.run([CLICK, "-w", "20", *moves], check=True)
        time.sleep(SETTLE_SECONDS)

    def capture(self, name, bounds):
        directory = os.environ.get("CYCLE_V2_NATIVE_CAPTURE_DIR")
        if not directory:
            return
        time.sleep(0.25)
        os.makedirs(directory, exist_ok=True)
        region = "{x},{y},{width},{height}".format(**{
            key: round(bounds[key]) for key in ("x", "y", "width", "height")
        })
        subprocess.run([
            "screencapture", "-C", "-x", f"-R{region}", os.path.join(directory, f"{name}.png")
        ], check=True)

    def capture_bitmap(self, name, bounds, include_cursor=True):
        directory = os.environ.get(
            "CYCLE_V2_NATIVE_CAPTURE_DIR",
            self.render_capture_dir,
        )
        os.makedirs(directory, exist_ok=True)
        region = "{x},{y},{width},{height}".format(**{
            key: round(bounds[key]) for key in ("x", "y", "width", "height")
        })
        path = os.path.join(directory, f"{name}.bmp")
        command = ["screencapture"]
        if include_cursor:
            command.append("-C")
        command.extend(["-x", "-t", "bmp", f"-R{region}", path])
        subprocess.run(command, check=True)
        return path

    @staticmethod
    def bitmap(path):
        with open(path, "rb") as source:
            data = source.read()
        pixel_offset = struct.unpack_from("<I", data, 10)[0]
        width, signed_height = struct.unpack_from("<ii", data, 18)
        bits_per_pixel = struct.unpack_from("<H", data, 28)[0]
        assert bits_per_pixel in (24, 32), (path, bits_per_pixel)
        height = abs(signed_height)
        row_stride = ((width * bits_per_pixel + 31) // 32) * 4
        return (
            data,
            pixel_offset,
            width,
            height,
            signed_height,
            row_stride,
            bits_per_pixel // 8,
        )

    @staticmethod
    def changed_pixels_outside_pointer(
            before,
            after,
            pointer_x,
            pointer_y,
            mask_radius):
        data, pixel_offset, width, height, signed_height, row_stride, pixel_size = before
        changed_pixels = 0
        for y in range(height):
            source_y = y if signed_height < 0 else height - 1 - y
            row_offset = pixel_offset + source_y * row_stride
            for x in range(width):
                if (x - pointer_x) ** 2 + (y - pointer_y) ** 2 <= mask_radius ** 2:
                    continue
                offset = row_offset + x * pixel_size
                if max(abs(data[offset + channel] - after[0][offset + channel])
                       for channel in range(3)) >= 12:
                    changed_pixels += 1
        return changed_pixels

    @classmethod
    def assert_render_changed_outside_pointer(
            cls,
            before_path,
            after_path,
            panel,
            pointer):
        before = cls.bitmap(before_path)
        after = cls.bitmap(after_path)
        assert before[2:] == after[2:], (before_path, after_path, before[2:], after[2:])
        _, _, width, height, _, _, _ = before
        pointer_x = round((pointer[0] - panel["x"]) * width / panel["width"])
        pointer_y = round((pointer[1] - panel["y"]) * height / panel["height"])
        mask_radius = round(72 * width / panel["width"])
        changed_pixels = cls.changed_pixels_outside_pointer(
            before,
            after,
            pointer_x,
            pointer_y,
            mask_radius,
        )

        minimum_changed_pixels = max(200, width // 4)
        assert changed_pixels >= minimum_changed_pixels, {
            "before": before_path,
            "after": after_path,
            "changedPixels": changed_pixels,
            "minimumChangedPixels": minimum_changed_pixels,
        }

    @classmethod
    def cursor_signature(cls, cursor_path, clean_path, panel, pointer):
        cursor = cls.bitmap(cursor_path)
        clean = cls.bitmap(clean_path)
        assert cursor[2:] == clean[2:], (cursor_path, clean_path)
        _, _, width, height, signed_height, row_stride, pixel_size = cursor
        pointer_x = round((pointer[0] - panel["x"]) * width / panel["width"])
        pointer_y = round((pointer[1] - panel["y"]) * height / panel["height"])
        radius = round(28 * width / panel["width"])
        signature = set()
        for y in range(max(0, pointer_y - radius), min(height, pointer_y + radius + 1)):
            source_y = y if signed_height < 0 else height - 1 - y
            row_offset = cursor[1] + source_y * row_stride
            for x in range(max(0, pointer_x - radius), min(width, pointer_x + radius + 1)):
                offset = row_offset + x * pixel_size
                if max(abs(cursor[0][offset + channel] - clean[0][offset + channel])
                       for channel in range(3)) >= 12:
                    signature.add((x - pointer_x, y - pointer_y))
        assert len(signature) >= 20, (cursor_path, len(signature))
        return signature

    @classmethod
    def assert_vertical_resize_cursor(cls, cursor_path, clean_path, panel, pointer):
        signature = cls.cursor_signature(cursor_path, clean_path, panel, pointer)
        xs = [point[0] for point in signature]
        ys = [point[1] for point in signature]
        width = max(xs) - min(xs) + 1
        height = max(ys) - min(ys) + 1
        vertical_core = {
            y for x, y in signature
            if -2 <= x <= 2
        }
        assert (min(xs) <= -8
                and max(xs) >= 8
                and min(ys) <= -8
                and max(ys) >= 8
                and height >= 30
                and len(vertical_core) >= 20), {
            "cursor": cursor_path,
            "cursorWidth": width,
            "cursorHeight": height,
            "verticalCoreHeight": len(vertical_core),
            "cursorBounds": (min(xs), max(xs), min(ys), max(ys)),
        }

    @classmethod
    def assert_centered_cross_cursor(cls, cursor_path, clean_path, panel, pointer):
        signature = cls.cursor_signature(cursor_path, clean_path, panel, pointer)
        xs = [point[0] for point in signature]
        ys = [point[1] for point in signature]
        width = max(xs) - min(xs) + 1
        height = max(ys) - min(ys) + 1
        assert (min(xs) <= -4
                and max(xs) >= 4
                and min(ys) <= -4
                and max(ys) >= 4
                and width * 3 >= height * 2
                and height * 3 >= width * 2), {
            "cursor": cursor_path,
            "cursorWidth": width,
            "cursorHeight": height,
            "cursorBounds": (min(xs), max(xs), min(ys), max(ys)),
        }

    def open_editor(self, node_id, trimesh=False):
        command = "openMeshPopup" if trimesh else "openNodeEditor"
        self.command({"command": command, "nodeId": node_id})
        self.target(f"expanded:{node_id}")
        return self.inspect(node_id)

    def inspect(self, node_id):
        return self.command({"command": "inspectNodeControls", "nodeId": node_id})

    def inspect_until(self, node_id, predicate, timeout_seconds=0.1):
        deadline = time.monotonic() + timeout_seconds
        state = self.inspect(node_id)
        while not predicate(state) and time.monotonic() < deadline:
            time.sleep(0.005)
            state = self.inspect(node_id)
        return state

    def target(self, target_id):
        deadline = time.monotonic() + 1.0
        while True:
            targets = self.command({"command": "inspectPointerTargets"})["targets"]
            target = next((candidate for candidate in targets
                           if candidate["id"] == target_id), None)
            if (target is not None
                    and target.get("nativeReady", True)
                    and "screenBounds" in target):
                return target["screenBounds"]
            if time.monotonic() >= deadline:
                raise AssertionError(f"native pointer target is not ready: {target_id}")
            time.sleep(0.01)

    def graph_state(self):
        return self.command({"command": "snapshotState"})

    def graph_state_until(self, predicate, timeout_seconds=0.1):
        deadline = time.monotonic() + timeout_seconds
        state = self.graph_state()
        while not predicate(state) and time.monotonic() < deadline:
            time.sleep(0.005)
            state = self.graph_state()
        return state

    def cursor_until(self, expected):
        deadline = time.monotonic() + 0.3
        cursor = self.command({"command": "inspectPointerCursor"})
        while cursor["cursor"] != expected and time.monotonic() < deadline:
            time.sleep(0.01)
            cursor = self.command({"command": "inspectPointerCursor"})
        assert cursor["cursor"] == expected, cursor

    @staticmethod
    def causal_sequence(state):
        return max((int(event["sequence"]) for event in state["causalUpdates"]), default=0)

    @staticmethod
    def causal_events_since(state, sequence):
        return [
            event for event in state["causalUpdates"]
            if int(event["sequence"]) > sequence
        ]

    @staticmethod
    def assert_causal_exactly_once(events, context):
        assert not any(event["phase"] == "InvariantViolation" for event in events), (
            context,
            events,
        )
        completed = {}
        for event in events:
            if event["phase"] != "Completed":
                continue
            key = (event["editId"], event["nodeId"], event["product"])
            completed[key] = completed.get(key, 0) + 1
        duplicates = {key: count for key, count in completed.items() if count > 1}
        assert not duplicates, (context, duplicates)

    def key_chord(self, key, shift=False):
        self.focus_app()
        modifiers = "{command down, shift down}" if shift else "{command down}"
        subprocess.run([
            "osascript",
            "-e",
            f'tell application "System Events" to keystroke "{key}" using {modifiers}',
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def press_native_delete(self):
        self.focus_app()
        subprocess.run([
            "osascript", "-e", 'tell application "System Events" to key code 51'
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def press_native_key(self, key, shift=False):
        self.focus_app()
        key_codes = {
            "left": 123,
            "right": 124,
            "down": 125,
            "up": 126,
            "space": 49,
            "escape": 53,
        }
        if key in key_codes:
            event = f"key code {key_codes[key]}"
        else:
            event = f'keystroke "{key}"'
        if shift:
            event += " using {shift down}"
        subprocess.run([
            "osascript",
            "-e",
            f'tell application "System Events" to {event}',
        ], check=True)
        time.sleep(SETTLE_SECONDS)

    def create_from_palette(self, section_index, entry_index):
        canvas = self.target("canvas")
        category = {4: "Control", 5: "FX"}[section_index]
        menu = self.point(self.target("palette:" + category), .5, .5)
        self.click(f"c:{menu[0]},{menu[1]}", "w:250",
                   *(["kp:arrow-down"] * (entry_index + 1)), "kp:return")
        self.primary_click(self.point(canvas, .45, .55))
        state = self.graph_state()
        assert state["selectedNodeId"], (section_index, entry_index,
                                         state["documentFile"], state["editStatusMessage"])
        return state["selectedNodeId"]

    @staticmethod
    def point(bounds, x, y):
        return (
            round(bounds["x"] + bounds["width"] * x),
            round(bounds["y"] + bounds["height"] * y),
        )

    @staticmethod
    def parameters(state):
        return {parameter["id"]: parameter["value"] for parameter in state["parameters"]}

    @staticmethod
    def node_preview(state, node_id):
        return next(
            preview for preview in state["previewStats"]
            if preview["nodeId"] == node_id
        )

    @staticmethod
    def flat_snapshot(state):
        snapshot = dict(state["model"]["state"])
        selected_id = state.get("editor", {}).get("selectedVertexId")
        current = state.get("effect2D", {}).get("panelState", {}).get("currentVertex")
        if selected_id is not None:
            snapshot["selection"] = selected_id
        elif current is not None and snapshot.get("vertices"):
            selected = min(
                snapshot["vertices"],
                key=lambda vertex: abs(vertex["x"] - current["x"]) + abs(vertex["y"] - current["y"]),
            )
            snapshot["selection"] = selected["id"]
        else:
            snapshot["selection"] = None
        return snapshot

    @staticmethod
    def model_revision(state):
        return int(state["model"]["revision"])

    @staticmethod
    def trimesh_model(state):
        return state["model"]["mesh"]

    @staticmethod
    def assert_serialized_mesh_equal(expected, actual, path="mesh", abs_tol=1.0e-5):
        if isinstance(expected, dict):
            assert isinstance(actual, dict), (path, expected, actual)
            assert actual.keys() == expected.keys(), (
                path,
                sorted(expected.keys()),
                sorted(actual.keys()),
            )
            for key, value in expected.items():
                NativeEditSmoke.assert_serialized_mesh_equal(
                    value,
                    actual[key],
                    f"{path}.{key}",
                    abs_tol,
                )
            return

        if isinstance(expected, list):
            assert isinstance(actual, list), (path, expected, actual)
            assert len(actual) == len(expected), (path, len(expected), len(actual))
            for index, value in enumerate(expected):
                NativeEditSmoke.assert_serialized_mesh_equal(
                    value,
                    actual[index],
                    f"{path}[{index}]",
                    abs_tol,
                )
            return

        if isinstance(expected, float):
            assert isinstance(actual, (int, float)) and not isinstance(actual, bool), (
                path,
                expected,
                actual,
            )
            assert math.isclose(expected, float(actual), rel_tol=0.0, abs_tol=abs_tol), (
                path,
                expected,
                actual,
            )
            return

        assert actual == expected, (path, expected, actual)

    @staticmethod
    def selected_vertex_parameters(state):
        return {
            parameter["id"]: float(parameter["value"])
            for parameter in state["effect2D"]["panelState"]["selectedVertexParameters"]
        }

    @staticmethod
    def displayed_y_at_x(points, x, y_key):
        ordered = sorted(points, key=lambda point: point["x"])
        before = max(
            (point for point in ordered if point["x"] <= x),
            key=lambda point: point["x"],
        )
        after = min(
            (point for point in ordered if point["x"] >= x),
            key=lambda point: point["x"],
        )
        if after["x"] == before["x"]:
            return before[y_key]
        portion = (x - before["x"]) / (after["x"] - before["x"])
        return before[y_key] + portion * (after[y_key] - before[y_key])

    @staticmethod
    def assert_trimesh_slice(state, context):
        trimesh = state["trimesh"]
        assert trimesh["sliceSampleCount"] > 1, (context, trimesh)
        assert trimesh["sliceAbsoluteSum"] > 1.0e-4, (context, trimesh)
        assert trimesh["sliceMaximum"] - trimesh["sliceMinimum"] > 1.0e-4, (context, trimesh)
        assert trimesh["panelSampleCount"] > 1, (context, trimesh)
        assert trimesh["panelInterceptCount"] > 1, (context, trimesh)
        assert trimesh["panelAbsoluteSum"] > 1.0e-4, (context, trimesh)
        assert trimesh["panelMaximum"] - trimesh["panelMinimum"] > 1.0e-4, (context, trimesh)

    def audio_samples(self, frame_count=128):
        return self.command({"command": "captureAudio", "frames": frame_count})["samples"]

    @staticmethod
    def assert_audio_changed(before, after, context):
        assert len(before) == len(after)
        maximum_delta = max(abs(float(lhs) - float(rhs)) for lhs, rhs in zip(before, after))
        assert maximum_delta > 1.0e-5, (context, maximum_delta)

    @staticmethod
    def has_edge(state, source_node, source_port, dest_node, dest_port):
        return any(
            edge["sourceNodeId"] == source_node
            and edge["sourcePortId"] == source_port
            and edge["destNodeId"] == dest_node
            and edge["destPortId"] == dest_port
            for edge in state["edges"]
        )

    @staticmethod
    def node_bounds(state, node_id):
        return next(node["bounds"] for node in state["nodes"] if node["id"] == node_id)

    @staticmethod
    def horizontal_gap(left, right):
        return float(right["x"]) - float(left["x"] + left["width"])

    def graph_authoring_sequence(self):
        initial = self.graph_state()
        assert initial["compileSucceeded"]

        fft_edge_index = next(
            index for index, edge in enumerate(initial["edges"])
            if edge["sourceNodeId"] == "waveMesh"
            and edge["destNodeId"] == "fft"
        )
        cable_before = self.target(f"edge:{fft_edge_index}")
        fft_node = self.target("node:fft")
        fft_source = self.point(fft_node, 0.5, 0.15)
        fft_destination = (fft_source[0] + 120, fft_source[1] + 80)
        self.drag_and_hold(fft_source, fft_destination)
        cable_during_drag = self.target(f"edge:{fft_edge_index}")
        assert cable_during_drag != cable_before, (cable_before, cable_during_drag)
        self.capture("authoring-cable-drag", self.target("canvas"))
        self.release_drag(fft_destination)
        self.key_chord("z")

        created_envelope = self.create_from_palette(4, 2)
        assert created_envelope not in {node["id"] for node in initial["nodes"]}, created_envelope
        self.command({
            "command": "setNodeParameter",
            "nodeId": created_envelope,
            "parameterId": "purpose",
            "label": "Purpose",
            "value": "scratch",
        })
        created = self.graph_state()
        assert created["nodeCount"] == initial["nodeCount"] + 1

        envelope_output = self.target(f"output:{created_envelope}.env")
        scratch_input = self.target("input:waveMesh.scratch")
        self.drag(
            self.point(envelope_output, 0.5, 0.5),
            self.point(scratch_input, 0.5, 0.5),
        )
        connected = self.graph_state_until(
            lambda state: self.has_edge(state, created_envelope, "env", "waveMesh", "scratch"))
        assert connected["compileSucceeded"]
        assert self.has_edge(connected, created_envelope, "env", "waveMesh", "scratch")
        assert not self.has_edge(connected, "scratchEnv", "env", "waveMesh", "scratch")

        self.key_chord("z")
        undone_connection = self.graph_state_until(
            lambda state: self.has_edge(state, "scratchEnv", "env", "waveMesh", "scratch")
        )
        assert self.has_edge(undone_connection, "scratchEnv", "env", "waveMesh", "scratch")
        assert not self.has_edge(undone_connection, created_envelope, "env", "waveMesh", "scratch")

        self.key_chord("z", shift=True)
        redone_connection = self.graph_state_until(
            lambda state: self.has_edge(state, created_envelope, "env", "waveMesh", "scratch")
        )
        assert self.has_edge(redone_connection, created_envelope, "env", "waveMesh", "scratch")

        saved_path = os.path.join(self.render_capture_dir, "cycle-v2-native-authoring.cyclegraph")
        self.command({"command": "saveGraph", "path": saved_path})
        self.command({"command": "openGraph", "path": saved_path})
        reloaded = self.graph_state()
        assert reloaded["compileSucceeded"]
        assert reloaded["nodeCount"] == created["nodeCount"]
        assert self.has_edge(reloaded, created_envelope, "env", "waveMesh", "scratch")

        created_node = self.target(f"node:{created_envelope}")
        self.primary_click(self.point(created_node, 0.5, 0.5))
        self.press_native_delete()
        deleted = self.graph_state()
        assert deleted["nodeCount"] == initial["nodeCount"]
        assert not any(node["id"] == created_envelope for node in deleted["nodes"])

        self.key_chord("z")
        restored = self.graph_state_until(
            lambda state: any(node["id"] == created_envelope for node in state["nodes"])
        )
        assert restored["nodeCount"] == initial["nodeCount"] + 1
        assert self.has_edge(restored, created_envelope, "env", "waveMesh", "scratch")

        self.key_chord("z", shift=True)
        deleted_again = self.graph_state_until(
            lambda state: not any(node["id"] == created_envelope for node in state["nodes"])
        )
        assert deleted_again["nodeCount"] == initial["nodeCount"]

        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph"),
        })

        insertion_initial = self.graph_state()
        created_delay = self.create_from_palette(5, 5)
        assert created_delay not in {node["id"] for node in insertion_initial["nodes"]}
        delay_node = self.target(f"node:{created_delay}")
        wave_output = self.target("output:globalInput.time")
        fft_input = self.target("input:waveshaper.time")
        cable_midpoint = (
            round((self.point(wave_output, 0.5, 0.5)[0] + self.point(fft_input, 0.5, 0.5)[0]) * 0.5),
            round((self.point(wave_output, 0.5, 0.5)[1] + self.point(fft_input, 0.5, 0.5)[1]) * 0.5),
        )
        self.drag(self.point(delay_node, 0.5, 0.5), cable_midpoint)
        inserted = self.graph_state()
        assert inserted["compileSucceeded"]
        assert inserted["nodeCount"] == insertion_initial["nodeCount"] + 1
        assert inserted["edgeCount"] == insertion_initial["edgeCount"] + 1
        assert not self.has_edge(inserted, "globalInput", "time", "waveshaper", "time")
        assert self.has_edge(inserted, "globalInput", "time", created_delay, "time")
        assert self.has_edge(inserted, created_delay, "time", "waveshaper", "time")
        wave_bounds = self.node_bounds(inserted, "globalInput")
        delay_bounds = self.node_bounds(inserted, created_delay)
        fft_bounds = self.node_bounds(inserted, "waveshaper")
        assert self.horizontal_gap(wave_bounds, delay_bounds) >= 55.9
        assert self.horizontal_gap(delay_bounds, fft_bounds) >= 55.9

        self.key_chord("z")
        insertion_undone = self.graph_state_until(
            lambda state: self.has_edge(state, "globalInput", "time", "waveshaper", "time")
        )
        assert self.has_edge(insertion_undone, "globalInput", "time", "waveshaper", "time")
        assert not self.has_edge(insertion_undone, "globalInput", "time", created_delay, "time")

        self.key_chord("z", shift=True)
        insertion_redone = self.graph_state_until(
            lambda state: self.has_edge(state, "globalInput", "time", created_delay, "time")
        )
        assert self.has_edge(insertion_redone, "globalInput", "time", created_delay, "time")
        assert self.has_edge(insertion_redone, created_delay, "time", "waveshaper", "time")
        redone_wave_bounds = self.node_bounds(insertion_redone, "globalInput")
        redone_delay_bounds = self.node_bounds(insertion_redone, created_delay)
        redone_fft_bounds = self.node_bounds(insertion_redone, "waveshaper")
        assert self.horizontal_gap(redone_wave_bounds, redone_delay_bounds) >= 55.9
        assert self.horizontal_gap(redone_delay_bounds, redone_fft_bounds) >= 55.9

        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph"),
        })
        reset = self.graph_state()
        assert reset["nodeCount"] == initial["nodeCount"]
        assert reset["edgeCount"] == initial["edgeCount"]
        assert reset["compileSucceeded"]

    def hover_cursor_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(
                REPO,
                "cycle-v2",
                "content",
                "presets",
                "stengah.cyclegraph",
            ),
        })
        time.sleep(0.2)
        pan = self.target("node:magnitudeLayer1Process")
        pan_before = self.node_bounds(self.graph_state(), "magnitudeLayer1Process")
        pan_value_before = float(self.parameters(self.inspect("magnitudeLayer1Process"))["pan"])

        self.move_pointer(self.point(pan, 0.5, 0.5))
        self.cursor_until("upDownResize")

        for _ in range(3):
            self.move_pointer(self.point(pan, 0.5, 0.05))
            self.cursor_until("move")
            self.move_pointer(self.point(pan, 0.5, 0.5))
            self.cursor_until("upDownResize")

        dial = self.point(pan, 0.5, 0.5)
        self.drag(dial, (dial[0], dial[1] - 45))
        pan_value_after = float(self.parameters(self.inspect("magnitudeLayer1Process"))["pan"])
        assert abs(pan_value_after - pan_value_before) > 0.05, (
            pan_value_before,
            pan_value_after,
        )

        ring = self.point(pan, 0.5, 0.05)
        self.drag(ring, (ring[0], ring[1] - 30))
        pan_after = self.node_bounds(self.graph_state(), "magnitudeLayer1Process")
        assert pan_after["y"] < pan_before["y"] - 10.0, (pan_before, pan_after)

        self.open_editor("magnitudeLayer1", trimesh=True)
        morph = self.target("expanded:magnitudeLayer1.trimeshMorphRail.yellow")
        self.move_pointer(self.point(morph, 0.5, 0.5))

        waveshaper = self.target("node:waveshaper")
        waveshaper_before = self.node_bounds(self.graph_state(), "waveshaper")
        source = self.point(waveshaper, 0.1, 0.5)
        self.drag(source, (source[0], source[1] + 30))
        waveshaper_after = self.node_bounds(self.graph_state(), "waveshaper")
        assert waveshaper_after["y"] > waveshaper_before["y"] + 10.0, (
            waveshaper_before,
            waveshaper_after,
        )
        self.move_pointer(self.point(morph, 0.5, 0.5))

    def effect2d_sequence(self):
        initial_audio = self.audio_samples()
        state = self.open_editor("waveshaper")
        panel = self.target("expanded:waveshaper.panel2D")
        initial = self.flat_snapshot(state)

        def open_phase(vertices):
            phases = sorted(vertex["x"] for vertex in vertices)
            left, right = max(zip(phases, phases[1:]), key=lambda pair: pair[1] - pair[0])
            return (left + right) * 0.5

        def panel_position(x, y):
            zoom = self.inspect("waveshaper")["effect2D"]["panelState"]["zoom"]
            return self.point(
                panel,
                (x - zoom["x"]) / zoom["w"],
                1.0 - (y - zoom["y"]) / zoom["h"],
            )

        def hovered_vertex_id(inspection):
            current = inspection["effect2D"]["panelState"].get("currentVertex")
            if current is None:
                return None
            vertices = self.flat_snapshot(inspection)["vertices"]
            closest = min(
                vertices,
                key=lambda vertex: abs(vertex["x"] - current["x"])
                + abs(vertex["y"] - current["y"]),
            )
            assert abs(closest["x"] - current["x"]) < 1.0e-6
            assert abs(closest["y"] - current["y"]) < 1.0e-6
            return closest["id"]

        def acquire_vertex(vertex):
            nominal = panel_position(vertex["x"], vertex["y"])
            self.move_pointer((1, 1))
            self.move_pointer(nominal)
            inspection = self.inspect("waveshaper")
            hovered_id = hovered_vertex_id(inspection)
            assert hovered_id == vertex["id"], (
                "Waveshaper vertex was not acquired",
                vertex,
                hovered_id,
                inspection["effect2D"]["panelState"],
            )
            print(f"[waveshaper] acquired vertex {hovered_id}", flush=True)
            return nominal, inspection

        add_at = panel_position(open_phase(initial["vertices"]), 0.32)
        self.click(f"rc:{add_at[0]},{add_at[1]}")
        added = self.flat_snapshot(self.inspect("waveshaper"))
        assert len(added["vertices"]) == len(initial["vertices"]) + 1
        added_vertex = next(vertex for vertex in added["vertices"] if vertex["id"] not in {
            vertex["id"] for vertex in initial["vertices"]
        })

        panel = self.target("expanded:waveshaper.panel2D")
        source, acquired = acquire_vertex(added_vertex)
        assert hovered_vertex_id(acquired) == added_vertex["id"]
        destination = panel_position(min(0.85, added_vertex["x"] + 0.16), min(0.85, added_vertex["y"] + 0.16))
        before_vertex_drag = {
            vertex["id"]: vertex
            for vertex in self.flat_snapshot(acquired)["vertices"]
            if vertex["id"] != added_vertex["id"]
        }
        self.drag(source, destination)
        moved_state = self.inspect_until(
            "waveshaper",
            lambda state: abs(next(
                vertex for vertex in self.flat_snapshot(state)["vertices"]
                if vertex["id"] == added_vertex["id"]
            )["x"] - added_vertex["x"]) > 0.02,
        )
        moved = self.flat_snapshot(moved_state)
        moved_vertex = next(vertex for vertex in moved["vertices"] if vertex["id"] == added_vertex["id"])
        assert abs(moved_vertex["x"] - added_vertex["x"]) > 0.02, (
            "new Waveshaper vertex did not move",
            added_vertex,
            moved_vertex,
            source,
            destination,
            moved_state["effect2D"]["panelState"],
        )
        assert moved["selection"] == added_vertex["id"]
        for peer in moved["vertices"]:
            if peer["id"] == added_vertex["id"]:
                continue
            assert peer == before_vertex_drag[peer["id"]], (
                "Waveshaper drag changed a peer vertex",
                added_vertex,
                before_vertex_drag[peer["id"]],
                peer,
            )

        reshaped = moved
        used_vertex_ids = set()
        for polarity in (1, -1):
            direction = "upward" if polarity > 0 else "downward"
            def polarity_candidates():
                current_inspection = self.inspect("waveshaper")
                current = self.flat_snapshot(current_inspection)
                current_zoom = current_inspection["effect2D"]["panelState"]["zoom"]
                vertices = {vertex["x"]: vertex for vertex in current["vertices"]}
                found = []
                internal_vertices = sorted(vertices.values(), key=lambda item: item["x"])[1:-1]
                for point in current_inspection["effect2D"]["panelState"]["waveformPoints"]:
                    display_x = (point["x"] - current_zoom["x"]) / current_zoom["w"]
                    display_y = 1.0 - (point["y"] - current_zoom["y"]) / current_zoom["h"]
                    if not (0.02 < display_x < 0.98 and 0.02 < display_y < 0.98):
                        continue
                    by_horizontal_distance = sorted(
                        internal_vertices,
                        key=lambda item: abs(item["x"] - point["x"]),
                    )
                    vertex = by_horizontal_distance[0]
                    if (len(by_horizontal_distance) > 1
                            and abs(by_horizontal_distance[1]["x"] - point["x"])
                            - abs(vertex["x"] - point["x"]) < 0.02):
                        continue
                    vertical_delta = vertex["y"] - point["y"]
                    if (vertical_delta * polarity > 0.06
                            and vertex["curve"] < 0.9
                            and vertex["id"] not in used_vertex_ids):
                        found.append((abs(vertical_delta), point, vertex))
                return found

            candidates = polarity_candidates()
            if not candidates:
                current = self.flat_snapshot(self.inspect("waveshaper"))
                movable = [
                    vertex for vertex in sorted(current["vertices"], key=lambda item: item["x"])[1:-1]
                    if vertex["id"] not in used_vertex_ids and vertex["curve"] < 0.9
                ]
                if movable:
                    control_vertex = movable[0]
                    print(
                        f"[waveshaper] arrange {direction} curve-drag precondition",
                        flush=True,
                    )
                    source = panel_position(control_vertex["x"], control_vertex["y"])
                    destination = panel_position(control_vertex["x"], 0.85 if polarity > 0 else 0.2)
                    self.click(f"m:{source[0]},{source[1]}")
                    self.drag(source, destination)
                    candidates = polarity_candidates()
                else:
                    before_add = current
                    add_position = panel_position(
                        open_phase(before_add["vertices"]), 0.85 if polarity > 0 else 0.2
                    )
                    self.click(f"rc:{add_position[0]},{add_position[1]}")
                    after_add = self.flat_snapshot(self.inspect("waveshaper"))
                    assert any(vertex["id"] not in {
                        item["id"] for item in before_add["vertices"]
                    } for vertex in after_add["vertices"])
                    candidates = polarity_candidates()
                    assert candidates, ("missing curve polarity after insertion", polarity)
            assert candidates, ("missing curve polarity", polarity)
            _, curve_point, control_vertex = max(candidates, key=lambda item: item[0])
            used_vertex_ids.add(control_vertex["id"])

            curve_start = panel_position(curve_point["x"], curve_point["y"])
            if polarity == 1:
                current_panel = self.inspect("waveshaper")["effect2D"]["panelState"]
                current_zoom = current_panel["zoom"]
                projected_waveform = [
                    (
                        (point["x"] - current_zoom["x"]) / current_zoom["w"],
                        1.0 - (point["y"] - current_zoom["y"]) / current_zoom["h"],
                    )
                    for point in current_panel["waveformPoints"]
                ]
                projected_vertices = [
                    (
                        (vertex["x"] - current_zoom["x"]) / current_zoom["w"],
                        1.0 - (vertex["y"] - current_zoom["y"]) / current_zoom["h"],
                    )
                    for vertex in self.flat_snapshot(
                        self.inspect("waveshaper"))["vertices"]
                ]
                blank_fraction = max(
                    (
                        (x / 10.0, y / 10.0)
                        for x in range(1, 10)
                        for y in range(1, 10)
                    ),
                    key=lambda candidate: min(
                        (candidate[0] - point[0]) ** 2
                        + (candidate[1] - point[1]) ** 2
                        for point in projected_waveform + projected_vertices
                    ),
                )
                blank = self.point(panel, *blank_fraction)
                self.move_pointer((1, 1))
                self.move_pointer(blank)
                blank_state = self.inspect("waveshaper")["effect2D"]["panelState"]
                assert not blank_state["curveHover"], "curve hover remained active away from the curve"
                assert not blank_state["curveResizeCursor"], "curve cursor remained active away from the curve"
                self.capture("effect2d-before-hover", panel)
            self.move_pointer((1, 1))
            self.move_pointer(curve_start)
            hover_state = self.inspect("waveshaper")["effect2D"]["panelState"]
            assert hover_state["curveHover"], ("curve hover callback missing", polarity)
            assert hover_state["curveResizeCursor"], ("curve resize cursor missing", polarity)
            self.cursor_until("upDownResize")
            if polarity == 1:
                self.capture("effect2d-after-hover", panel)
            hovered_vertex = hover_state["currentVertex"]
            before_drag = self.flat_snapshot(self.inspect("waveshaper"))
            control_vertex = min(
                before_drag["vertices"],
                key=lambda item: abs(item["x"] - hovered_vertex["x"]) + abs(item["y"] - hovered_vertex["y"]),
            )
            assert (control_vertex["y"] - curve_point["y"]) * polarity > 0.06, (
                polarity,
                curve_point,
                hovered_vertex,
                control_vertex,
                hover_state,
            )
            print(f"[waveshaper] drag curve {direction} toward control vertex", flush=True)
            self.capture(f"waveshaper-{direction}-before-curve-drag", panel)
            curve_end = panel_position(
                curve_point["x"] + (control_vertex["x"] - curve_point["x"]) * 1.2,
                curve_point["y"] + (control_vertex["y"] - curve_point["y"]) * 1.2,
            )
            self.drag(curve_start, curve_end, force_curve_reshape=True)
            reshaped_state = self.inspect_until(
                "waveshaper",
                lambda state: next(
                    vertex for vertex in self.flat_snapshot(state)["vertices"]
                    if vertex["id"] == control_vertex["id"]
                )["curve"] > control_vertex["curve"] + 0.01,
            )
            reshaped = self.flat_snapshot(reshaped_state)
            reshaped_vertex = next(
                vertex for vertex in reshaped["vertices"] if vertex["id"] == control_vertex["id"]
            )
            assert reshaped_vertex["curve"] > control_vertex["curve"] + 0.01, (
                polarity, control_vertex["curve"], reshaped_vertex["curve"]
            )
            self.capture(f"waveshaper-{direction}-after-curve-drag", panel)

        vertex_to_delete = reshaped["selection"]
        assert vertex_to_delete > 0
        selected_vertex = next(item for item in reshaped["vertices"] if item["id"] == vertex_to_delete)
        selected_point = panel_position(selected_vertex["x"], selected_vertex["y"])
        self.click(f"c:{selected_point[0]},{selected_point[1]}", "w:60", "kp:delete")
        deleted = self.flat_snapshot(self.inspect("waveshaper"))
        assert all(item["id"] != vertex_to_delete for item in deleted["vertices"])

        second_add = panel_position(open_phase(deleted["vertices"]), 0.68)
        self.click(f"rc:{second_add[0]},{second_add[1]}")
        final = self.flat_snapshot(self.inspect("waveshaper"))
        assert len(final["vertices"]) == len(deleted["vertices"]) + 1
        self.assert_audio_changed(initial_audio, self.audio_samples(), "Waveshaper downstream output")

    def cube_faces_sequence(self, node_ids=("env", "waveMesh")):
        self.command({"command": "openGraph",
                "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph")})
        names = ("yellow", "red", "blue")
        for node_id in node_ids:
            self.open_editor(node_id)
            self.command({"command": "pointer", "event": "click",
                    "targetId": f"expanded:{node_id}.meshDimensions.three",
                    "waitForIdle": True, "idleDelayMs": 150})
            for held, name in enumerate(names):
                before = self.inspect(node_id)
                initial = {axis: float(self.parameters(before)[axis]) for axis in names}
                if node_id == "waveMesh":
                    shown = {item["id"]: item["value"] for item in before["morphSliders"]}
                else:
                    shown = {axis: before["effect2D"]["display" + axis.title() + "Morph"] for axis in names}
                before_graph = self.graph_state()
                before_edit = max(int(event["editId"]) for event in before_graph["causalUpdates"])
                target = next(target for target in self.command({"command": "inspectPointerTargets"})["targets"]
                        if target["id"] == f"expanded:{node_id}.morphFace.{name}")
                source = self.point(target["screenBounds"], 0.5, 0.5)
                axes = [axis for axis in names if axis != name]
                first = target["firstVector"]
                second = target["secondVector"]
                self.move_pointer(source)
                self.begin_drag(source)
                selected = self.inspect(node_id)
                if node_id == "env":
                    for axis in names:
                        assert abs(selected["effect2D"]["display" + axis.title() + "Morph"] - shown[axis]) < 0.0011, (
                                "Envelope cube press jumped", axis,
                                selected["effect2D"]["display" + axis.title() + "Morph"], shown[axis])
                for amount in (0.12, 0.24):
                    destination = (round(source[0] + amount * (first["x"] + second["x"])),
                            round(source[1] + amount * (first["y"] + second["y"])))
                    self.move_held_drag(source, destination)
                    current = self.inspect(node_id)
                    if node_id == "env":
                        values = {axis: current["effect2D"]["display" + axis.title() + "Morph"] for axis in names}
                        for axis in names:
                            effective = current["effect2D"]["effective" + axis.title() + "Morph"]
                            assert abs(effective - values[axis]) < .0011, (
                                    "Envelope held cursor/panel mismatch", name, axis, effective, values[axis])
                        for axis in axes:
                            assert abs(current["effect2D"][axis + "Morph"] - values[axis]) < .0011, (
                                    "Envelope held edit differs from cursor", name, axis, values)
                    else:
                        values = {item["id"]: item["value"] for item in current["morphSliders"]}
                        assert current["trimesh"]["surfaceRebuildCount"] == before["trimesh"]["surfaceRebuildCount"]
                    held_graph = self.graph_state()
                    for field in ("documentRevision", "documentGraphRevision", "graphRevision"):
                        assert held_graph[field] == before_graph[field], (node_id, name, field)
                    assert current["model"] == before["model"], (node_id, name)
                    assert held_graph["performance"]["audioPlanCopyCount"] == before_graph["performance"]["audioPlanCopyCount"], (
                            node_id, name)
                    if node_id == "waveMesh":
                        assert max(int(event["editId"]) for event in held_graph["causalUpdates"]) == before_edit
                    assert abs(values[name] - shown[name]) < 0.0001, (node_id, name, values, shown)
                    for axis in axes:
                        assert abs(values[axis] - min(1, shown[axis] + amount)) < 0.035, (node_id, name, axis, values, shown)
                self.release_drag(destination)
                after = self.inspect_until(node_id, lambda inspected:
                        all(abs(float(self.parameters(inspected)[axis]) - min(1, shown[axis] + .24)) < .035
                                for axis in axes),
                        timeout_seconds=0.5)
                if node_id == "env":
                    assert after["model"]["state"]["mesh"] == before["model"]["state"]["mesh"]
                    for axis in names:
                        for prefix in ("display", "effective"):
                            assert abs(after["effect2D"][prefix + axis.title() + "Morph"] - values[axis]) < .0011, (
                                    "Envelope cube release snapped back", name, axis,
                                    after["effect2D"][prefix + axis.title() + "Morph"], values[axis])
                else:
                    assert self.trimesh_model(after) == self.trimesh_model(before)
                for axis in axes:
                    assert abs(float(self.parameters(after)[axis]) - min(1, shown[axis] + .24)) < .035, (
                            node_id, name, axis, self.parameters(after), shown)
                assert abs(float(self.parameters(after)[name]) - initial[name]) < 0.0001
                if node_id == "waveMesh":
                    assert self.parameters(after)["primaryAxis"] == self.parameters(before)["primaryAxis"]
                self.capture(f"cube-{node_id}-{name}", self.target(f"expanded:{node_id}"))
                self.key_chord("z")
                undone = self.inspect_until(node_id, lambda inspected:
                        all(abs(float(self.parameters(inspected)[axis]) - initial[axis]) < 0.0001 for axis in names),
                        timeout_seconds=0.5)
                for axis in names:
                    assert abs(float(self.parameters(undone)[axis]) - initial[axis]) < 0.0001

    def envelope_feedback_sequence(self):
        self.command({"command": "openGraph",
                "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph")})
        self.command({"command": "resizeWindow", "width": 1400, "height": 900})
        initial = self.open_editor("env")
        panel = self.target("expanded:env.panel2D")
        panel_state = initial["effect2D"]["panelState"]
        zoom = panel_state["zoom"]
        before = self.graph_state()

        def vertex_point(intercept):
            return self.point(panel,
                    (intercept["x"] - zoom["x"]) / zoom["w"],
                    1 - (intercept["y"] - zoom["y"]) / zoom["h"])

        def assert_presentation_only(context):
            state = self.inspect("env")
            graph = self.graph_state()
            for field in ("documentRevision", "documentGraphRevision", "graphRevision"):
                assert graph[field] == before[field], (context, field, before[field], graph[field])
            assert self.model_revision(state) == self.model_revision(initial), context
            assert state["model"]["state"] == initial["model"]["state"], context
            assert max((int(event["editId"]) for event in graph["causalUpdates"]), default=0) == max(
                    (int(event["editId"]) for event in before["causalUpdates"]), default=0), context
            current_panel = state["effect2D"]["panelState"]
            assert current_panel["rasterizerRefreshCount"] == panel_state["rasterizerRefreshCount"], context
            assert current_panel["morphSurface"]["rebuildCount"] == panel_state["morphSurface"]["rebuildCount"], context
            assert current_panel["morphSurface"]["snapshotReadbackCount"] == panel_state["morphSurface"]["snapshotReadbackCount"], context
            return current_panel

        # Use actual exported intercepts, including the sloping sustain segment,
        # so highlight feedback is checked independently of authored coordinates.
        for intercept in panel_state["intercepts"][2:4]:
            self.move_pointer(vertex_point(intercept))
            hovered = assert_presentation_only("Envelope vertex hover")
            assert hovered["hasCurrentCube"] and "currentVertex" in hovered, hovered
            assert abs(hovered["currentVertex"]["x"] - intercept["x"]) < .01, (hovered, intercept)
        self.capture("envelope-hover", self.target("expanded:env"))

        source = self.point(panel, .01, .01)
        first = self.point(panel, .55, .65)
        second = self.point(panel, .85, .95)
        self.focus_app()
        # Keep modifier and pointer events in one native input process; cliclick
        # carries its modifier flags within a command sequence.
        selection_input = subprocess.Popen([CLICK, "-w", "20", "kd:shift",
                f"m:{source[0]},{source[1]}", f"dd:{source[0]},{source[1]}",
                f"dm:{first[0]},{first[1]}", "w:1800",
                f"dm:{second[0]},{second[1]}", "w:1800",
                f"du:{second[0]},{second[1]}", "ku:shift"])
        try:
            self.inspect_until("env", lambda state:
                    state["effect2D"]["panelState"]["selectionBox"]["width"] > panel["width"] * .5,
                    timeout_seconds=2)
            first_selection = assert_presentation_only("Envelope held selection")
            assert first_selection["boxSelecting"]
            self.inspect_until("env", lambda state:
                    state["effect2D"]["panelState"]["selectionBox"]["width"] > panel["width"] * .75,
                    timeout_seconds=3)
            second_selection = assert_presentation_only("Envelope second selection update")
            assert second_selection["boxSelecting"]
            assert second_selection["selectionBox"]["width"] > first_selection["selectionBox"]["width"]
            self.capture("envelope-box-selection", self.target("expanded:env"))
            assert selection_input.wait(timeout=5) == 0
        finally:
            if selection_input.poll() is None:
                selection_input.terminate()
                selection_input.wait(timeout=3)
            subprocess.run([CLICK, f"du:{second[0]},{second[1]}", "ku:shift"], check=True)
        time.sleep(SETTLE_SECONDS)
        selected = assert_presentation_only("Envelope selection release")
        assert selected["movingVertexCount"] > 0, selected

        for node_id in ("env", "waveMesh"):
            self.open_editor(node_id)
            self.command({"command": "pointer", "event": "click",
                    "targetId": f"expanded:{node_id}.meshDimensions.two",
                    "waitForIdle": True, "idleDelayMs": 150})
            initial_controls = self.inspect(node_id)
            initial_graph = self.graph_state()
            kind = "envelopeAction" if node_id == "env" else "trimeshMorphSpace"
            target = next(item for item in self.command({"command": "inspectPointerTargets"})["targets"]
                    if item["id"].startswith(f"expanded:{node_id}.{kind}.")
                    and (node_id != "env" or item["id"].endswith(".morphSpace")))
            plane = target["screenBounds"]
            source = self.point(plane, .2, .3)
            self.begin_drag(source)
            previous_cursor = None
            for x, y in ((.4, .45), (.7, .8)):
                destination = self.point(plane, x, y)
                self.move_held_drag(source, destination)
                controls = self.inspect(node_id)
                feedback = controls["effect2D"] if node_id == "env" else controls
                cursor = feedback["morphCursor"]
                if previous_cursor is not None:
                    assert abs(cursor["x"] - previous_cursor["x"]) > 5, (node_id, cursor, previous_cursor)
                    assert abs(cursor["y"] - previous_cursor["y"]) > 5, (node_id, cursor, previous_cursor)
                previous_cursor = cursor
                held_graph = self.graph_state()
                for field in ("documentRevision", "documentGraphRevision", "graphRevision"):
                    assert held_graph[field] == initial_graph[field], (node_id, field)
                assert controls["model"] == initial_controls["model"], node_id
                assert held_graph["performance"]["audioPlanCopyCount"] == initial_graph["performance"]["audioPlanCopyCount"], node_id
                # Envelope records its local curve preview in the causal trace;
                # those tokens do not identify graph/model publications.
                if node_id == "waveMesh":
                    assert max((int(event["editId"]) for event in held_graph["causalUpdates"]), default=0) == max(
                            (int(event["editId"]) for event in initial_graph["causalUpdates"]), default=0), node_id
            self.capture(f"plane-{node_id}-held", self.target(f"expanded:{node_id}"))
            self.release_drag(destination)
            committed = self.graph_state()
            assert committed["documentRevision"] == initial_graph["documentRevision"] + 1, node_id
            final_controls = self.inspect(node_id)
            final_feedback = final_controls["effect2D"] if node_id == "env" else final_controls
            for coordinate in ("x", "y"):
                assert abs(final_feedback["morphCursor"][coordinate] - previous_cursor[coordinate]) < .1, (
                        "Plane cursor snapped back after release", node_id, final_feedback["morphCursor"], previous_cursor)
            if node_id == "env":
                for axis in ("red", "blue"):
                    assert abs(final_feedback["display" + axis.title() + "Morph"]
                            - float(self.parameters(final_controls)[axis])) < .0011, (
                            "Envelope plane release differs from saved position", axis,
                            final_feedback["display" + axis.title() + "Morph"], self.parameters(final_controls)[axis])
            self.key_chord("z")
            restored = self.inspect(node_id)
            assert self.parameters(restored) == self.parameters(initial_controls), node_id

        for width, height, size in ((1400, 900, "normal"), (1100, 800, "compact")):
            self.command({"command": "resizeWindow", "width": width, "height": height})
            for node_id in ("env", "waveMesh"):
                self.open_editor(node_id)
                self.command({"command": "pointer", "event": "click",
                        "targetId": f"expanded:{node_id}.meshDimensions.three",
                        "waitForIdle": True, "idleDelayMs": 150})
                for axis in ("yellow", "red", "blue"):
                    family = "envelopePrimaryAxis" if node_id == "env" else "trimeshPrimaryAxis"
                    self.primary_click(self.point(self.target(f"expanded:{node_id}.{family}.{axis}"), .5, .5))
                    inspected = self.inspect(node_id)
                    surface = inspected["effect2D"]["panelState"]["morphSurface"] if node_id == "env" else inspected["trimesh"]
                    assert surface["primaryViewAxis"] == axis, (node_id, axis, surface)
                    assert surface["primaryAxis"] == ("y" if node_id == "env" else "x"), surface
                    bar = surface["primaryAxisBarBounds"]
                    assert (bar["height"] > bar["width"]) == (node_id == "env"), bar
                    if node_id == "env":
                        assert len(surface["vertexRails"]) >= 3 and surface["maximum"] > .8, surface
                    self.capture(f"surface-{node_id}-{size}-{axis}", self.target(f"expanded:{node_id}"))

    def envelope_scales_sequence(self):
        self.command({"command": "openGraph",
                "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph")})
        self.command({"command": "resizeWindow", "width": 1100, "height": 800,
                "waitForIdle": True, "idleDelayMs": 150})
        self.open_editor("env")
        self.command({"command": "pointer", "event": "click",
                "targetId": "expanded:env.meshDimensions.static", "waitForIdle": True, "idleDelayMs": 150})
        for purpose in ("volume", "control", "pitch", "scratch", "volume"):
            self.command({"command": "pointer", "event": "click",
                    "targetId": "expanded:env.envelopeMode." + purpose,
                    "waitForIdle": True, "idleDelayMs": 150})
            visible = purpose == "volume"
            state = self.inspect("env")
            assert state["effect2D"]["axisScaleVisible"] == visible
            targets = self.command({"command": "inspectPointerTargets"})["targets"]
            target_ids = {target["id"] for target in targets}
            for action in ("linear", "logarithmic"):
                assert ("expanded:env.envelopeAction." + action in target_ids) == visible
            if not visible:
                self.move_pointer(self.point(self.target("expanded:env.panel2D"), 0.5, 0.5))
                self.capture(f"scale-{purpose}-hidden", self.target("expanded:env"))
                continue
            for action in ("logarithmic", "linear"):
                self.move_pointer(self.point(self.target("expanded:env.panel2D"), 0.5, 0.5))
                point = self.point(self.target("expanded:env.envelopeAction." + action), 0.5, 0.5)
                self.move_pointer((point[0] - 3, point[1]))
                self.move_pointer(point)
                self.capture(f"scale-{purpose}-{action}-cursor", self.target("expanded:env"))
                self.click(f"c:{point[0]},{point[1]}")
                expected = action == "logarithmic"
                after = self.inspect_until("env", lambda state: state["effect2D"]["logarithmic"] == expected,
                        timeout_seconds=0.5)
                assert after["effect2D"]["logarithmic"] == expected, (purpose, action)
                self.capture(f"scale-{purpose}-{action}-selected", self.target("expanded:env"))

    def envelope_markers_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph"),
        })
        initial = self.open_editor("env")
        panel = self.target("expanded:env.panel2D")
        state = initial["effect2D"]["panelState"]
        point = state["intercepts"][1]
        zoom = state["zoom"]
        vertex_point = self.point(panel,
                (point["x"] - zoom["x"]) / zoom["w"],
                1.0 - (point["y"] - zoom["y"]) / zoom["h"])
        for marker in ("loop", "sustain"):
            self.primary_click(vertex_point)
            selected = self.inspect_until("env",
                    lambda inspected: inspected["effect2D"]["loopEnabled"],
                    timeout_seconds=0.5)
            assert selected["effect2D"]["loopEnabled"]
            # Leaving the curve must retain the selected point as the marker target.
            self.move_pointer(self.point(panel, 0.92, 0.85))
            before = self.inspect("env")
            selected_key = marker + "Selected"
            self.primary_click(self.point(
                    self.target("expanded:env.envelopeAction." + marker), 0.5, 0.5))
            changed = self.inspect_until("env", lambda inspected:
                    inspected["effect2D"][selected_key] != before["effect2D"][selected_key],
                    timeout_seconds=0.5)
            assert changed["effect2D"][selected_key] != before["effect2D"][selected_key]
            assert changed["model"]["state"]["mesh"] != before["model"]["state"]["mesh"]
            self.key_chord("z")
            undone = self.inspect_until("env", lambda inspected:
                    inspected["model"]["state"] == before["model"]["state"],
                    timeout_seconds=0.5)
            assert undone["model"]["state"] == before["model"]["state"]

    def envelope_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "with-spies.cyclegraph"),
        })
        time.sleep(SETTLE_SECONDS)
        initial_audio = self.audio_samples(2048)
        initial_state = self.open_editor("env")
        if self.graph_state()["probeRefreshMode"] != "On Release":
            refresh_toggle = self.target("probeRefreshMode")
            self.primary_click(self.point(refresh_toggle, 0.5, 0.5))
        assert self.graph_state()["probeRefreshMode"] == "On Release"
        initial_snapshot = initial_state["model"]["state"]
        panel = self.target("expanded:env.panel2D")
        panel_state = initial_state["effect2D"]["panelState"]
        zoom = panel_state["zoom"]
        intercept = panel_state["intercepts"][1]

        def panel_position(x, y):
            return self.point(
                panel,
                (x - zoom["x"]) / zoom["w"],
                1.0 - (y - zoom["y"]) / zoom["h"],
            )

        vertex_point = panel_position(intercept["x"], intercept["y"])
        candidates = sorted(
            (
                point
                for point in panel_state["waveformPoints"]
                if (0.05 < point["displayX"] < 0.95
                        and 0.05 < point["displayY"] < 0.95)
            ),
            key=lambda point: min(
                (point["x"] - candidate["x"]) ** 2
                + (point["y"] - candidate["y"]) ** 2
                for candidate in panel_state["intercepts"]
            ),
        )
        curve_hover = None
        for curve_point in candidates:
            curve_source = self.point(panel, curve_point["displayX"], curve_point["displayY"])
            self.move_pointer((1, 1))
            self.move_pointer(curve_source)
            candidate_hover = self.inspect("env")["effect2D"]["panelState"]
            if not candidate_hover["curveHover"]:
                continue

            control = candidate_hover["currentVertex"]
            if (control["curve"] < 0.9
                    and abs(control["y"] - curve_point["y"]) > 0.06):
                curve_hover = candidate_hover
                break

        assert curve_hover is not None, panel_state
        self.cursor_until("upDownResize")

        self.move_pointer((1, 1))
        curve_away = self.inspect("env")["effect2D"]["panelState"]
        assert not curve_away["curveHover"], curve_away

        self.move_pointer(curve_source)
        curve_before = self.inspect("env")
        curve_revision = self.model_revision(curve_before)
        curve_before_state = curve_before["model"]["state"]
        control_display_y = 1.0 - (control["y"] - zoom["y"]) / zoom["h"]
        curve_destination = self.point(
            panel,
            curve_point["displayX"],
            curve_point["displayY"] + (control_display_y - curve_point["displayY"]) * 0.6,
        )
        self.drag(curve_source, curve_destination, steps=12, step_wait_ms=6)
        curve_after = self.inspect_until(
            "env",
            lambda inspected: self.model_revision(inspected) > curve_revision
            and abs(min(
                inspected["effect2D"]["panelState"]["intercepts"],
                key=lambda candidate: abs(candidate["x"] - control["x"]),
            )["curve"] - control["curve"]) > 0.01,
        )
        assert curve_after["model"]["state"] != curve_before_state
        reshaped_control = min(
            curve_after["effect2D"]["panelState"]["intercepts"],
            key=lambda candidate: abs(candidate["x"] - control["x"]),
        )
        assert abs(reshaped_control["curve"] - control["curve"]) > 0.01, (
            control,
            reshaped_control,
        )
        pointer_delta = curve_destination[1] - curve_source[1]
        rendered_before = self.displayed_y_at_x(
            panel_state["waveformPoints"], curve_point["x"], "displayY"
        )
        rendered_after = self.displayed_y_at_x(
            curve_after["effect2D"]["panelState"]["waveformPoints"],
            curve_point["x"],
            "displayY",
        )
        rendered_delta = rendered_after - rendered_before
        assert pointer_delta * rendered_delta > 0, (
            curve_point,
            control,
            reshaped_control,
            rendered_before,
            rendered_after,
            curve_source,
            curve_destination,
        )
        self.key_chord("z")
        curve_undone = self.inspect_until(
            "env",
            lambda inspected: inspected["model"]["state"] == curve_before_state,
        )
        assert curve_undone["model"]["state"] == curve_before_state
        initial_state = self.open_editor("env")
        panel = self.target("expanded:env.panel2D")
        panel_state = initial_state["effect2D"]["panelState"]
        zoom = panel_state["zoom"]
        intercept = panel_state["intercepts"][1]
        vertex_point = panel_position(intercept["x"], intercept["y"])

        self.click(f"m:{vertex_point[0]},{vertex_point[1]}")
        hovered = self.inspect("env")
        hovered_panel = hovered["effect2D"]["panelState"]
        assert hovered_panel["hasCurrentCube"], "Envelope hover did not resolve a cube"
        assert "currentVertex" in hovered_panel, "Envelope hover did not resolve a vertex"

        self.primary_click(vertex_point)
        selected = self.inspect("env")
        selected_parameters = self.selected_vertex_parameters(selected)
        expanded = self.target("expanded:env")
        amp_rail = next(
            rail for rail in selected["effect2D"]["vertexParameterRails"]
            if rail["id"] == "vertex.amp"
        )["bounds"]
        amp_value = float(selected_parameters["vertex.amp"])
        amp_target = amp_value - 0.08 if amp_value > 0.5 else amp_value + 0.08
        amp_point = (
            round(expanded["x"] + amp_rail["x"] + amp_rail["width"] * amp_target),
            round(expanded["y"] + amp_rail["y"] + amp_rail["height"] * 0.5),
        )
        self.primary_click(amp_point)
        selected = self.inspect_until(
            "env",
            lambda state: abs(
                self.selected_vertex_parameters(state)["vertex.amp"] - amp_target
            ) < 0.03,
        )
        selected_parameters = self.selected_vertex_parameters(selected)
        assert abs(selected_parameters["vertex.amp"] - amp_target) < 0.03, (
            amp_value,
            amp_target,
            selected_parameters["vertex.amp"],
            amp_rail,
        )
        initial_revision = self.model_revision(selected)
        initial_snapshot = selected["model"]["state"]

        blank = self.point(panel, 0.92, 0.12)
        self.click(f"m:{blank[0]},{blank[1]}")
        away = self.inspect("env")
        assert self.selected_vertex_parameters(away) == selected_parameters, (
            "Envelope parameter selection changed on hover",
            selected_parameters,
            self.selected_vertex_parameters(away),
        )

        panel = self.target("expanded:env.panel2D")
        vertex_point = panel_position(intercept["x"], intercept["y"])
        self.click(f"m:{vertex_point[0]},{vertex_point[1]}")
        destination = panel_position(
            min(1.35, intercept["x"] + 0.08),
            max(0.1, intercept["y"] - 0.12),
        )
        causal_start = self.causal_sequence(self.graph_state())
        self.drag_and_hold(vertex_point, destination)
        held_state = self.graph_state()
        held_events = self.causal_events_since(held_state, causal_start)
        assert held_state["probeRefreshMode"] == "On Release", held_state["probeRefreshMode"]
        assert any(
            event["product"] == "LocalSlice" and event["phase"] == "Completed"
            for event in held_events
        ), (held_events, self.inspect("env"))
        assert any(event["phase"] == "DeferredUntilCommit" for event in held_events), held_events
        assert not any(
            event["product"] in ("PreviewTraversal", "ProbePreview")
            and event["phase"] == "Completed"
            for event in held_events
        ), held_events
        self.release_drag(destination)
        moved = self.inspect_until(
            "env",
            lambda state: self.model_revision(state) > initial_revision,
        )
        moved_parameters = self.selected_vertex_parameters(moved)
        assert self.model_revision(moved) == initial_revision + 1, (
            initial_revision,
            self.model_revision(moved),
        )
        assert (
            abs(moved_parameters["vertex.phase"] - selected_parameters["vertex.phase"]) > 0.01
            or abs(moved_parameters["vertex.amp"] - selected_parameters["vertex.amp"]) > 0.01
        ), (selected_parameters, moved_parameters)
        assert moved["model"]["state"] != initial_snapshot
        committed_state = self.graph_state_until(lambda state: any(
            int(event["sequence"]) > causal_start
            and event["product"] == "ProbePreview"
            and event["phase"] == "Published"
            for event in state["causalUpdates"]
        ))
        self.assert_causal_exactly_once(
            self.causal_events_since(committed_state, causal_start),
            "Envelope On Release gesture",
        )

        refresh_toggle = self.target("probeRefreshMode")
        self.primary_click(self.point(refresh_toggle, 0.5, 0.5))
        toggled_state = self.graph_state()
        assert toggled_state["probeRefreshMode"] == "Live", (refresh_toggle, toggled_state)
        self.capture("probe-rail-live-tabs", self.target("canvas"))

        live_start = self.causal_sequence(self.graph_state())
        live_source = panel_position(
            moved_parameters["vertex.phase"],
            moved_parameters["vertex.amp"],
        )
        live_destination = panel_position(
            max(0.05, moved_parameters["vertex.phase"] - 0.04),
            min(0.9, moved_parameters["vertex.amp"] + 0.08),
        )
        self.drag_and_hold(live_source, live_destination)
        live_state = self.graph_state_until(lambda state: any(
            int(event["sequence"]) > live_start
            and event["product"] == "ProbePreview"
            and event["phase"] == "Published"
            for event in state["causalUpdates"]
        ))
        live_events = self.causal_events_since(live_state, live_start)
        self.assert_causal_exactly_once(live_events, "Envelope Live movement")
        completed_before_release = sum(
            event["phase"] == "Completed"
            and event["product"] in ("PreviewTraversal", "ProbePreview")
            for event in live_events
        )
        self.release_drag(live_destination)
        released_state = self.graph_state_until(lambda state: any(
            int(event["sequence"]) > self.causal_sequence(live_state)
            and event["phase"] == "AlreadyCurrent"
            for event in state["causalUpdates"]
        ))
        released_events = self.causal_events_since(released_state, live_start)
        completed_after_release = sum(
            event["phase"] == "Completed"
            and event["product"] in ("PreviewTraversal", "ProbePreview")
            for event in released_events
        )
        assert completed_after_release == completed_before_release, released_events
        self.assert_causal_exactly_once(released_events, "Envelope Live commit")
        self.assert_audio_changed(
            initial_audio,
            self.audio_samples(2048),
            "Envelope downstream output",
        )

    def envelope_release_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "with-spies.cyclegraph"),
        })
        time.sleep(SETTLE_SECONDS)
        initial = self.open_editor("env")
        panel = self.target("expanded:env.panel2D")
        panel_state = initial["effect2D"]["panelState"]
        zoom = panel_state["zoom"]

        release_end = panel_state["intercepts"][-1]["x"]
        release_points = [
            point for point in panel_state["waveformPoints"]
            if 1.02 < point["x"] < release_end - 0.02
            and 0.05 < point["displayX"] < 0.95
            and 0.05 < point["displayY"] < 0.95
        ]
        assert release_points, {"releaseEnd": release_end, "zoom": zoom}

        intercept_positions = [
            (
                (intercept["x"] - zoom["x"]) / zoom["w"],
                1.0 - (intercept["y"] - zoom["y"]) / zoom["h"],
            )
            for intercept in panel_state["intercepts"]
        ]
        release_points.sort(
            key=lambda point: min(
                (point["displayX"] - x) ** 2 + (point["displayY"] - y) ** 2
                for x, y in intercept_positions
            ),
            reverse=True,
        )

        release_point = release_points[0]
        source = self.point(panel, release_point["displayX"], release_point["displayY"])
        self.move_pointer((1, 1))
        self.capture("envelope-release-rest", panel)
        self.move_pointer(source)
        self.capture("envelope-release-hover-before-inspect", panel)
        hover_deadline = time.monotonic() + 0.5
        hovered = self.inspect("env")
        while (not hovered["effect2D"]["panelState"]["curveHover"]
                and time.monotonic() < hover_deadline):
            time.sleep(0.01)
            hovered = self.inspect("env")

        hovered_panel = hovered["effect2D"]["panelState"]
        assert hovered_panel["interactionXMaximum"] >= release_end
        assert hovered_panel["curveHover"], {
            "releasePoint": (release_point["x"], release_point["y"]),
            "interactionXMaximum": hovered_panel["interactionXMaximum"],
        }
        self.capture("envelope-release-hover", panel)
        self.move_pointer((1, 1))
        away = self.inspect("env")["effect2D"]["panelState"]
        assert not away["curveHover"], "release curve remained highlighted after pointer exit"
        self.move_pointer(source)
        hovered = self.inspect_until(
            "env",
            lambda state: state["effect2D"]["panelState"]["curveHover"],
        )
        hovered_panel = hovered["effect2D"]["panelState"]
        assert hovered_panel["curveHover"], "release curve did not highlight after pointer re-entry"
        control = hovered_panel.get("currentVertex")
        assert control is not None, "release curve has no reshape control"

        initial_revision = self.model_revision(hovered)
        initial_mesh = hovered["model"]["state"]["mesh"]
        control_display_y = 1.0 - (control["y"] - zoom["y"]) / zoom["h"]
        destination = self.point(
            panel,
            release_point["displayX"],
            release_point["displayY"]
            + (control_display_y - release_point["displayY"]) * 0.6,
        )

        self.drag(source, destination, steps=4, step_wait_ms=6)
        moved = self.inspect_until(
            "env",
            lambda state: self.model_revision(state) > initial_revision,
        )
        moved_control = moved["effect2D"]["panelState"].get("currentVertex")
        assert moved_control is not None, "release reshape lost its control vertex"
        assert abs(moved_control["curve"] - control["curve"]) > 0.01, (
            control,
            moved_control,
        )
        self.capture("envelope-release-edited", panel)

        self.key_chord("z")
        undone = self.inspect_until(
            "env",
            lambda state: state["model"]["state"]["mesh"] == initial_mesh,
            timeout_seconds=0.6,
        )
        self.assert_serialized_mesh_equal(
            initial_mesh,
            undone["model"]["state"]["mesh"],
            "envelope-release.mesh",
            0.0,
        )

    def guide_preview_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(
                REPO,
                "cycle-v2",
                "content",
                "presets",
                "solo-string-2.cyclegraph",
            ),
        })
        time.sleep(SETTLE_SECONDS)
        self.capture("guide-previews-distinct", self.target("guideShelf"))

    def intercept_visual_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "with-spies.cyclegraph"),
        })
        time.sleep(SETTLE_SECONDS)
        self.open_editor("waveMesh", trimesh=True)
        self.capture("intercepts-trimesh-editor", self.target("expanded:waveMesh"))
        self.capture("intercepts-trimesh", self.target("expanded:waveMesh.panel2D"))
        self.open_editor("waveshaper")
        self.capture("intercepts-waveshaper", self.target("expanded:waveshaper.panel2D"))
        self.open_editor("env")
        self.capture("intercepts-envelope-editor", self.target("expanded:env"))
        self.capture("intercepts-envelope", self.target("expanded:env.panel2D"))

    def trimesh_hover_render_sequence(self):
        graph_path = os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph")
        with open(graph_path, encoding="utf-8") as source:
            graph = json.load(source)
        editor_cases = [
            (node["id"], node["kind"])
            for node in graph["nodes"]
            if node["kind"] in {"trilinearMesh", "waveshaper", "impulseResponse"}
        ]
        assert editor_cases

        self.command({
            "command": "openGraph",
            "path": graph_path,
        })
        time.sleep(SETTLE_SECONDS)

        opening_positions = []
        for node_id, kind in editor_cases:
            node = self.target(f"node:{node_id}")
            opening_point = self.point(node, 0.5, 0.5)
            self.move_pointer(opening_point)
            self.double_click(opening_point)
            self.target(f"expanded:{node_id}")
            panel = self.target(f"expanded:{node_id}.panel2D")
            opening_positions.append({
                "node": node_id,
                "openedOver2DPanel": (
                    panel["x"] <= opening_point[0] < panel["x"] + panel["width"]
                    and panel["y"] <= opening_point[1] < panel["y"] + panel["height"]
                ),
            })

            def is_curve_hovered(inspected):
                if kind == "trilinearMesh":
                    return inspected["trimesh"]["panelCurveHover"]
                return inspected["effect2D"]["panelState"]["curveHover"]

            state = self.inspect(node_id)
            if kind == "trilinearMesh":
                curve_candidates = [
                    self.point(panel, point["x"], point["y"])
                    for point in state["trimesh"]["panelDisplayedCurvePoints"]
                ]
            else:
                panel_state = state["effect2D"]["panelState"]
                zoom = panel_state["zoom"]
                curve_candidates = [
                    self.point(
                        panel,
                        (point["x"] - zoom["x"]) / zoom["w"],
                        1.0 - (point["y"] - zoom["y"]) / zoom["h"],
                    )
                    for point in panel_state["waveformPoints"][::8]
                    if (zoom["x"] < point["x"] < zoom["x"] + zoom["w"]
                            and zoom["y"] < point["y"] < zoom["y"] + zoom["h"])
                ]
            panel_centre = self.point(panel, 0.5, 0.5)
            curve_candidates.sort(key=lambda point: (
                (point[0] - panel_centre[0]) ** 2
                + (point[1] - panel_centre[1]) ** 2
            ))

            curve_source = None
            for candidate in curve_candidates:
                self.move_pointer_in_focused_app(candidate)
                hovered = self.inspect_until(node_id, is_curve_hovered)
                if is_curve_hovered(hovered):
                    curve_source = candidate
                    break
            assert curve_source is not None, (node_id, kind, state)

            outside_curve = None
            for offset in (-60, 60, -90, 90):
                candidate = (curve_source[0], curve_source[1] + offset)
                if not (panel["y"] < candidate[1] < panel["y"] + panel["height"]):
                    continue
                self.move_pointer_in_focused_app(candidate)
                away = self.inspect_until(
                    node_id,
                    lambda inspected: not is_curve_hovered(inspected),
                )
                if not is_curve_hovered(away):
                    outside_curve = candidate
                    break
            assert outside_curve is not None, (node_id, panel)

            self.move_pointer_in_focused_app(outside_curve)
            self.command({"command": "requestCanvasOpenGLFrame"})
            time.sleep(SETTLE_SECONDS)
            resting_clean = self.capture_bitmap(
                f"{node_id}-hover-rest-clean", panel, include_cursor=False
            )
            resting = self.capture_bitmap(f"{node_id}-hover-rest", panel)
            self.assert_centered_cross_cursor(
                resting, resting_clean, panel, outside_curve
            )

            self.move_pointer_in_focused_app(curve_source)
            self.command({"command": "requestCanvasOpenGLFrame"})
            time.sleep(SETTLE_SECONDS)
            entered_clean = self.capture_bitmap(
                f"{node_id}-hover-curve-clean", panel, include_cursor=False
            )
            entered = self.capture_bitmap(f"{node_id}-hover-curve", panel)
            self.assert_vertical_resize_cursor(
                entered, entered_clean, panel, curve_source
            )
            hovered = self.inspect_until(node_id, is_curve_hovered)
            assert is_curve_hovered(hovered), (node_id, hovered)
            self.assert_render_changed_outside_pointer(
                resting_clean, entered_clean, panel, curve_source
            )

            close = self.target(f"expanded:{node_id}.close")
            self.primary_click(self.point(close, 0.5, 0.5))

        assert len(opening_positions) == len(editor_cases), opening_positions
        print(json.dumps({"nativeCurveHoverOpenings": opening_positions}), flush=True)

    def trimesh_sequence(
            self,
            stop_after_versioning_check=False,
            stop_after_curve_check=False):
        initial_audio = self.audio_samples()
        state = self.open_editor("waveMesh", trimesh=True)
        panel = self.target("expanded:waveMesh.panel2D")
        self.capture("trimesh-00-initial", panel)
        initial = self.parameters(state)
        initial_vertex_count = state["trimesh"]["vertexCount"]
        self.assert_trimesh_slice(state, "initial Trimesh slice")

        displayed_intercepts = state["trimesh"]["panelDisplayedIntercepts"]
        curve_point = max(
            state["trimesh"]["panelDisplayedCurvePoints"],
            key=lambda point: min(
                (point["x"] - intercept["x"]) ** 2
                + (point["y"] - intercept["y"]) ** 2
                for intercept in displayed_intercepts
            ),
        )
        curve_source = self.point(panel, curve_point["x"], curve_point["y"])
        self.move_pointer((1, 1))
        self.capture("trimesh-curve-rest", panel)
        self.move_pointer(curve_source)
        self.capture("trimesh-curve-hover-before-inspect", panel)
        curve_hover = self.inspect_until(
            "waveMesh",
            lambda inspected: inspected["trimesh"]["panelCurveHover"],
        )
        assert curve_hover["trimesh"]["panelCurveHover"], curve_hover["trimesh"]
        self.capture("trimesh-curve-hover", panel)
        self.move_pointer((1, 1))
        curve_away = self.inspect_until(
            "waveMesh",
            lambda inspected: not inspected["trimesh"]["panelCurveHover"],
        )
        assert not curve_away["trimesh"]["panelCurveHover"]
        self.move_pointer(curve_source)
        curve_hover = self.inspect_until(
            "waveMesh",
            lambda inspected: inspected["trimesh"]["panelCurveHover"],
        )
        assert curve_hover["trimesh"]["panelCurveHover"]
        hovered_vertex_index = curve_hover["trimesh"]["panelHoveredVertexIndex"]
        assert hovered_vertex_index >= 0, curve_hover["trimesh"]
        self.cursor_until("upDownResize")
        curve_before = self.trimesh_model(curve_hover)
        curve_revision = self.model_revision(curve_hover)
        control = min(
            displayed_intercepts,
            key=lambda point: abs(point["x"] - curve_point["x"]),
        )
        curve_destination = self.point(
            panel,
            curve_point["x"],
            max(0.08, min(
                0.92,
                curve_point["y"] - (control["y"] - curve_point["y"]) * 0.6,
            )),
        )
        self.drag(curve_source, curve_destination, steps=12, step_wait_ms=6)
        curve_after = self.inspect_until(
            "waveMesh",
            lambda inspected: (
                self.model_revision(inspected) > curve_revision
                and self.trimesh_model(inspected) != curve_before
            ),
        )
        assert self.trimesh_model(curve_after) != curve_before
        curve_after_model = self.trimesh_model(curve_after)
        rendered_before = self.displayed_y_at_x(
            state["trimesh"]["panelDisplayedCurvePoints"],
            curve_point["x"],
            "y",
        )
        rendered_after = self.displayed_y_at_x(
            curve_after["trimesh"]["panelDisplayedCurvePoints"],
            curve_point["x"],
            "y",
        )
        assert abs(rendered_after - rendered_before) > 0.001, (
            curve_point,
            rendered_before,
            rendered_after,
            control,
        )
        assert curve_after["trimesh"]["selectedVertexIndex"] == hovered_vertex_index
        self.key_chord("z")
        curve_undone = self.inspect_until(
            "waveMesh",
            lambda inspected: self.trimesh_model(inspected) == curve_before,
        )
        assert self.trimesh_model(curve_undone) == curve_before
        self.key_chord("z", shift=True)
        curve_redone = self.inspect_until(
            "waveMesh",
            lambda inspected: self.trimesh_model(inspected) == curve_after_model,
        )
        assert self.trimesh_model(curve_redone) == curve_after_model
        self.key_chord("z")
        self.inspect_until(
            "waveMesh",
            lambda inspected: self.trimesh_model(inspected) == curve_before,
        )
        if stop_after_curve_check:
            return

        state = self.open_editor("waveMesh", trimesh=True)
        panel = self.target("expanded:waveMesh.panel2D")

        intercepts = sorted(state["trimesh"]["panelIntercepts"], key=lambda point: point["x"])
        left, right = max(
            zip(intercepts, intercepts[1:]),
            key=lambda pair: pair[1]["x"] - pair[0]["x"],
        )
        add_at = self.point(
            panel,
            (left["x"] + right["x"]) * 0.5,
            1.0 - (left["y"] + right["y"]) * 0.5,
        )
        self.click(f"rc:{add_at[0]},{add_at[1]}")
        added_state = self.inspect("waveMesh")
        added = self.parameters(added_state)
        added_vertex_count = added_state["trimesh"]["vertexCount"]
        assert added_vertex_count > initial_vertex_count
        self.assert_trimesh_slice(added_state, "Trimesh slice after cube addition")
        panel = self.target("expanded:waveMesh.panel2D")
        self.capture("trimesh-01-added", panel)

        initial_intercepts = state["trimesh"]["panelIntercepts"]
        added_intercepts = added_state["trimesh"]["panelIntercepts"]
        source_index = max(
            range(len(added_intercepts)),
            key=lambda index: min(
                abs(added_intercepts[index]["x"] - before["x"])
                for before in initial_intercepts
            ),
        )
        source_intercept = added_intercepts[source_index]
        source_display = added_state["trimesh"]["panelDisplayedIntercepts"][source_index]
        selected_state = added_state
        self.capture("trimesh-02-selected-added-vertex", panel)
        selected = {
            parameter["id"]: parameter["value"]
            for parameter in selected_state["trimesh"]["selectedVertexParameters"]
        }
        source = self.point(panel, source_display["x"], source_display["y"])
        collision_index = min(
            range(len(initial_intercepts)),
            key=lambda index: abs(initial_intercepts[index]["x"] - source_intercept["x"]),
        )
        collision_target = initial_intercepts[collision_index]
        collision_display = state["trimesh"]["panelDisplayedIntercepts"][collision_index]
        collision_point = self.point(panel, collision_display["x"], collision_display["y"])
        self.drag(source, collision_point)
        collision_state = self.inspect("waveMesh")
        self.assert_trimesh_slice(collision_state, "Trimesh slice after collision rejection")
        self.capture("trimesh-03-collision-rejected", panel)
        collision_intercepts_with_display = list(zip(
            collision_state["trimesh"]["panelIntercepts"],
            collision_state["trimesh"]["panelDisplayedIntercepts"],
        ))
        sorted_collision_intercepts = sorted(
            collision_intercepts_with_display,
            key=lambda pair: pair[0]["x"],
        )
        collision_intercepts = [pair[0] for pair in sorted_collision_intercepts]
        minimum_gap = min(
            right["x"] - left["x"]
            for left, right in zip(collision_intercepts, collision_intercepts[1:])
        )
        assert minimum_gap > 0.002, ("Trimesh collision created overlapping intercepts", minimum_gap)

        source_after_index = min(
            range(len(collision_intercepts_with_display)),
            key=lambda index: abs(
                collision_intercepts_with_display[index][0]["x"] - source_intercept["x"]
            ),
        )
        source_after_collision, source_display_after_collision = (
            collision_intercepts_with_display[source_after_index]
        )
        source = self.point(panel, source_display_after_collision["x"],
                            source_display_after_collision["y"])
        self.begin_drag(source)
        pointer_down_state = self.inspect("waveMesh")
        selected_before_drag = {
            parameter["id"]: parameter["value"]
            for parameter in pointer_down_state["trimesh"]["selectedVertexParameters"]
        }
        phase_display_delta = 0.015 if selected_before_drag["vertex.phase"] < 0.5 else -0.015
        amp_display_delta = -0.04 if selected_before_drag["vertex.amp"] < 0.5 else 0.04
        destination_display = {
            "x": source_display_after_collision["x"] + phase_display_delta,
            "y": source_display_after_collision["y"] + amp_display_delta,
        }
        destination = self.point(panel, destination_display["x"], destination_display["y"])
        topology_before_drag = self.trimesh_model(collision_state)
        endpoint_midpoint = (
            round((source[0] + destination[0]) * 0.5),
            round((source[1] + destination[1]) * 0.5),
        )
        self.move_held_drag(source, endpoint_midpoint, steps=15)
        self.move_held_drag(endpoint_midpoint, destination, steps=15)
        self.release_drag(destination)
        moved_state = self.inspect("waveMesh")
        self.assert_trimesh_slice(moved_state, "Trimesh slice after vertex drag")
        self.capture("trimesh-04-moved", panel)
        moved = {
            parameter["id"]: parameter["value"]
            for parameter in moved_state["trimesh"]["selectedVertexParameters"]
        }
        assert self.trimesh_model(moved_state) != topology_before_drag, (
            "Trimesh vertex did not move after collision rejection",
            moved,
            source,
            destination,
            collision_target,
            collision_state["trimesh"],
            moved_state["trimesh"],
        )
        expected_phase = selected_before_drag["vertex.phase"] + (
            phase_display_delta
            * collision_state["trimesh"]["panelPhaseUnitsPerDisplayX"]
        )
        expected_amp = selected_before_drag["vertex.amp"] - (
            amp_display_delta
            * collision_state["trimesh"]["panelAmpUnitsPerDisplayY"]
        )
        assert abs(moved["vertex.phase"] - expected_phase) < 0.012, (
            expected_phase, moved["vertex.phase"], selected_before_drag, destination_display
        )
        assert abs(moved["vertex.amp"] - expected_amp) < 0.012, (
            expected_amp, moved["vertex.amp"], selected_before_drag, destination_display
        )
        moved_intercept = moved_state["trimesh"]["panelDisplayedIntercepts"][source_after_index]

        published_revision = self.model_revision(moved_state)
        published_topology = self.trimesh_model(moved_state)
        moved_source = self.point(panel, moved_intercept["x"], moved_intercept["y"])
        moved_destination = self.point(panel, min(0.95, moved_intercept["x"] + 0.012),
                                       max(0.05, moved_intercept["y"] - 0.03))
        self.drag(moved_source, moved_destination)
        moved_state = self.inspect_until(
            "waveMesh",
            lambda inspected: self.model_revision(inspected) > published_revision,
        )
        self.assert_trimesh_slice(moved_state, "Trimesh slice after repeated vertex drag")
        assert self.trimesh_model(moved_state) != published_topology
        moved = {
            parameter["id"]: parameter["value"]
            for parameter in moved_state["trimesh"]["selectedVertexParameters"]
        }

        graph_after_mesh_edit = self.graph_state()
        voice_bounds = self.node_bounds(graph_after_mesh_edit, "voice")
        self.command({
            "command": "moveNode",
            "nodeId": "voice",
            "x": voice_bounds["x"] + 24,
            "y": voice_bounds["y"],
        })
        moved_voice = self.graph_state()
        assert self.node_bounds(moved_voice, "voice")["x"] == voice_bounds["x"] + 24

        self.key_chord("z")
        restored_voice = self.graph_state_until(
            lambda graph_state: (
                self.node_bounds(graph_state, "voice")["x"] == voice_bounds["x"]
            )
        )
        edge_count = restored_voice["edgeCount"]
        self.command({"command": "deleteEdge", "edgeIndex": 0})
        assert self.graph_state()["edgeCount"] == edge_count - 1

        self.key_chord("z")
        restored_edge = self.graph_state_until(
            lambda graph_state: graph_state["edgeCount"] == edge_count
        )
        assert restored_edge["edgeCount"] == edge_count
        if stop_after_versioning_check:
            return

        self.open_editor("waveMesh", trimesh=True)
        panel = self.target("expanded:waveMesh.panel2D")

        topology_before_parameter_edit = self.trimesh_model(moved_state)
        self.capture("trimesh-05-before-parameter", self.target("canvas"))

        amp_slider = self.target("expanded:waveMesh.trimeshVertexParameter.vertex.amp")
        moved_amp = float(moved["vertex.amp"])
        amp_target = max(0.05, moved_amp - 0.08) if moved_amp > 0.5 else min(0.95, moved_amp + 0.08)
        self.primary_click(self.point(amp_slider, amp_target, 0.5))
        clicked_parameter_state = self.inspect("waveMesh")
        clicked_parameters = {
            parameter["id"]: parameter["value"]
            for parameter in clicked_parameter_state["trimesh"]["selectedVertexParameters"]
        }
        assert abs(float(clicked_parameters["vertex.amp"]) - amp_target) < 0.03, (
            amp_target,
            clicked_parameters["vertex.amp"],
            amp_slider,
        )
        moved_amp = float(clicked_parameters["vertex.amp"])
        amp_target = 0.85 if moved_amp < 0.5 else 0.15
        amp_source = self.point(amp_slider, moved_amp, 0.5)
        amp_point = self.point(amp_slider, amp_target, 0.5)
        self.drag(amp_source, amp_point)
        parameter_state = self.inspect("waveMesh")
        self.assert_trimesh_slice(parameter_state, "Trimesh slice after parameter edit")
        parameter_edited = {
            parameter["id"]: parameter["value"]
            for parameter in parameter_state["trimesh"]["selectedVertexParameters"]
        }
        assert abs(float(parameter_edited["vertex.amp"]) - float(moved["vertex.amp"])) > 0.01, (
            moved["vertex.amp"],
            parameter_edited["vertex.amp"],
            amp_target,
            amp_slider,
            amp_source,
            amp_point,
        )
        topology_after_parameter_edit = self.trimesh_model(parameter_state)
        assert topology_after_parameter_edit != topology_before_parameter_edit

        red_slider = self.target("expanded:waveMesh.trimeshMorphRail.red")
        red_point = self.point(red_slider, 0.72, 0.5)
        old_red = float(added["red"])
        self.primary_click(red_point)
        morphed = self.parameters(self.inspect("waveMesh"))
        assert abs(float(morphed["red"]) - old_red) > 0.01

        selected_phase = float(parameter_edited["vertex.phase"])
        selected_amp = float(parameter_edited["vertex.amp"])
        selected_point = self.point(panel, selected_phase, 1.0 - selected_amp)
        self.click(f"c:{selected_point[0]},{selected_point[1]}", "kp:delete")
        deleted_state = self.inspect("waveMesh")
        self.assert_trimesh_slice(deleted_state, "Trimesh slice after vertex deletion")
        deleted_count = deleted_state["trimesh"]["vertexCount"]
        assert deleted_count < added_vertex_count

        panel = self.target("expanded:waveMesh.panel2D")
        deleted_intercepts = sorted(
            deleted_state["trimesh"]["panelIntercepts"], key=lambda point: point["x"]
        )
        second_left, second_right = max(
            zip(deleted_intercepts, deleted_intercepts[1:]),
            key=lambda pair: pair[1]["x"] - pair[0]["x"],
        )
        second_add = self.point(
            panel,
            (second_left["x"] + second_right["x"]) * 0.5,
            1.0 - (second_left["y"] + second_right["y"]) * 0.5,
        )
        deleted_revision = self.model_revision(deleted_state)
        self.click(f"rc:{second_add[0]},{second_add[1]}")
        final_state = self.inspect_until(
            "waveMesh",
            lambda inspected: (
                self.model_revision(inspected) > deleted_revision
                and inspected["trimesh"]["vertexCount"] > deleted_count
            ),
        )
        self.assert_trimesh_slice(final_state, "Trimesh slice after second cube addition")
        final_count = final_state["trimesh"]["vertexCount"]
        assert final_count > deleted_count
        final_parameters = self.parameters(final_state)
        assert "mesh.topology" not in final_parameters
        assert not any(parameter_id.startswith("mesh.vertex.") for parameter_id in final_parameters)
        topology = self.trimesh_model(final_state)
        assert len(topology["vertices"]) == final_count
        assert len(topology["cubes"]) > 0
        assert all(len(cube["vertexIds"]) == 8 for cube in topology["cubes"])

        saved_path = os.path.join(self.render_capture_dir, "cycle-v2-native-trimesh.cyclegraph")
        self.command({"command": "saveGraph", "path": saved_path})
        self.command({"command": "openGraph", "path": saved_path})
        reloaded_state = self.open_editor("waveMesh", trimesh=True)
        reloaded_topology = self.trimesh_model(reloaded_state)
        self.assert_serialized_mesh_equal(topology, reloaded_topology)
        assert reloaded_state["trimesh"]["vertexCount"] == final_count

        self.assert_audio_changed(initial_audio, self.audio_samples(), "Trimesh downstream output")

    def trimesh_point_drag_sequence(self):
        state = self.open_editor("waveMesh", trimesh=True)
        panel = self.target("expanded:waveMesh.panel2D")
        displayed_intercepts = state["trimesh"]["panelDisplayedIntercepts"]
        selected_index = state["trimesh"]["selectedVertexIndex"]
        self.capture("trimesh-point-markers", panel)

        first_hover_point = self.point(
            panel,
            displayed_intercepts[0]["x"],
            displayed_intercepts[0]["y"],
        )
        last_hover_point = self.point(
            panel,
            displayed_intercepts[-1]["x"],
            displayed_intercepts[-1]["y"],
        )
        self.move_pointer((1, 1))
        self.move_pointer(first_hover_point)
        first_hover = self.inspect("waveMesh")["trimesh"]
        self.move_pointer((1, 1))
        self.move_pointer(last_hover_point)
        last_hover = self.inspect("waveMesh")["trimesh"]
        assert first_hover["panelHoveredInterceptIndex"] != last_hover[
            "panelHoveredInterceptIndex"
        ], (first_hover, last_hover)
        assert first_hover["selectedVertexIndex"] == selected_index
        assert last_hover["selectedVertexIndex"] == selected_index

        source_display = displayed_intercepts[len(displayed_intercepts) // 2]
        source = self.point(panel, source_display["x"], source_display["y"])
        destination_display = {
            "x": min(0.92, source_display["x"] + 0.12),
            "y": max(0.08, source_display["y"] - 0.16),
        }
        destination = self.point(
            panel,
            destination_display["x"],
            destination_display["y"],
        )
        self.move_pointer((1, 1))
        self.move_pointer(source)
        source_hover = self.inspect("waveMesh")["trimesh"]
        expected_selected_index = source_hover["panelHoveredVertexIndex"]
        assert expected_selected_index >= 0, source_hover
        model_before = self.trimesh_model(state)
        revision_before = self.model_revision(state)

        self.drag(source, destination, steps=20, step_wait_ms=6)
        moved_state = self.inspect_until(
            "waveMesh",
            lambda inspected: (
                self.model_revision(inspected) > revision_before
                and inspected["trimesh"]["selectedVertexIndex"]
                == expected_selected_index
                and self.trimesh_model(inspected) != model_before
            ),
        )

        self.assert_trimesh_slice(moved_state, "Trimesh slice after focused point drag")
        assert self.trimesh_model(moved_state) != model_before, (
            source_hover["panelHoveredVertexIndex"],
            source_hover["selectedVertexParameters"],
            moved_state["trimesh"]["selectedVertexParameters"],
        )
        assert moved_state["trimesh"]["selectedVertexIndex"] == expected_selected_index, (
            expected_selected_index,
            moved_state["trimesh"]["selectedVertexIndex"],
            source_hover,
            moved_state["trimesh"],
        )

    def spectral_trimesh_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(
                REPO, "cycle-v2", "content", "presets", "stengah.cyclegraph"
            ),
        })
        state = self.open_editor("magnitudeLayer1", trimesh=True)
        panel = self.target("expanded:magnitudeLayer1.panel2D")
        intercepts = sorted(
            state["trimesh"]["panelIntercepts"],
            key=lambda intercept: intercept["x"],
        )
        source_intercept = intercepts[len(intercepts) // 2]
        source = self.point(
            panel,
            source_intercept["x"],
            1.0 - source_intercept["y"],
        )
        destination = self.point(
            panel,
            min(0.95, source_intercept["x"] + 0.025),
            1.0 - min(0.9, source_intercept["y"] + 0.06),
        )
        topology = self.trimesh_model(state)

        self.drag(source, destination)

        moved = self.inspect("magnitudeLayer1")
        assert self.trimesh_model(moved) != topology, (
            "Spectral Trimesh vertex did not move",
            source,
            destination,
            state["trimesh"],
            moved["trimesh"],
        )

    def causal_trimesh_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "with-spies.cyclegraph"),
        })
        time.sleep(SETTLE_SECONDS)
        state = self.open_editor("waveMesh", trimesh=True)
        parameters = self.parameters(state)

        if self.graph_state()["probeRefreshMode"] != "On Release":
            refresh_toggle = self.target("probeRefreshMode")
            self.primary_click(self.point(refresh_toggle, 0.5, 0.5))
        assert self.graph_state()["probeRefreshMode"] == "On Release"

        primary_axis = parameters["primaryAxis"]
        primary_slider = self.target(f"expanded:waveMesh.trimeshMorphRail.{primary_axis}")
        primary_value = float(parameters[primary_axis])
        primary_target = 0.25 if primary_value > 0.5 else 0.75
        primary_start = self.causal_sequence(self.graph_state())
        self.primary_click(self.point(primary_slider, primary_target, 0.5))
        primary_state = self.graph_state_until(
            lambda graph_state: any(
                int(event["sequence"]) > primary_start
                and event["product"] == "DurablePublication"
                and event["phase"] == "Completed"
                for event in graph_state["causalUpdates"]
            ),
            timeout_seconds=0.5,
        )
        primary_events = self.causal_events_since(primary_state, primary_start)
        assert any(
            event["product"] == "LocalSlice" and event["phase"] == "Completed"
            for event in primary_events
        ), (primary_axis, primary_value, primary_target, primary_slider,
            self.parameters(self.inspect("waveMesh")), primary_events)
        assert any(
            event["product"] == "DurablePublication" and event["phase"] == "Completed"
            for event in primary_events
        ), primary_events
        assert not any(
            event["product"] in (
                "CompactPreview",
                "PreviewTraversal",
                "ProbePreview",
                "AudioConfiguration",
            )
            and event["phase"] == "Completed"
            for event in primary_events
        ), primary_events
        self.assert_causal_exactly_once(primary_events, "Trimesh primary-axis morph")

        nonprimary_axis = "red" if primary_axis != "red" else "blue"
        parameters = self.parameters(self.inspect("waveMesh"))
        nonprimary_slider = self.target(
            f"expanded:waveMesh.trimeshMorphRail.{nonprimary_axis}"
        )
        nonprimary_value = float(parameters[nonprimary_axis])
        nonprimary_target = 0.2 if nonprimary_value > 0.5 else 0.8
        nonprimary_start = self.causal_sequence(self.graph_state())
        self.primary_click(self.point(nonprimary_slider, nonprimary_target, 0.5))
        nonprimary_state = self.graph_state_until(lambda graph_state: any(
            int(event["sequence"]) > nonprimary_start
            and event["product"] == "PreviewTraversal"
            and event["phase"] == "Completed"
            for event in graph_state["causalUpdates"]
        ))
        self.assert_causal_exactly_once(
            self.causal_events_since(nonprimary_state, nonprimary_start),
            "Trimesh non-primary morph",
        )

        refresh_toggle = self.target("probeRefreshMode")
        self.primary_click(self.point(refresh_toggle, 0.5, 0.5))
        assert self.graph_state()["probeRefreshMode"] == "Live"

        editor_state = self.inspect("waveMesh")
        panel = self.target("expanded:waveMesh.panel2D")
        intercepts = sorted(
            editor_state["trimesh"]["panelIntercepts"],
            key=lambda intercept: intercept["x"],
        )
        source_intercept = intercepts[len(intercepts) // 2]
        source = self.point(panel, source_intercept["x"], 1.0 - source_intercept["y"])
        destination = self.point(
            panel,
            min(0.95, source_intercept["x"] + 0.03),
            1.0 - min(0.9, source_intercept["y"] + 0.05),
        )
        mesh_start = self.causal_sequence(self.graph_state())
        self.drag_and_hold(source, destination)
        mesh_state = self.graph_state_until(lambda graph_state: any(
            int(event["sequence"]) > mesh_start
            and event["product"] == "ProbePreview"
            and event["phase"] == "Published"
            for event in graph_state["causalUpdates"]
        ))
        self.assert_causal_exactly_once(
            self.causal_events_since(mesh_state, mesh_start),
            "Trimesh Live panel movement",
        )
        self.release_drag(destination)

    def trimesh_morph_drag_sequence(self):
        self.open_editor("waveMesh", trimesh=True)
        for axis in ("red", "blue", "yellow"):
            state = self.inspect("waveMesh")
            initial = next(item["value"] for item in state["morphSliders"] if item["id"] == axis)
            destination_value = 0.2 if initial > 0.5 else 0.8
            slider = self.target(f"expanded:waveMesh.trimeshMorphRail.{axis}")
            source = self.point(slider, initial, 0.5)
            destination = self.point(slider, destination_value, 0.5)
            before = self.graph_state()
            before_edit = max(int(event["editId"]) for event in before["causalUpdates"])
            self.move_pointer(source)
            self.begin_drag(source)
            for value in ((initial + destination_value) * .5, destination_value):
                self.move_held_drag(source, self.point(slider, value, .5))
                held = self.graph_state()
                shown = next(item["value"] for item in held["expandedNodeControls"]["morphSliders"]
                        if item["id"] == axis)
                assert abs(shown - value) < .08, (axis, value, shown)
                assert held["documentRevision"] == before["documentRevision"]
                assert max(int(event["editId"]) for event in held["causalUpdates"]) == before_edit
                if axis == "yellow":
                    assert held["expandedNodeControls"]["trimesh"]["surfaceRebuildCount"] == state["trimesh"]["surfaceRebuildCount"]
            self.release_drag(destination)
            after = self.graph_state()
            if axis == "yellow":
                assert after["documentRevision"] == before["documentRevision"]
                assert max(int(event["editId"]) for event in after["causalUpdates"]) == before_edit
            else:
                assert after["documentRevision"] == before["documentRevision"] + 1
                assert abs(float(self.parameters(self.inspect("waveMesh"))[axis]) - destination_value) < .08

    def contextual_keyboard_shortcut_sequence(self):
        self.open_editor("waveMesh", trimesh=True)
        self.primary_click(self.point(
            self.target("expanded:waveMesh.trimeshMorphRail.yellow"), 0.5, 0.5))

        self.press_native_key("r")
        state = self.graph_state()
        assert state["expandedNodeControls"]["focusedMorphAxis"] == "red", state
        self.press_native_key("down")
        assert self.graph_state()["expandedNodeControls"]["focusedMorphAxis"] == "blue"
        self.press_native_key("up")
        assert self.graph_state()["expandedNodeControls"]["focusedMorphAxis"] == "red"
        self.press_native_key("left")
        assert float(self.parameters(self.inspect("waveMesh"))["red"]) == 0.0
        self.press_native_key("right", shift=True)
        assert abs(float(self.parameters(self.inspect("waveMesh"))["red"]) - 0.2) < 0.001
        self.press_native_key("l")
        assert self.parameters(self.inspect("waveMesh"))["link.red"] == "1"
        self.press_native_key("b")
        self.press_native_key("right")
        assert float(self.parameters(self.inspect("waveMesh"))["blue"]) == 1.0

        self.press_native_key("space")
        assert self.graph_state()["performance"]["previewPlaying"]
        self.press_native_key("space")
        assert not self.graph_state()["performance"]["previewPlaying"]

        self.press_native_key("escape")
        state = self.graph_state()
        assert state["expandedNodeId"] == ""
        self.command({
            "command": "pointer",
            "area": "canvas",
            "event": "click",
            "x": round(state["width"] * 0.8),
            "y": round(state["height"] * 0.85),
        })
        self.press_native_key("c")
        assert self.graph_state()["guideDock"]["keyboardFocusTarget"] in ("guideTile", "guideAdd")
        self.press_native_key("p")
        self.command({"command": "key", "area": "modal", "key": "escape"})
        assert self.graph_state()["guideDock"]["guideShelfBounds"]["height"] > 0

        self.open_editor("env")
        self.primary_click(self.point(self.target("envelopeEditor.morph.blue"), 0.5, 0.5))
        self.press_native_key("r")
        state = self.graph_state()
        controls = state["expandedNodeControls"]["effect2D"]
        assert controls["focusedMorphAxis"] == "red", controls
        self.press_native_key("down")
        controls = self.graph_state()["expandedNodeControls"]["effect2D"]
        assert controls["focusedMorphAxis"] == "blue", controls
        self.press_native_key("up")
        controls = self.graph_state()["expandedNodeControls"]["effect2D"]
        assert controls["focusedMorphAxis"] == "red", controls
        self.press_native_key("left")
        assert float(self.parameters(self.inspect("env"))["red"]) == 0.0
        self.press_native_key("right", shift=True)
        assert abs(float(self.parameters(self.inspect("env"))["red"]) - 0.2) < 0.001
        self.press_native_key("l")
        state = self.graph_state()
        controls = state["expandedNodeControls"]["effect2D"]
        assert not controls["panelState"]["redLinked"], controls
        self.press_native_key("b")
        self.press_native_key("right")
        assert float(self.parameters(self.inspect("env"))["blue"]) == 1.0

        self.press_native_key("space")
        assert self.graph_state()["performance"]["previewPlaying"]
        self.press_native_key("space")
        assert not self.graph_state()["performance"]["previewPlaying"]

    def reverb_preview_sequence(self):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "with-spies.cyclegraph"),
        })
        time.sleep(SETTLE_SECONDS)
        if self.graph_state()["probeRefreshMode"] != "On Release":
            refresh_toggle = self.target("probeRefreshMode")
            self.primary_click(self.point(refresh_toggle, 0.5, 0.5))
        assert self.graph_state()["probeRefreshMode"] == "On Release"

        editor = self.open_editor("reverb")
        wet_value = float(self.parameters(editor)["wet"])
        wet = self.target("reverbEditor.wet")
        source = self.point(wet, wet_value, 0.5)
        first_destination = self.point(wet, 0.85, 0.5)
        second_destination = self.point(wet, 0.6, 0.5)
        initial_state = self.graph_state()
        initial_preview = self.node_preview(initial_state, "reverb")
        initial_probe_previews = initial_state["probePreviewStats"]

        self.begin_drag(source)
        self.move_held_drag(source, first_destination)
        first_state = self.graph_state_until(
            lambda state: self.node_preview(state, "reverb")["contentFingerprint"]
            != initial_preview["contentFingerprint"],
            timeout_seconds=0.6,
        )
        first_preview = self.node_preview(first_state, "reverb")
        assert first_preview["role"] == "Reverb Spectrogram", first_preview
        assert first_preview["gridRows"] == 1025, first_preview
        assert first_state["probePreviewStats"] == initial_probe_previews
        self.capture("reverb-preview-first-movement", self.target("canvas"))

        self.move_held_drag(first_destination, second_destination)
        second_state = self.graph_state_until(
            lambda state: self.node_preview(state, "reverb")["contentFingerprint"]
            != first_preview["contentFingerprint"],
            timeout_seconds=0.6,
        )
        second_preview = self.node_preview(second_state, "reverb")
        assert second_preview["role"] == "Reverb Spectrogram", second_preview
        assert second_preview["gridRows"] == 1025, second_preview
        self.capture("reverb-preview-second-movement", self.target("canvas"))
        self.release_drag(second_destination)

    def run(self, sequences):
        self.start()
        try:
            identity, path, short_id = workspace()
            owner = {"workspace_id": identity, "workspace_path": path,
                     "run_id": f"native-{os.getpid()}", "app_pid": self.app_pid}
            with lease(f"instance:{instance_key(short_id, 'cycle-v2')}", owner, "native-input"):
                with lease("foreground", owner, "native-input"):
                    self.focus_app()
                    self.run_sequences(sequences)
        finally:
            self.stop()

    def run_sequences(self, sequences):
        self.command({
            "command": "openGraph",
            "path": os.path.join(REPO, "cycle-v2", "resources", "default.cyclegraph"),
        })
        expanded = self.graph_state()["expandedNodeId"]
        if expanded:
            self.primary_click(self.point(self.target(f"expanded:{expanded}.close"), 0.5, 0.5))
            assert not self.graph_state()["expandedNodeId"]
        time.sleep(SETTLE_SECONDS)
        available = {
            "authoring": self.graph_authoring_sequence,
            "waveshaper": self.effect2d_sequence,
            "envelope": self.envelope_sequence,
            "envelope-markers": self.envelope_markers_sequence,
            "cube-faces": self.cube_faces_sequence,
            "envelope-feedback": self.envelope_feedback_sequence,
            "envelope-scales": self.envelope_scales_sequence,
            "envelope-release": self.envelope_release_sequence,
            "guide-previews": self.guide_preview_sequence,
            "intercept-visuals": self.intercept_visual_sequence,
            "trimesh": self.trimesh_sequence,
            "trimesh-curve-drag": lambda: self.trimesh_sequence(False, True),
            "trimesh-hover-render": self.trimesh_hover_render_sequence,
            "trimesh-point-drag": self.trimesh_point_drag_sequence,
            "trimesh-versioning": lambda: self.trimesh_sequence(True),
            "spectral-trimesh": self.spectral_trimesh_sequence,
            "causal-trimesh": self.causal_trimesh_sequence,
            "trimesh-morph-drag": self.trimesh_morph_drag_sequence,
            "keyboard-shortcuts": self.contextual_keyboard_shortcut_sequence,
            "reverb-preview": self.reverb_preview_sequence,
            "hover-cursor": self.hover_cursor_sequence,
        }
        for sequence in sequences:
            available[sequence]()


if __name__ == "__main__":
    if sys.platform != "darwin":
        raise SystemExit("Native CycleV2 edit smoke requires macOS")
    requested = sys.argv[1:] or [
        "authoring",
        "waveshaper",
        "envelope",
        "trimesh",
        "hover-cursor",
    ]
    unknown = set(requested) - {
        "authoring",
        "waveshaper",
        "envelope",
        "envelope-markers",
        "cube-faces", "envelope-scales",
        "envelope-feedback",
        "envelope-release",
        "guide-previews",
        "intercept-visuals",
        "trimesh",
        "trimesh-curve-drag",
        "trimesh-hover-render",
        "trimesh-point-drag",
        "trimesh-versioning",
        "spectral-trimesh",
        "causal-trimesh",
        "trimesh-morph-drag",
        "keyboard-shortcuts",
        "reverb-preview",
        "hover-cursor",
    }
    if unknown:
        raise SystemExit(f"Unknown native edit smoke sequence: {', '.join(sorted(unknown))}")
    NativeEditSmoke().run(requested)
    print("CycleV2 native edit smoke passed")
