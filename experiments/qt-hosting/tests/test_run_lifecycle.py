"""Non-GUI regression tests for the lifecycle wrapper's pass gate and artifacts."""

from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import run_lifecycle


class LifecycleWrapperTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)
        self.host = self.directory / "host"
        self.host.touch()
        self.plugin = self.directory / "plugin.vst3"
        self.plugin.mkdir()
        self.output = self.directory / "output"
        self.output.mkdir()
        self.aggregate = self.output / "result.json"
        self.aggregate.write_text('{"status": "passed"}')
        self.report = {
            "status": "passed",
            "checks": {"ownedQtApplicationReleased": True},
            "exceptions": [],
            "plugin": str(self.plugin.resolve()),
        }

    def invoke(self, repeat=1):
        arguments = ["run_lifecycle.py", "--host", str(self.host),
                     "--plugin", str(self.plugin), "--output", str(self.output),
                     "--repeat", str(repeat)]
        with patch("sys.argv", arguments), redirect_stdout(io.StringIO()):
            return run_lifecycle.main()

    def host_result(self, text, log="", returncode=0):
        def run(command, *, stdout, stderr, timeout):
            directory = Path(command[-1])
            native = directory / "result.json"
            self.assertFalse(self.aggregate.exists())
            self.assertFalse(native.exists())
            if text is not None:
                native.write_text(text)
            stdout.write(log)
            return subprocess.CompletedProcess(command, returncode)
        return run

    def test_report_contract(self):
        run_lifecycle.validate_native_report(self.report, self.plugin)
        self.report["checks"]["anotherSemanticCheck"] = True
        run_lifecycle.validate_native_report(self.report, self.plugin)
        invalid = [None, [], 1, "passed", {}, {"status": "passed"}]
        for field, values in (
            ("status", ["failed", None]),
            ("checks", [None, [], {}, {"": True}, {"  ": True},
                        {"check": False}, {"check": 1}, {"check": "true"},
                        {"good": True, "bad": False}]),
            ("exceptions", [None, {}, "", ["cleanup failed"]]),
            ("plugin", [None, "plugin.vst3", str(self.directory / "other.vst3")]),
        ):
            missing = dict(self.report)
            del missing[field]
            invalid.append(missing)
            invalid.extend(dict(self.report, **{field: value}) for value in values)
        for report in invalid:
            with self.subTest(report=report), self.assertRaises(ValueError):
                run_lifecycle.validate_native_report(report, self.plugin)

    def test_success_requires_all_repeats_and_discards_stale_native_report(self):
        run = self.output / "run-1"
        run.mkdir()
        (run / "result.json").write_text(json.dumps(self.report))
        with patch.object(run_lifecycle.subprocess, "run",
                          side_effect=self.host_result(json.dumps(self.report))) as host:
            self.assertEqual(self.invoke(repeat=2), 0)
        result = json.loads(self.aggregate.read_text())
        self.assertEqual(result["status"], "passed")
        self.assertEqual(host.call_count, 2)
        self.assertEqual([run["status"] for run in result["runs"]], ["passed", "passed"])

    def test_invalid_native_reports_fail_and_stop_repeats(self):
        invalid = dict(self.report, checks={"cleanup": False})
        for text in (None, "{invalid JSON", "null", "[]", json.dumps(invalid)):
            with self.subTest(text=text), patch.object(
                run_lifecycle.subprocess, "run", side_effect=self.host_result(text)
            ) as host:
                self.assertEqual(self.invoke(repeat=3), 1)
                result = json.loads(self.aggregate.read_text())
                self.assertEqual(result["status"], "failed")
                self.assertEqual(host.call_count, 1)
                self.assertIn("error", result["runs"][0])

    def test_exit_zero_with_shutdown_assertion_or_affinity_warning_fails(self):
        messages = (
            "JUCE Assertion failure in juce_AsyncUpdater.cpp:67",
            "ASSERT failure in QtRuntime: wrong GUI thread",
            "QObject::~QObject: Timers cannot be stopped from another thread",
            "QSocketNotifier: Socket notifiers cannot be enabled or disabled from another thread",
            "QObject::startTimer: Timers can only be used with threads started with QThread",
            "QBasicTimer::start: QBasicTimer can only be used with threads started with QThread",
        )
        for message in messages:
            with self.subTest(message=message), patch.object(
                run_lifecycle.subprocess, "run",
                side_effect=self.host_result(json.dumps(self.report), log=message + "\n")
            ):
                self.assertEqual(self.invoke(), 1)
                result = json.loads(self.aggregate.read_text())
                self.assertEqual(result["status"], "failed")
                self.assertEqual(result["runs"][0]["findings"], [message])

    def test_nonzero_exit_and_host_errors_fail(self):
        outcomes = (
            self.host_result(json.dumps(self.report), returncode=1),
            subprocess.TimeoutExpired(str(self.host), 40),
            OSError("cannot launch host"),
        )
        for outcome in outcomes:
            with self.subTest(outcome=outcome), patch.object(
                run_lifecycle.subprocess, "run", side_effect=outcome
            ):
                self.assertEqual(self.invoke(), 1)
                self.assertEqual(json.loads(self.aggregate.read_text())["status"], "failed")

    def test_interruption_cannot_leave_previous_pass(self):
        with patch.object(run_lifecycle.subprocess, "run", side_effect=KeyboardInterrupt):
            with self.assertRaises(KeyboardInterrupt):
                self.invoke()
        self.assertFalse(self.aggregate.exists())

    def test_input_resolution_failure_cannot_leave_previous_pass(self):
        self.host.unlink()
        with self.assertRaises(FileNotFoundError):
            self.invoke()
        self.assertFalse(self.aggregate.exists())

    def test_final_report_replaces_complete_json_atomically(self):
        replace = Path.replace
        final = {"status": "failed", "runs": []}

        def observe(source, target):
            self.assertEqual(target, self.aggregate)
            self.assertEqual(source.parent, target.parent)
            self.assertEqual(json.loads(source.read_text()), final)
            self.assertEqual(json.loads(target.read_text()), {"status": "passed"})
            return replace(source, target)

        with patch.object(Path, "replace", observe):
            run_lifecycle.write_report(self.aggregate, final)
        self.assertEqual(json.loads(self.aggregate.read_text()), final)
        self.assertEqual(list(self.output.iterdir()), [self.aggregate])

    def test_failed_final_write_leaves_no_pass_or_temporary_report(self):
        self.aggregate.unlink()
        with patch.object(Path, "replace", side_effect=OSError("replace failed")):
            with self.assertRaises(OSError):
                run_lifecycle.write_report(self.aggregate, {"status": "passed"})
        self.assertEqual(list(self.output.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
