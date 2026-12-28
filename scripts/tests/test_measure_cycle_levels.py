"""Exercise stereo peak, duration and energy measurements on known PCM."""

import sys
import tempfile
import unittest
from pathlib import Path

try:
    import numpy as np
except ImportError:
    np = None

if np is not None:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from measure_cycle_levels import FRAMES, HOLD, RATE, measure


@unittest.skipIf(np is None, "Optional offline analysis requires NumPy")
class PresetLevelsTest(unittest.TestCase):
    def measure(self, audio):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "stereo.f32"
            audio.tofile(path)
            return measure(path)

    def test_release_peak_counts_both_channels_once_and_excludes_unity(self):
        audio = np.zeros((2, FRAMES), dtype="<f4")
        audio[0, :HOLD] = 1
        audio[:, HOLD] = [1.5, -2]
        audio[1, HOLD + 1] = -1.5
        result = self.measure(audio)
        self.assertEqual(result["over_frames"], 2)
        self.assertEqual(result["peak_ms"], 2560)
        self.assertAlmostEqual(result["peak_dbfs"], 6.0206, places=4)
        self.assertEqual(result["release_peak_dbfs"], result["peak_dbfs"])
        self.assertAlmostEqual(result["held_rms_dbfs"], -3.0103, places=4)

    def test_strongest_window_can_start_between_blocks(self):
        audio = np.zeros((2, FRAMES), dtype="<f4")
        audio[:, 137:137 + RATE // 5] = 0.5
        result = self.measure(audio)
        self.assertAlmostEqual(result["max_200ms_rms_dbfs"], -6.0206, places=4)
        self.assertEqual(result["release_peak_dbfs"], "-inf")

    def test_silence_is_distinct_from_invalid_audio(self):
        audio = np.zeros((2, FRAMES), dtype="<f4")
        self.assertEqual(self.measure(audio)["status"], "silent")
        audio[1, -1] = np.nan
        with self.assertRaises(ValueError):
            self.measure(audio)
