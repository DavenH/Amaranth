#!/usr/bin/env python3
"""Evidence-safety tests only; these do not generate or certify a runtime oracle."""

import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock


SCRIPT = Path(__file__).with_name("CaptureEnvelopeConstructionProof.py")
SPEC = importlib.util.spec_from_file_location("construction_capture", SCRIPT)
CAPTURE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CAPTURE)


def protocol_example():
    return {
        "schema": "cycle-envelope-construction-v1",
        "floatEncoding": "ieee754-binary32-hex",
        "diagnosticsEnabled": True,
        "phases": [
            {"name": name, "before": {"target": None}, "after": {"target": None},
             "events": [], "counts": dict.fromkeys(CAPTURE.COUNTERS, 0)}
            for name in sorted(CAPTURE.REQUIRED_PHASES)
        ],
    }


class EvidenceSafety(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory(prefix="construction-proof-python-", dir=CAPTURE.ROOT / "build")
        self.addCleanup(self.directory.cleanup)
        self.scratch = Path(self.directory.name)

    def test_outputs_are_exclusive_and_confined_to_scratch(self):
        output = self.scratch / "evidence"
        CAPTURE.new_scratch(output)
        with self.assertRaises(FileExistsError):
            CAPTURE.new_scratch(output)
        with self.assertRaises(RuntimeError):
            CAPTURE.new_scratch(CAPTURE.ROOT / "cycle" / "forbidden-proof-output")
        path = output / "immutable.json"
        CAPTURE.write_new(path, b"original")
        with self.assertRaises(FileExistsError):
            CAPTURE.write_new(path, b"replacement")
        self.assertEqual(path.read_bytes(), b"original")

    def test_missing_paths_disabled_counters_and_numeric_float_values_are_rejected(self):
        example = protocol_example()
        self.assertEqual(CAPTURE.validate_proof(example), len(CAPTURE.REQUIRED_PHASES))
        missing = copy.deepcopy(example)
        missing["phases"].pop()
        with self.assertRaises(RuntimeError):
            CAPTURE.validate_proof(missing)
        disabled = copy.deepcopy(example)
        disabled["diagnosticsEnabled"] = False
        with self.assertRaises(RuntimeError):
            CAPTURE.validate_proof(disabled)
        rounded = copy.deepcopy(example)
        rounded["phases"][0]["after"]["target"] = {"vertices": [{"valueBits": [0.0] * 6, "owners": []}]}
        with self.assertRaises(RuntimeError):
            CAPTURE.validate_proof(rounded)
        wrong_counter = copy.deepcopy(example)
        wrong_counter["phases"][0]["counts"]["vertexCopies"] = False
        with self.assertRaises(RuntimeError):
            CAPTURE.validate_proof(wrong_counter)

    def test_frozen_corruption_and_live_drift_are_different_failures(self):
        source = self.scratch / "sample.cpp"
        source.write_bytes(b"unchanged source")
        checkpoint = self.scratch / "checkpoint"
        frozen = checkpoint / "sources" / "sample.cpp"
        frozen.parent.mkdir(parents=True)
        frozen.write_bytes(source.read_bytes())
        manifest = {"stage": "source-snapshot-not-runtime-proof", "sources": {"sample.cpp": CAPTURE.digest(source)}}
        CAPTURE.write_json(checkpoint / "sources.json", manifest)
        with mock.patch.object(CAPTURE, "ROOT", self.scratch):
            CAPTURE.verify_snapshot(checkpoint, live=True)
            source.write_bytes(b"changed live source")
            CAPTURE.verify_snapshot(checkpoint)
            with self.assertRaisesRegex(RuntimeError, "Source changed since snapshot"):
                CAPTURE.verify_snapshot(checkpoint, live=True)
            frozen.write_bytes(b"corrupt frozen source")
            with self.assertRaisesRegex(RuntimeError, "Frozen source changed"):
                CAPTURE.verify_snapshot(checkpoint)

    def test_assertions_are_not_accepted_as_passing_captures(self):
        output = self.scratch / "asserted.json"
        completed = subprocess.CompletedProcess([], 0, b"All tests passed\n", b"JUCE Assertion failure in Example.cpp:74\n")
        with mock.patch.object(CAPTURE.subprocess, "run", return_value=completed):
            with self.assertRaisesRegex(RuntimeError, "failed or asserted"):
                CAPTURE.run_capture(self.scratch / "not-a-real-executable", output, 1)
        self.assertIn(b"JUCE Assertion failure", output.with_suffix(".log").read_bytes())
        self.assertFalse(output.exists())

    def test_timeouts_retain_the_unfiltered_partial_log(self):
        output = self.scratch / "timed-out.json"
        failure = subprocess.TimeoutExpired([], 1, output=b"partial stdout\n", stderr=b"partial stderr\n")
        with mock.patch.object(CAPTURE.subprocess, "run", side_effect=failure):
            with self.assertRaisesRegex(RuntimeError, "timed out"):
                CAPTURE.run_capture(self.scratch / "not-a-real-executable", output, 1)
        self.assertEqual(output.with_suffix(".log").read_bytes(), b"partial stdout\npartial stderr\n\nCAPTURE TIMEOUT\n")
        self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
