#!/usr/bin/env python3
"""Parser/lifecycle/safety tests. No test opens X11 or captures the desktop."""

import argparse
from contextlib import ExitStack
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("capture_cycle_v1_reference", ROOT / "scripts/capture_cycle_v1_reference.py")
capture = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(capture)
CROP = (10, 20, 288, 216)
REPORT = {
    "script": str(capture.FIXTURE),
    "results": [
        {"type": "waitForIdle", "ok": True, "data": {"delayMs": 1200}},
        {"type": "snapshotState", "ok": True, "data": {"document": "SimpleBass"}},
        {"type": "inspectTree", "ok": True, "data": {"root": {
            "area": "AreaMain", "visible": True, "showing": True,
            "localBounds": {"x": 0, "y": 0, "width": 288, "height": 216},
            "screenBounds": dict(zip(("x", "y", "width", "height"), CROP)),
        }}},
    ],
    "snapshot": {"document": "SimpleBass", "viewStageName": "postFX"},
}


def process_mock():
    process = Mock(pid=12345)
    process.poll.return_value = None
    process.wait.return_value = 0
    process.terminate.side_effect = lambda: setattr(process.poll, "return_value", -15)
    return process


class ReferenceParserTests(unittest.TestCase):
    def test_fixture_cannot_overwrite_corrected_reference_or_postload_preset(self):
        fixture = json.loads(capture.FIXTURE.read_text())
        self.assertIs(fixture["quit"], False)
        self.assertEqual([item["command"] for item in fixture["commands"]],
                         ["waitForIdle", "snapshotState", "inspectTree"])
        self.assertEqual(fixture["commands"][-1]["area"], "AreaMain")
        self.assertTrue(all("path" not in item for item in fixture["commands"]))
        self.assertNotIn("/home/", capture.FIXTURE.read_text())

    def test_xprop_numeric_properties_fail_closed(self):
        self.assertEqual(capture.property_values("_NET_WM_PID(CARDINAL) = 12345\n"), [12345])
        self.assertEqual(capture.property_values("_NET_ACTIVE_WINDOW(WINDOW): window id # 0x3800001\n"), [0x3800001])
        self.assertEqual(capture.property_values("_NET_CLIENT_LIST_STACKING(WINDOW): window id # 0x10, 0x20\n"), [16, 32])
        for text in ("_NET_WM_PID: not found.", "_NET_WM_PID = pid12345", "_NET_WM_PID = 12345 extra"):
            self.assertEqual(capture.property_values(text), [])

    def test_xwininfo_bounds_and_visibility(self):
        text = """xwininfo: Window id: 0x10
  Absolute upper-left X:  -20
  Absolute upper-left Y:  64
  Width: 1920
  Height: 1016
  Class: InputOutput
  Map State: IsViewable
"""
        self.assertEqual(capture.window_info(text), ((-20, 64, 1920, 1016), True))
        self.assertFalse(capture.window_info(text.replace("IsViewable", "IsUnMapped"))[1])
        self.assertFalse(capture.window_info(text.replace("InputOutput", "InputOnly"))[1])
        for invalid in (text.replace("Width: 1920", ""), text + "  Width: 99\n"):
            with self.assertRaisesRegex(RuntimeError, "Missing/ambiguous"):
                capture.window_info(invalid)

    def test_report_uses_area_main_screen_not_local_coordinates(self):
        area, crop = capture.report_area(REPORT)
        self.assertEqual(crop, CROP)
        self.assertEqual(area["localBounds"]["x"], 0)
        for mutate in (
            lambda report: report["results"][1].update(ok=False),
            lambda report: report["results"][-1]["data"]["root"].update(area="AreaOther"),
            lambda report: report["results"][-1]["data"]["root"].update(showing=False),
            lambda report: report["results"][-1]["data"]["root"]["screenBounds"].update(width=0),
            lambda report: report["results"][-1]["data"]["root"]["screenBounds"].update(x=True),
        ):
            report = copy.deepcopy(REPORT)
            mutate(report)
            with self.assertRaises(RuntimeError):
                capture.report_area(report)

    def test_timeout_and_early_exit_without_any_capture(self):
        process = process_mock()
        with patch.object(capture.time, "monotonic", side_effect=[0, 2]), patch.object(capture.time, "sleep"):
            with self.assertRaises(TimeoutError):
                capture.wait_for(lambda: None, process, 1)
        process.poll.return_value = 0
        with self.assertRaisesRegex(RuntimeError, "exited before"):
            capture.wait_for(lambda: REPORT, process, 100)


class SceneSafetyTests(unittest.TestCase):
    def setUp(self):
        self.display = object.__new__(capture.CaptureDisplay)
        self.display.root = 1
        self.display.property = Mock(side_effect=lambda window, name:
                                     [12345] if name == "_NET_WM_PID" else [10])
        self.rectangles = {1: ((0, 0, 1920, 1080), True), 10: (CROP, True),
                           40: ((500, 500, 10, 10), True)}
        self.display.info = Mock(side_effect=lambda window: self.rectangles[window])
        self.display.tree = Mock(side_effect=lambda window:
                                {10: (20, []), 20: (1, [10]), 1: (0, [30, 20, 40])}[window])
        self.process = process_mock()

    def test_owned_foreground_and_unobscured_crop(self):
        state = self.display.scene(self.process, 10, CROP)
        self.assertEqual(state["pid"], self.process.pid)
        self.assertEqual(state["window_pixels"], CROP)
        self.display.property.assert_any_call(10, "_NET_WM_PID")
        self.display.property.assert_any_call(1, "_NET_ACTIVE_WINDOW")

    def test_wrong_pid_same_pid_wrong_foreground_and_dead_process(self):
        for properties, alive in (([999], True), ([12345], False)):
            self.display.property.return_value = properties
            self.display.property.side_effect = None
            self.process.poll.return_value = None if alive else 0
            with self.assertRaises(RuntimeError):
                self.display.scene(self.process, 10, CROP)
        self.process.poll.return_value = None
        self.display.property.side_effect = lambda window, name: [12345] if name == "_NET_WM_PID" else [11]
        with self.assertRaisesRegex(RuntimeError, "Foreground window changed"):
            self.display.scene(self.process, 10, CROP)

    def test_crop_must_be_inside_desktop_and_owned_visible_window(self):
        for rectangle, showing in (((10, 20, 287, 216), True), (CROP, False)):
            self.rectangles[10] = rectangle, showing
            with self.assertRaisesRegex(RuntimeError, "bounds outside"):
                self.display.scene(self.process, 10, CROP)
        self.rectangles[10] = CROP, True
        self.rectangles[1] = (0, 0, 200, 200), True
        with self.assertRaisesRegex(RuntimeError, "bounds outside"):
            self.display.scene(self.process, 10, CROP)

    def test_visible_overlays_including_own_popups_are_rejected(self):
        self.rectangles[40] = (20, 30, 24, 24), True
        with self.assertRaisesRegex(RuntimeError, "Overlay obscures"):
            self.display.scene(self.process, 10, CROP)
        self.rectangles[40] = (20, 30, 24, 24), False
        self.display.scene(self.process, 10, CROP)

    def test_activation_never_targets_another_process(self):
        self.display.property.side_effect = None
        self.display.property.return_value = [999]
        with self.assertRaisesRegex(RuntimeError, "unrelated window"):
            self.display.activate(10, 12345)


class CaptureLifecycleTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.work = Path(temporary.name)
        self.binary = self.work / "Cycle"
        self.binary.write_bytes(b"executable identity, never executed in unit tests")
        self.preset = self.work / "SimpleBass.cyc"
        self.preset.write_bytes(b"preset identity, never loaded in unit tests")
        self.args = argparse.Namespace(output=self.work / "reference.png", binary=self.binary,
                                       preset=self.preset, display=":1.0", timeout=10,
                                       keep_open=False, allow_assertions=False)
        self.process = process_mock()
        self.display = Mock(root=1)
        self.display.property.side_effect = lambda window, name: {
            "_NET_CLIENT_LIST_STACKING": [10], "_NET_WM_PID": [12345], "_NET_ACTIVE_WINDOW": [10],
        }[name]
        self.display.scene.return_value = {"xid": "0xa", "pid": 12345, "window_pixels": CROP}
        self.log = b"JUCE v8.0.4\n"
        self.report = copy.deepcopy(REPORT)
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(patch.object(capture.Path, "glob", return_value=[]))
        self.Popen = stack.enter_context(patch.object(capture.subprocess, "Popen", side_effect=self.spawn))
        self.runner = stack.enter_context(patch.object(capture.subprocess, "run", side_effect=self.frame))
        self.connect = stack.enter_context(patch.object(capture, "CaptureDisplay", return_value=self.display))
        stack.enter_context(patch("builtins.print"))

    def spawn(self, command, stdout, **kwargs):
        self.assertEqual(command[:2], [str(self.binary), str(self.preset)])
        self.assertEqual(command[2:4], ["--agent-script", str(capture.FIXTURE)])
        report_path = Path(command[command.index("--agent-report") + 1])
        report_path.write_text(json.dumps(self.report))
        stdout.write(self.log)
        stdout.flush()
        return self.process

    def frame(self, command, **kwargs):
        self.assertEqual(command[0], "ffmpeg")
        self.assertEqual(command[command.index("-i") + 1], ":1.0+10,20")
        self.assertEqual(command[command.index("-video_size") + 1], "288x216")
        self.assertEqual(command[command.index("-f") + 1], "x11grab")
        self.assertEqual(command[command.index("-frames:v") + 1], "1")
        self.assertEqual(command[command.index("-draw_mouse") + 1], "0")
        self.assertGreater(kwargs["timeout"], 0)
        self.assertNotEqual(Path(command[-1]), self.args.output)
        Path(command[-1]).write_bytes((ROOT / "cycle-qt/resources/cycle-v1/icons.png").read_bytes())
        return Mock(returncode=0)

    def test_success_verifies_both_sides_and_records_unknown_dpr_and_identities(self):
        self.assertEqual(capture.capture(self.args), 0)
        self.assertTrue(self.args.output.is_file())
        self.assertEqual(self.display.scene.call_count, 2)
        self.assertEqual(self.display.watch.call_args_list[0].kwargs, {"start": True})
        self.assertEqual(len(self.display.watch.call_args_list), 2)
        self.process.terminate.assert_called_once()
        metadata = json.loads(self.args.output.with_suffix(".capture.json").read_text())
        self.assertIsNone(metadata["reported_dpr"])
        self.assertFalse(metadata["clean_pixel_baseline_certified"])
        self.assertEqual(len(metadata["binary_sha256"]), 64)
        self.assertEqual(len(metadata["preset_sha256"]), 64)
        self.assertEqual(json.loads(self.args.output.with_suffix(".state.json").read_text()), REPORT["snapshot"])

    def test_focus_before_capture_is_acquired_only_for_owned_window(self):
        active_reads = iter([[11], [10]])
        self.display.property.side_effect = lambda window, name: next(active_reads) if name == "_NET_ACTIVE_WINDOW" else [10] if name == "_NET_CLIENT_LIST_STACKING" else [12345]
        capture.capture(self.args)
        self.display.activate.assert_called_once_with(10, 12345)

    def test_keep_open_is_explicit_and_only_applies_after_safe_capture(self):
        self.args.keep_open = True
        capture.capture(self.args)
        self.process.terminate.assert_not_called()

    def test_pre_capture_failure_never_reads_framebuffer_and_still_closes_own_process(self):
        self.args.keep_open = True
        self.display.scene.side_effect = RuntimeError("Window PID is not the spawned process")
        with self.assertRaisesRegex(RuntimeError, "Window PID"):
            capture.capture(self.args)
        self.runner.assert_not_called()
        self.process.terminate.assert_called_once()
        self.assertFalse(self.args.output.exists())

    def test_post_capture_focus_geometry_or_transient_changes_discard_frame(self):
        for phase in ("focus", "geometry", "transient"):
            with self.subTest(phase=phase):
                self.process.poll.return_value = None
                self.display.scene.side_effect = [self.display.scene.return_value,
                    RuntimeError("Foreground window changed") if phase == "focus" else
                    {"window_pixels": (11, 20, 288, 216)} if phase == "geometry" else self.display.scene.return_value]
                self.display.watch.side_effect = [None, RuntimeError("Window/focus/stacking changed")] if phase == "transient" else None
                self.args.output = self.work / (phase + ".png")
                with self.assertRaises(RuntimeError):
                    capture.capture(self.args)
                self.assertFalse(self.args.output.exists())
                self.assertEqual(list(self.work.glob("cycle-reference-*")), [])

    def test_report_and_ffmpeg_timeouts_cleanup_without_publishing(self):
        for phase in ("report", "ffmpeg"):
            with self.subTest(phase=phase):
                self.process.poll.return_value = None
                self.args.output = self.work / (phase + ".png")
                with patch.object(capture, "pending_report", side_effect=TimeoutError("deadline")) if phase == "report" else patch.object(self.runner, "side_effect", subprocess.TimeoutExpired("ffmpeg", 1)):
                    with self.assertRaises((TimeoutError, subprocess.TimeoutExpired)):
                        capture.capture(self.args)
                self.assertFalse(self.args.output.exists())
        self.assertEqual(self.process.terminate.call_count, 2)

    def test_assertions_are_logged_warned_and_require_explicit_acceptance(self):
        self.log += b"VisualDsp column contains NaN\nJUCE Assertion failure in VisualDsp.cpp:73\n"
        self.assertEqual(capture.capture(self.args), 1)
        metadata = json.loads(self.args.output.with_suffix(".capture.json").read_text())
        self.assertEqual(metadata["assertions"], ["JUCE Assertion failure in VisualDsp.cpp:73"])
        self.assertIn("contains NaN", self.args.output.with_suffix(".log").read_text())
        self.args.output = self.work / "allowed.png"
        self.args.allow_assertions = True
        self.process.poll.return_value = None
        self.assertEqual(capture.capture(self.args), 0)
        self.assertFalse(json.loads(self.args.output.with_suffix(".capture.json").read_text())["clean_pixel_baseline_certified"])

    def test_existing_artifacts_and_existing_cycle_are_not_reused_or_killed(self):
        self.args.output.write_bytes(b"corrected existing reference")
        with self.assertRaisesRegex(RuntimeError, "overwrite"):
            capture.capture(self.args)
        self.assertEqual(self.args.output.read_bytes(), b"corrected existing reference")
        self.args.output.unlink()
        comm = self.work / "comm"
        comm.write_text("Cycle\n")
        with patch.object(capture.Path, "glob", return_value=[comm]):
            with self.assertRaisesRegex(RuntimeError, "Existing Cycle"):
                capture.capture(self.args)
        self.Popen.assert_not_called()
        self.process.terminate.assert_not_called()

    def test_unresponsive_owned_process_is_killed_only_after_bounded_wait(self):
        self.process.wait.side_effect = [subprocess.TimeoutExpired("Cycle", 2), -9]
        capture.close_owned(self.process)
        self.process.kill.assert_called_once()
        self.assertEqual([call.kwargs for call in self.process.wait.call_args_list],
                         [{"timeout": 2}, {"timeout": 2}])

    def test_invalid_report_or_exited_process_never_publishes(self):
        self.report["results"][-1]["data"]["root"]["showing"] = False
        with self.assertRaisesRegex(RuntimeError, "not visible"):
            capture.capture(self.args)
        self.runner.assert_not_called()
        self.connect.assert_not_called()
        self.assertFalse(self.args.output.exists())

    def test_reported_dpr_is_preserved_without_scaling_coordinates(self):
        self.report["results"][-1]["data"]["root"]["devicePixelRatio"] = 2.0
        self.assertEqual(capture.capture(self.args), 0)
        metadata = json.loads(self.args.output.with_suffix(".capture.json").read_text())
        self.assertEqual(metadata["reported_dpr"], {"devicePixelRatio": 2.0})
        self.assertEqual(metadata["capture_pixels"], list(CROP))


if __name__ == "__main__":
    unittest.main()
