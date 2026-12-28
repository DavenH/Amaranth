#!/usr/bin/env python3
"""Exact-byte recovery tests against the real Cycle 1 generated source corpus."""

import binascii
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/extract_cycle_v1_ui_assets.py"
SPEC = importlib.util.spec_from_file_location("extract_cycle_v1_ui_assets", SCRIPT)
recovery = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(recovery)

# Independent fingerprints of declared-size PNGs, not the generated zero padding.
EXPECTED = {
    "folder.png": (3252, 30, 20, "333c240e024ea8b6ddf2d9c9b055df7c622bcd2e3b53bfa2f93f15ab45713c62"),
    "grabtex.png": (343, 32, 32, "8de45ab9f357d44a0ffa7869005ce6e3df97714c56f7c0d76dec41e353d5363a"),
    "icons.png": (21215, 288, 216, "f972689537c4680550fd4f54dd97c08f1eb675a61591670a5f2897b97e795ef2"),
    "keys2.png": (4109, 60, 84, "edc5f7d8c44b12d480e4f836fa7c529d09cb1547917d0c8d6dac47732eea3cb3"),
    "mag.png": (638, 24, 24, "04b79da61d842983420cb5fb8fc50cee0cb1b75adc51d3a7501d29c916686453"),
    "blue.png": (491, 512, 1, "807a3d0fa6f50764a4a1c8724111a56b57b74e0fff60a63646775244a788c38b"),
    "burntalum.png": (427, 512, 1, "ff0dfdda48a0cc42db0af8accc3eee05ba85a7c7e1b004049d216de2e52aac05"),
    "magenta.png": (394, 512, 1, "39c00e1757d3bff84158e33966045fce2962a5d84da54695b967341fd3232b84"),
    "bannertitle.png": (10239, 371, 69, "bae30ced4e4a98136c4f80468739ab0724cd01178a6c33f3b8e814a1bc699b69"),
    "blackground.png": (7674, 256, 256, "914fb0bf7570a7bcc6c1e01ff682ad32c1fe3e19800a217bd8b7499083a3d0a8"),
    "cycleicon.png": (3986, 72, 72, "943aa1359c608ef29dc2b0043c170a06012f12f40880a80a8a1e06431996b693"),
    "cyclelogo.png": (12911, 160, 65, "486a807c48e86a9e84c4c3398ca356dbe6d52537bd090ab2e81158d9c7a6e56d"),
    "mouseparts2.png": (2528, 68, 29, "14e741aab0e2306a19b29153a1a84ff0d4b16047524fe8da566578d9aeeea91d"),
}
ORIGINAL_STEMS = (
    "lib/src/Binary/Images",
    "lib/src/Binary/Gradients",
    "cycle/src/Binary/CycleImages",
)
SOURCE_PATHS = tuple(stem + suffix for stem in ORIGINAL_STEMS for suffix in (".h", ".cpp")) + (
    "lib/src/UI/MiscGraphics.cpp",
    "cycle/src/App/Initializer.cpp",
    "lib/src/Definitions.h",
)


def original_arrays():
    result = {}
    for stem in ORIGINAL_STEMS:
        source = (ROOT / (stem + ".cpp")).read_text()
        header = (ROOT / (stem + ".h")).read_text()
        for namespace, symbol, array in re.findall(r"const char\* (\w+)::(\w+)_png = \(const char\*\) (\w+);", source):
            body = re.search(r"unsigned char " + array + r"\[\] = \{(.*?)\};", source, re.DOTALL)[1]
            data = bytes(int(value.strip()) for value in body.split(","))
            size = int(re.search(symbol + r"_pngSize\s*=\s*([0-9]+)", header)[1])
            result[symbol + ".png"] = (data, size, namespace, array, stem)
    return result


def directory_snapshot(path):
    if not path.exists():
        return None
    return {
        item.name: (item.read_bytes(), item.stat().st_mtime_ns)
        for item in path.iterdir() if item.is_file()
    }


class OriginalAssetRecoveryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.originals = original_arrays()
        cls.files = recovery.recover_files(ROOT)

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.work = Path(self.temporary.name)
        self.output = self.work / "assets"

    def copy_source_root(self):
        root = self.work / "source"
        for relative in SOURCE_PATHS:
            destination = root / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes((ROOT / relative).read_bytes())
        return root

    def run_script(self, root=ROOT, output=None, check=False):
        command = [sys.executable, "-B", str(SCRIPT), "--root", str(root),
                   "--output", str(self.output if output is None else output)]
        if check:
            command.append("--check")
        return subprocess.run(command, cwd=self.work, capture_output=True, text=True, timeout=15)

    def assert_failed(self, result, message):
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn(message, result.stderr)
        self.assertNotIn("Traceback", result.stderr)

    def replace_icon_array(self, root, data):
        path = root / "lib/src/Binary/Images.cpp"
        source = path.read_text()
        pattern = r"(static const unsigned char temp12\[\] = \{).*?(\};)"
        source, count = re.subn(pattern, lambda match: match[1] + ",".join(map(str, data)) + match[2], source, flags=re.DOTALL)
        self.assertEqual(count, 1)
        path.write_text(source)

    def set_icon_declared_size(self, root, size):
        path = root / "lib/src/Binary/Images.h"
        source, count = re.subn(r"(icons_pngSize\s*=\s*)[0-9]+", lambda match: match[1] + str(size), path.read_text())
        self.assertEqual(count, 1)
        path.write_text(source)

    def test_real_originals_are_complete_exact_declared_bytes(self):
        self.assertEqual(set(self.originals), set(EXPECTED))
        self.assertEqual(set(self.files), set(EXPECTED) | {"manifest.json"})
        manifest = json.loads(self.files["manifest.json"])
        records = {record["file"]: record for record in manifest["assets"]}
        self.assertEqual(len(records), 13)
        for name, (size, width, height, digest) in EXPECTED.items():
            with self.subTest(asset=name):
                array, declared, namespace, array_name, stem = self.originals[name]
                self.assertEqual(declared, size)
                self.assertEqual(array[size:], b"\0\0")
                self.assertEqual(self.files[name], array[:size])
                self.assertEqual(len(self.files[name]), size)
                self.assertEqual(hashlib.sha256(self.files[name]).hexdigest(), digest)
                self.assertEqual(struct.unpack_from(">II", self.files[name], 16), (width, height))
                self.assertEqual(records[name], {
                    "file": name, "source": stem + ".cpp", "header": stem + ".h",
                    "symbol": namespace + "::" + name[:-4] + "_png", "array": array_name,
                    "declared_size": size, "array_padding_bytes": 2, "sha256": digest,
                    "width": width, "height": height, "bit_depth": 8,
                    "colour_type": 2 if height == 1 else 6,
                })

    def test_checked_in_resources_match_real_sources(self):
        output = ROOT / "cycle-qt/resources/cycle-v1"
        self.assertEqual(recovery.synchronize_files(output, self.files, check=True), 0)

    def test_manifest_describes_original_cursors_and_font_roles(self):
        manifest = json.loads(self.files["manifest.json"])
        atlas = manifest["icon_atlas"]
        self.assertEqual((atlas["columns"], atlas["rows"], atlas["cell_width"], atlas["cell_height"]), (12, 9, 24, 24))
        expected = {
            "PencilCursor": ([1, 2], [0, 0]),
            "PencilEditCursor": ([2, 2], [0, 0]),
            "CrossCursor": ([0, 2], [11, 11]),
            "CrossAddCursor": ([5, 6], [11, 11]),
            "CrossSubCursor": ([4, 6], [11, 11]),
            "NotApplicableCursor": ([8, 7], [0, 0]),
        }
        self.assertEqual({item["id"]: (item["cell"], item["hotspot"]) for item in atlas["cursors"]}, expected)
        for item in atlas["cursors"]:
            self.assertEqual(item["rect"], [24 * item["cell"][0], 24 * item["cell"][1], 24, 24])
        fonts = manifest["fonts"]
        self.assertEqual(fonts["families"], {"windows": "Verdana", "macos": "Helvetica", "linux": "Ubuntu"})
        self.assertFalse(fonts["embedded_silkscreen_loaded_by_init"])
        self.assertEqual({item["id"]: (item["constructor_height"], item["juce_height"])
                          for item in fonts["roles"]}, {
            "silkscreen": (9, 7.4), "verdana12": (12, 12), "verdana16": (16, 16),
        })
        self.assertTrue(all(item["style"] == "plain" and item["family_constant"] == "FontFace"
                            for item in fonts["roles"]))

    def test_cli_requires_explicit_root_and_output(self):
        for arguments in ([], ["--root", str(ROOT)], ["--output", str(self.output)]):
            with self.subTest(arguments=arguments):
                result = subprocess.run([sys.executable, "-B", str(SCRIPT), *arguments],
                                        cwd=self.work, capture_output=True, text=True, timeout=15)
                self.assertEqual(result.returncode, 2)
                self.assertFalse(self.output.exists())

    def test_cli_is_idempotent_and_check_never_rewrites(self):
        before_sources = {path: (ROOT / path).read_bytes() for path in SOURCE_PATHS}
        first = self.run_script()
        self.assertEqual(first.returncode, 0, first.stderr)
        snapshot = directory_snapshot(self.output)
        second = self.run_script()
        self.assertEqual(second.returncode, 0, second.stderr)
        self.assertIn("0 files updated", second.stdout)
        self.assertEqual(directory_snapshot(self.output), snapshot)
        checked = self.run_script(check=True)
        self.assertEqual(checked.returncode, 0, checked.stderr)
        self.assertEqual(directory_snapshot(self.output), snapshot)
        self.assertEqual({path: (ROOT / path).read_bytes() for path in SOURCE_PATHS}, before_sources)

    def test_output_is_root_relative_and_manifest_is_checkout_independent(self):
        root = self.copy_source_root()
        result = self.run_script(root=root, output="recovered-assets")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse((self.work / "recovered-assets").exists())
        output = root / "recovered-assets"
        self.assertEqual({path.name: path.read_bytes() for path in output.iterdir()}, self.files)
        checked = self.run_script(root=root, output="recovered-assets", check=True)
        self.assertEqual(checked.returncode, 0, checked.stderr)

    def test_check_rejects_missing_and_changed_outputs_without_writing(self):
        missing = self.run_script(check=True)
        self.assert_failed(missing, "missing output directory")
        self.assertFalse(self.output.exists())
        recovery.synchronize_files(self.output, self.files)
        for name, replacement in (("icons.png", self.files["icons.png"][:-1]),
                                  ("manifest.json", b"{}\n"), ("blue.png", None)):
            with self.subTest(asset=name):
                path = self.output / name
                if replacement is None:
                    path.unlink()
                else:
                    path.write_bytes(replacement)
                snapshot = directory_snapshot(self.output)
                self.assert_failed(self.run_script(check=True), name)
                self.assertEqual(directory_snapshot(self.output), snapshot)
                path.write_bytes(self.files[name])

    def test_managed_directory_refuses_unknown_entries_or_symlinks(self):
        recovery.synchronize_files(self.output, self.files)
        note = self.output / "user-note.txt"
        note.write_text("Do not delete or overwrite")
        for check in (False, True):
            self.assert_failed(self.run_script(check=check), "unexpected output entry")
            self.assertEqual(note.read_text(), "Do not delete or overwrite")
        note.unlink()
        icon = self.output / "icons.png"
        icon.unlink()
        target = self.work / "do-not-overwrite.png"
        target.write_bytes(b"unrelated user bytes")
        icon.symlink_to(target)
        self.assert_failed(self.run_script(), "unexpected output entry")
        self.assertEqual(target.read_bytes(), b"unrelated user bytes")
        link = self.work / "linked-output"
        link.symlink_to(self.output, target_is_directory=True)
        self.assert_failed(self.run_script(output=link), "must not be a symlink")

    def test_wrong_declared_sizes_fail_before_any_output(self):
        root = self.copy_source_root()
        for size in (0, 21214, 21216, 21218):
            with self.subTest(size=size):
                self.set_icon_declared_size(root, size)
                self.assert_failed(self.run_script(root=root), "icons_png")
                self.assertFalse(self.output.exists())

    def test_truncated_real_array_is_not_silently_sliced(self):
        root = self.copy_source_root()
        self.replace_icon_array(root, self.originals["icons.png"][0][:-3])
        self.assert_failed(self.run_script(root=root), "declared size")
        self.assertFalse(self.output.exists())

    def test_invalid_byte_literals_and_duplicate_declarations_are_rejected(self):
        root = self.copy_source_root()
        path = root / "lib/src/Binary/Images.cpp"
        original = path.read_text()
        for token in ("999", "137oops"):
            with self.subTest(token=token):
                path.write_text(original.replace("temp12[] = {137,", "temp12[] = {" + token + ",", 1))
                self.assert_failed(self.run_script(root=root), "byte literal")
        path.write_text(original)
        header = root / "lib/src/Binary/Images.h"
        header.write_text(header.read_text().replace("const int           icons_pngSize = 21215;",
                          "const int icons_pngSize = 21215; const int icons_pngSize = 21215;"))
        self.assert_failed(self.run_script(root=root), "duplicate icons_png")
        self.assertFalse(self.output.exists())

    def test_only_one_optional_trailing_array_separator_is_accepted(self):
        original = self.originals["icons.png"][0]
        body = ",".join(map(str, original))
        self.assertEqual(recovery.parse_byte_array(body + ",", "real icons"), original)
        with self.assertRaisesRegex(recovery.RecoveryError, "decimal byte literals"):
            recovery.parse_byte_array(body + ",,", "real icons")

    def test_real_png_corruption_and_invalid_zlib_are_rejected(self):
        root = self.copy_source_root()
        original = self.originals["icons.png"][0]
        offset = 8
        while original[offset + 4:offset + 8] != b"IDAT":
            offset += struct.unpack_from(">I", original, offset)[0] + 12
        end = offset + struct.unpack_from(">I", original, offset)[0] + 12
        corrupted = bytearray(original)
        corrupted[offset + 8] ^= 1
        self.replace_icon_array(root, corrupted)
        self.assert_failed(self.run_script(root=root), "CRC mismatch")
        crc = binascii.crc32(corrupted[offset + 4:end - 4]) & 0xffffffff
        struct.pack_into(">I", corrupted, end - 4, crc)
        self.replace_icon_array(root, corrupted)
        self.assert_failed(self.run_script(root=root), "compressed image data")
        self.assertFalse(self.output.exists())

    def test_v2_atlas_cannot_replace_original_even_with_matching_declared_size(self):
        v2 = (ROOT / "cycle-v2/resources/icons.png").read_bytes()
        self.assertNotEqual(v2, self.files["icons.png"])
        root = self.copy_source_root()
        self.replace_icon_array(root, v2 + b"\0\0")
        self.set_icon_declared_size(root, len(v2))
        self.assert_failed(self.run_script(root=root), "unexpected original PNG dimensions/format")
        self.assertFalse(self.output.exists())

    def test_changed_cursor_source_fails_instead_of_emitting_stale_hotspots(self):
        root = self.copy_source_root()
        path = root / "lib/src/UI/MiscGraphics.cpp"
        path.write_text(path.read_text().replace("hotspot = { 11, 11 }", "hotspot = { 10, 11 }", 1))
        self.assert_failed(self.run_script(root=root), "audited cursor source changed")
        self.assertFalse(self.output.exists())

    def test_changed_atlas_geometry_fails_instead_of_retaining_stale_cells(self):
        root = self.copy_source_root()
        path = root / "lib/src/UI/MiscGraphics.cpp"
        path.write_text(path.read_text().replace(
            "const_cast<MiscGraphics*>(this)->ensureIconsLoaded();",
            "const_cast<MiscGraphics*>(this)->ensureIconsLoaded(); x = 0;",
        ))
        self.assert_failed(self.run_script(root=root), "original atlas crop changed")
        self.assertFalse(self.output.exists())

    def test_malformed_font_height_is_reported_without_a_traceback(self):
        root = self.copy_source_root()
        path = root / "lib/src/UI/MiscGraphics.cpp"
        path.write_text(path.read_text().replace("setHeight(7.4f)", "setHeight(7..4f)"))
        self.assert_failed(self.run_script(root=root), "unsupported shared font roles/overrides")
        self.assertFalse(self.output.exists())

    def test_font_metadata_is_read_from_active_source(self):
        root = self.copy_source_root()
        path = root / "lib/src/UI/MiscGraphics.cpp"
        path.write_text(path.read_text().replace("silkscreen->setHeight(7.4f)", "silkscreen->setHeight(7.5f)"))
        files = recovery.recover_files(root)
        fonts = json.loads(files["manifest.json"])["fonts"]
        self.assertEqual(fonts["roles"][0]["juce_height"], 7.5)
        recovery.synchronize_files(self.output, self.files)
        snapshot = directory_snapshot(self.output)
        self.assert_failed(self.run_script(root=root, check=True), "manifest.json")
        self.assertEqual(directory_snapshot(self.output), snapshot)


if __name__ == "__main__":
    unittest.main()
