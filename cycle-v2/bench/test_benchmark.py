from io import StringIO
import unittest
import numpy as np

from analysis import anomalies, compare_times, errors
from benchmark import assess
from instruments import hotspots


class BenchmarkTest(unittest.TestCase):
    def test_residual_and_channel_swap(self):
        a = np.zeros((2, 1024), np.float32)
        a[0, 0] = 1
        self.assertIsNone(errors(a, a)["nullDbFS"])
        delta = errors(a, a[::-1])
        self.assertEqual(delta["peak"], [1, 1])
        self.assertEqual(delta["rms"], 1/32)
        self.assertAlmostEqual(delta["nullDbFS"], -30.103, places=3)
        self.assertEqual(delta["stereoDifferencePeak"], 2)
        self.assertGreater(errors(a + 1, a)["spectralPeak"], 0.99)

    def test_invalid_audio_and_safety_are_hard_failures(self):
        a = np.array([np.nan, np.inf, 1e-40], np.float32)
        self.assertEqual(anomalies(a), dict(nan=1, infinite=1, subnormal=1))
        self.assertIsNone(errors(a, a))
        row = dict(candidate=dict(anomalies=anomalies(a), operations=dict(calls=8, locks=1),
                                  partition=dict(peak=[0, 0.01])))
        self.assertEqual(len(assess(row, 1e-6)), 3)

    def test_timing_warning_needs_consistent_and_material_slowdown(self):
        self.assertTrue(compare_times([120]*10, [100]*10)["warning"])
        self.assertFalse(compare_times([101]*10, [100]*10)["warning"])
        self.assertFalse(compare_times([120, 99]*5, [100]*10)["warning"])

    def test_instruments_resolves_backtrace_and_frame_references(self):
        xml = StringIO("""<trace>
            <row><backtrace id="1"><frame id="2" name="render"/></backtrace></row>
            <row><backtrace ref="1"/></row>
            <row><backtrace><frame ref="2"/></backtrace></row>
            <row><backtrace fmt="filter ← render"/></row>
            <row><backtrace ref="missing"/></row>
            <row><backtrace><frame name="0x199ddd820"/></backtrace></row>
        </trace>""")
        result = hotspots(xml)
        self.assertEqual(result["unresolved"], 2)
        self.assertEqual(result["hotspots"], [{"function": "render", "samples": 3},
                                              {"function": "filter", "samples": 1}])

    def test_time_profiler_tagged_stacks(self):
        xml = StringIO("""<trace>
            <row><tagged-backtrace id="1"><backtrace id="2">
                <frame name="compress"/><frame name="process"/>
            </backtrace></tagged-backtrace></row>
            <row><tagged-backtrace ref="1"/></row>
            <row><tagged-backtrace><backtrace ref="2"/></tagged-backtrace></row>
        </trace>""")
        self.assertEqual(hotspots(xml)["hotspots"], [{"function": "compress", "samples": 3}])
