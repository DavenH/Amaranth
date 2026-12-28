#!/usr/bin/env python3
"""Contract tests use synthetic fixture pixels, not evidence of native rendering."""

import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image


SCRIPT = Path(__file__).resolve().parents[1] / "compare_linux_text.py"
SPEC = importlib.util.spec_from_file_location("compare_linux_text", SCRIPT)
comparison = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(comparison)

# Executable protocol stub: Pillow generates fixture pixels ONLY in tests.
STUB = '''#!/usr/bin/env python3
import json
from pathlib import Path
import sys
from PIL import Image

request = json.loads(Path(sys.argv[1]).read_text())
output = Path(sys.argv[2])
results = []
for sample in request["samples"]:
    images = {}
    for renderer in ("juceDirect", "juceCached", "pangoGray", "pangoLcd"):
        image = Image.new("RGB", (sample["width"], sample["heightPixels"]), (24, 24, 24))
        image.putpixel((12, 20), (232, 232, 232))
        if renderer == "pangoLcd" and LCD_ENABLED and sample["id"] != COLORLESS_ID:
            image.putpixel((13, 20), (100, 80, 60))
        name = sample["id"] + "-" + renderer + ".png"
        image.save(output / name)
        images[renderer] = name
    results.append({**sample, "juceHeight": sample["height"], "pangoPixelSize": 12,
                    "juceCapHeight": 8, "pangoCapHeight": 8,
                    "baseline": (30 + sample["phase"]) * sample["scale"],
                    "x": (12 + sample["phase"]) * sample["scale"],
                    "renderedFontFile": sample["fontFile"], "images": images})
(output / "results.json").write_text(json.dumps({"samples": results, "versions": {"stub": True}}))
'''


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.output = Path(self.temporary.name).resolve()
        self.font = self.output / "fixture-font.ttf"
        self.font.write_bytes(b"fixture font identity only")
        self.request = comparison.make_request([str(self.font), str(self.font)])

    def test_request_matrix(self):
        samples = self.request["samples"]
        self.assertEqual(len(samples), 56)
        self.assertEqual(len({sample["id"] for sample in samples}), 56)
        for scale in (1, 2):
            for style in ("regular", "bold"):
                for phase in (0, 0.5):
                    rows = [sample for sample in samples
                            if sample["id"].startswith(style + "-")
                            and sample["scale"] == scale and sample["phase"] == phase]
                    self.assertEqual(len(rows), 7)
                    self.assertEqual([sample["height"] for sample in rows[:5]], list(comparison.HEIGHTS))
                    self.assertTrue(all(sample["text"] == comparison.TEXT for sample in rows[:5]))
                    self.assertTrue(all(sample["width"] == 440 * scale for sample in rows))
                    self.assertTrue(all(sample["heightPixels"] == 44 * scale for sample in rows))

    def tile_checks(self, image, renderer="pangoGray", suffix="png"):
        path = self.output / f"tile.{suffix}"
        image.save(path)
        checks = []
        comparison.load_tile(path, self.request["samples"][0], checks, renderer)
        return {check["name"].split("/")[-1]: check["status"] for check in checks}

    def test_tile_checks_reject_blank_transparency_wrong_size_and_gray_color(self):
        blank = Image.new("RGB", (440, 44), comparison.BACKGROUND)
        self.assertEqual(self.tile_checks(blank)["nonempty"], "fail")
        transparent = Image.new("RGBA", (440, 44), (232, 232, 232, 0))
        self.assertEqual(self.tile_checks(transparent)["opaque"], "fail")
        wrong_size = Image.new("RGB", (1, 1), (232, 232, 232))
        self.assertEqual(self.tile_checks(wrong_size)["dimensions"], "fail")
        colored = Image.new("RGB", (440, 44), comparison.BACKGROUND)
        colored.putpixel((12, 20), (120, 100, 80))
        self.assertEqual(self.tile_checks(colored)["neutral"], "fail")
        self.assertEqual(self.tile_checks(colored, suffix="bmp")["png"], "fail")

    def run_stub(self, lcd=True, stderr="", colorless_id=None):
        renderer = self.output / "native-stub"
        source = STUB.replace("LCD_ENABLED", str(lcd)).replace("COLORLESS_ID", repr(colorless_id))
        source += f"\nprint({stderr!r}, file=sys.stderr)\n"
        renderer.write_text(source, encoding="utf-8")
        renderer.chmod(0o755)
        # Use the same interpreter as the tests, regardless of PATH's python3.
        renderer.write_text(renderer.read_text().replace("#!/usr/bin/env python3", f"#!{sys.executable}"))
        command = [sys.executable, str(SCRIPT), "--renderer", str(renderer),
                   "--output", str(self.output), "--font-file", str(self.font),
                   "--bold-font-file", str(self.font)]
        process = subprocess.run(command, capture_output=True, text=True, timeout=30)
        report = json.loads((self.output / "report.json").read_text())
        return process, report

    def test_cli_protocol_and_sheet_pixels(self):
        process, report = self.run_stub()
        self.assertEqual(process.returncode, 0, process.stderr + process.stdout)
        self.assertEqual(report["status"], "pass")
        self.assertEqual(len(report["sheets"]), 10)
        self.assertEqual(report["sheets"][-2:], ["focus-regular-1x.png", "focus-bold-1x.png"])
        self.assertEqual(len(report["results"]["samples"]), 56)
        self.assertEqual(report["fonts"][1]["pattern"], "Ubuntu:weight=bold")
        for check in report["checks"]:
            if check["name"].endswith("/cache-roundtrip-rounding"):
                self.assertTrue(check["exact"])
                self.assertEqual(check["differingPixelCount"], 0)
                self.assertEqual(check["maxChannelDelta"], 0)
        for sample in self.request["samples"]:
            style = sample["id"].split("-")[0]
            group = [row for row in self.request["samples"]
                     if row["id"].startswith(style + "-") and row["scale"] == sample["scale"]
                     and row["phase"] == sample["phase"]]
            scale = sample["scale"]
            sheet_path = self.output / f"comparison-{style}-{scale}x-p{sample['phase']:g}.png"
            with Image.open(sheet_path) as sheet:
                for column, renderer in enumerate(comparison.RENDERERS):
                    x = 170 + column * (440 * scale + 8)
                    y = 70 + group.index(sample) * (44 * scale + 8)
                    crop = sheet.crop((x, y, x + 440 * scale, y + 44 * scale))
                    with Image.open(self.output / f"{sample['id']}-{renderer}.png") as tile:
                        self.assertEqual(crop.tobytes(), tile.tobytes())

    def test_focus_sheets_preserve_selected_tiles_in_renderer_groups(self):
        tiles = {}
        for style_index, style in enumerate(("regular", "bold")):
            for row, name in enumerate(("12", "stem-probe", "numeric-probe")):
                tiles[f"{style}-{name}-1x-p0"] = {
                    renderer: Image.new("RGB", (440, 44), (style_index * 100, row * 60, group * 60))
                    for group, renderer in enumerate(comparison.RENDERERS)
                }
        names = comparison.assemble_focus_sheets(tiles, self.output)
        self.assertEqual(names, ["focus-regular-1x.png", "focus-bold-1x.png"])
        for style, filename in zip(("regular", "bold"), names):
            with Image.open(self.output / filename) as sheet:
                self.assertEqual(sheet.size, (440, 672))
                for group, renderer in enumerate(comparison.RENDERERS):
                    for row, name in enumerate(("12", "stem-probe", "numeric-probe")):
                        y = group * 168 + 36 + row * 44
                        crop = sheet.crop((0, y, 440, y + 44))
                        expected = tiles[f"{style}-{name}-1x-p0"][renderer]
                        self.assertEqual(crop.tobytes(), expected.tobytes())

    def test_colorless_lcd_is_unsupported_and_nonzero(self):
        process, report = self.run_stub(lcd=False)
        self.assertEqual(process.returncode, 1)
        self.assertEqual(report["status"], "unsupported")
        self.assertEqual(report["checks"][-3]["name"], "lcd-color-support")

    def test_one_colorless_lcd_sample_is_unsupported_and_nonzero(self):
        colorless_id = "regular-12-1x-p0"
        process, report = self.run_stub(colorless_id=colorless_id)
        self.assertEqual(process.returncode, 1)
        self.assertEqual(report["status"], "unsupported")
        sample_checks = [check for check in report["checks"]
                         if check["name"].endswith("/lcd-color-support")]
        self.assertEqual(len(sample_checks), 56)
        unsupported = [check["name"] for check in sample_checks if check["status"] == "unsupported"]
        self.assertEqual(unsupported, [f"{colorless_id}/lcd-color-support"])
        self.assertEqual(sum(check["status"] == "pass" for check in sample_checks), 55)
        aggregate = next(check for check in report["checks"] if check["name"] == "lcd-color-support")
        self.assertEqual(aggregate, {"name": "lcd-color-support", "status": "unsupported",
                                     "coloredSamples": 55, "totalSamples": 56})
        self.assertFalse(any(check["status"] == "fail" for check in report["checks"]))

    def test_wrong_font_and_fractional_cache_mismatch_fail(self):
        _, report = self.run_stub()
        result = next(row for row in report["results"]["samples"]
                      if row["scale"] == 1 and row["phase"] == 0.5)
        other_font = self.output / "wrong.ttf"
        other_font.write_bytes(b"wrong font")
        result["renderedFontFile"] = str(other_font)
        path = self.output / result["images"]["juceCached"]
        with Image.open(path) as source:
            image = source.copy()
        image.putpixel((14, 20), (80, 80, 80))
        image.save(path)
        checks = []
        comparison.validate_results(self.request, report["results"], self.output, checks, {})
        failures = {check["name"] for check in checks if check["status"] == "fail"}
        self.assertIn(result["id"] + "/renderedFontFile", failures)
        self.assertIn(result["id"] + "/cache-roundtrip-rounding", failures)

    def test_cache_roundtrip_accepts_delta_one_rejects_delta_two(self):
        direct = Image.new("RGB", (440, 44), comparison.BACKGROUND)
        for scale in (1, 2):
            for phase in (0, 0.5):
                sample = {**self.request["samples"][0], "scale": scale, "phase": phase}
                for delta in (0, 1, 2):
                    with self.subTest(scale=scale, phase=phase, delta=delta):
                        cached = direct.copy()
                        cached.putpixel((12, 20), (24 + delta, 24 + delta, 24 + delta))
                        cached.putpixel((13, 20), (24, 24 + delta, 24))
                        checks = []
                        comparison.check_cache_roundtrip(sample, direct, cached, checks)
                        check = checks[0]
                        self.assertEqual(check["status"], "pass" if delta <= 1 else "fail")
                        self.assertEqual(check["exact"], delta == 0)
                        self.assertEqual(check["differingPixelCount"], 2 if delta else 0)
                        self.assertEqual(check["maxChannelDelta"], delta)
        checks = []
        comparison.check_cache_roundtrip(sample, direct, Image.new("RGB", (1, 1)), checks)
        self.assertEqual(checks[0]["status"], "fail")
        self.assertFalse(checks[0]["exact"])

    def test_cap_height_calibration_tolerances_are_device_pixels(self):
        cases = ((8, 8.0002, "pass"), (2, 2.019, "pass"), (2, 2.021, "fail"),
                 (20, 20.099, "pass"), (20, 20.101, "fail"),
                 (8, 0, "fail"), (8, None, "fail"), (8, float("nan"), "fail"))
        for scale in (1, 2):
            sample = {**self.request["samples"][0], "scale": scale}
            for juce, pango, status in cases:
                with self.subTest(scale=scale, juce=juce, pango=pango):
                    checks = []
                    comparison.check_cap_calibration(
                        sample, {"juceCapHeight": juce, "pangoCapHeight": pango}, checks)
                    self.assertEqual(checks[0]["status"], status)
                    if pango and pango == pango:
                        self.assertAlmostEqual(checks[0]["absoluteErrorDevicePixels"], abs(juce - pango))
                        self.assertAlmostEqual(checks[0]["relativeError"], abs(juce - pango) / juce)

    def test_renderer_assertion_fails_even_with_successful_exit_and_valid_results(self):
        process, report = self.run_stub(stderr="JUCE Assertion failure in Lifecycle.cpp:42")
        self.assertEqual(process.returncode, 1)
        self.assertEqual(report["process"]["returncode"], 0)
        self.assertEqual(report["status"], "fail")
        self.assertIn("Assertion failure", report["process"]["stderr"])
        failures = [check["name"] for check in report["checks"] if check["status"] == "fail"]
        self.assertEqual(failures, ["renderer-no-assertion-failure"])
        self.assertEqual(len(report["results"]["samples"]), 56)

    def test_missing_renderer_and_subprocess_failure_write_report(self):
        renderer = self.output / "failing-helper"
        font = {"path": str(self.font), "sha256": comparison.sha256(self.font)}
        for body in (None, "import sys; sys.exit(3)", "import time; time.sleep(10)"):
            renderer.unlink(missing_ok=True)
            if body is not None:
                renderer.write_text(f"#!{sys.executable}\n{body}\n")
                renderer.chmod(0o755)
            args = comparison.parse_args(["--output", str(self.output),
                                          "--renderer", str(renderer), "--timeout", "0.1"])
            with patch.object(comparison, "system_settings", return_value={}), \
                    patch.object(comparison, "resolve_font", return_value=font):
                self.assertEqual(comparison.run_comparison(args), 1)
            report = json.loads((self.output / "report.json").read_text())
            self.assertEqual(report["status"], "fail")
            self.assertIn("error", report)
            if body is not None:
                self.assertEqual(report["process"]["returncode"], 3 if "sys.exit" in body else None)

    def test_duplicate_or_missing_sample_ids_are_rejected(self):
        sample = self.request["samples"][0]
        for returned in ([], [sample, sample]):
            with self.assertRaisesRegex(ValueError, "exactly once"):
                comparison.validate_results(self.request, {"samples": returned}, self.output, [], {})


if __name__ == "__main__":
    unittest.main()
