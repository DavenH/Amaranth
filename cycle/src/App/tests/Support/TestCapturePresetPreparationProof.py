#!/usr/bin/env python3
"""Guard regressions over an actual retained command trace, never a replacement oracle."""

import copy
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).with_name("CapturePresetPreparationProof.py")
SPEC = importlib.util.spec_from_file_location("preparation_capture", SCRIPT)
CAPTURE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CAPTURE)


class CommandCardinality(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reference = os.environ.get("AMARANTH_PREPARATION_PHASE_REFERENCE")
        if not reference:
            raise unittest.SkipTest("Supply an actual retained extracted phases.jsonl for collector guards")
        cls.path = Path(reference)
        cls.events = [json.loads(line) for line in cls.path.read_text().splitlines()]
        verdict = CAPTURE.protocol_result(cls.events, "synchronous-command")
        if not verdict["passed"]:
            raise AssertionError(verdict["errors"])

    def inject(self, labels, load="A1"):
        events = copy.deepcopy(self.events)
        originals = [event for event in events if event.get("load") == load
                     and event.get("label") == "service/spectral-scratch"]
        additions = []
        for label in labels:
            for event in originals:
                duplicate = copy.deepcopy(event)
                duplicate["label"] = label
                additions.append(duplicate)
        insertion = next(i for i, event in enumerate(events)
                         if event.get("edge") == "marker" and event["phase"] == f"load/{load}/returned")
        events[insertion:insertion] = additions
        for sequence, event in enumerate(events, 1):
            event["sequence"] = sequence
        return events

    def test_actual_trace_has_exact_per_load_and_activation_counts(self):
        result = CAPTURE.cardinality_result(self.events)
        self.assertTrue(result["passed"], result["errors"])
        for counts in result["perLoadServiceCounts"].values():
            self.assertEqual(counts["enter"], CAPTURE.SERVICE_COUNTS)
            self.assertEqual(counts["return"], CAPTURE.SERVICE_COUNTS)
        for counts in result["activationCounts"].values():
            self.assertEqual(counts, {"enter": 4, "return": 4})
        self.assertEqual(result["teardownUnbindCounts"], {"enter": 1, "return": 1})

    def test_idempotent_aggregate_and_duplicate_cleanups_are_rejected(self):
        events = self.inject(("service/scratch", "service/spectral-scratch", "service/time-scratch"))
        result = CAPTURE.protocol_result(events, "synchronous-command")
        self.assertFalse(result["passed"])
        self.assertTrue(any("A1: service/scratch enter expected 0, observed 1" in error
                            for error in result["errors"]))
        self.assertTrue(any("A1: service/spectral-scratch enter expected 1, observed 2" in error
                            for error in result["errors"]))
        # Compatibility stripping must not certify the same underlying calls after duplication.
        with tempfile.TemporaryDirectory(dir=SCRIPT.resolve().parents[5] / "build") as temporary:
            root = Path(temporary)
            for name, stream in (("actual", events), ("reference", self.events)):
                directory = root / name
                directory.mkdir()
                (directory / "phases.jsonl").write_text("".join(json.dumps(event) + "\n" for event in stream))
                (directory / "run-result.json").write_text(json.dumps({"implementation": "extracted"}))
            self.assertFalse(CAPTURE.compare_captures(root / "actual", root / "reference")["protocolRepeated"])

    def test_equal_global_totals_do_not_hide_wrong_per_load_counts(self):
        events = copy.deepcopy(self.events)
        for event in events:
            if event.get("label") == "service/time-scratch" and event.get("load") == "A1":
                event["load"] = "B"
        result = CAPTURE.cardinality_result(events)
        self.assertFalse(result["passed"])
        self.assertTrue(any("A1: service/time-scratch enter expected 1, observed 0" in error
                            for error in result["errors"]))

    def test_missing_unknown_and_extra_activation_events_fail_closed(self):
        without_services = [event for event in self.events
                            if not event.get("label", "").startswith("service/")]
        self.assertFalse(CAPTURE.cardinality_result(without_services)["passed"])
        self.assertFalse(CAPTURE.cardinality_result(self.inject(("service/unrecognized",)))["passed"])
        activation = self.inject(("host/select",))
        result = CAPTURE.protocol_result(activation, "synchronous-command")
        self.assertFalse(result["passed"])
        self.assertTrue(any("host/select enter expected 1, observed 2" in error for error in result["errors"]))

    def test_teardown_unbind_is_required_once_and_not_an_activation(self):
        teardown = [event for event in self.events if event.get("label") == "host/bind"
                    and event.get("phase") == "teardown/begin"]
        self.assertEqual(len(teardown), 2)
        self.assertFalse(CAPTURE.cardinality_result(self.events + teardown)["passed"])
        self.assertFalse(CAPTURE.cardinality_result([event for event in self.events
                                                   if event not in teardown])["passed"])

    def test_disabled_counters_cannot_certify_command_cost_proof(self):
        run = json.loads((self.path.parent / "run-result.json").read_text())
        run["protocol"] = CAPTURE.protocol_result(self.events, "synchronous-command")
        entry = {"case": "model-44100", "runs": [run],
                 "repeat": {"modelRepeated": True, "workRepeated": True, "protocolRepeated": True}}
        self.assertTrue(CAPTURE.entry_passed(entry))
        run["completion"]["meshDiagnosticsEnabled"] = False
        self.assertFalse(CAPTURE.entry_passed(entry))


class DisabledCounterGuard(unittest.TestCase):
    def test_actual_off_build_skips_instead_of_blessing_zero_counters(self):
        binary = os.environ.get("AMARANTH_PREPARATION_COST_OFF_BINARY")
        if not binary:
            self.skipTest("Supply CyclePresetPreparationCostOff_tests built with diagnostics OFF")
        result = subprocess.run([binary], capture_output=True, text=True, timeout=20)
        output = result.stdout + result.stderr
        # Catch2's all-skipped result is 4; its CTest discovery sets SKIP_RETURN_CODE accordingly.
        self.assertEqual(result.returncode, 4, output)
        self.assertIn("Designated preparation cost proof requires", output)
        self.assertRegex(output, r"(?i)skip")
        self.assertNotIn("All tests passed", output)


if __name__ == "__main__":
    unittest.main()
