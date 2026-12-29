import json
import plistlib
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import deploy_plugins as deploy


class Deployment(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        self.state = root / "history"
        self.directory = root / "plugins"
        self.source = root / "build"
        self.paths = deploy.GROUPS["cycle-v2"][1]
        self.target = self.directory / "CycleV2.vst3"
        self.state.mkdir()
        output = patch.object(deploy, "OUTPUT", self.source)
        output.start()
        self.addCleanup(output.stop)

    def install(self, number):
        for path in self.paths:
            bundle = self.source / path
            binary = bundle / "Contents/MacOS" / bundle.stem
            binary.parent.mkdir(parents=True, exist_ok=True)
            binary.write_text(str(number))
            (bundle / "Contents/Info.plist").write_bytes(plistlib.dumps(dict(CFBundleVersion=str(number))))
            manifest = bundle / deploy.MANIFEST
            manifest.parent.mkdir(exist_ok=True)
            manifest.write_text(json.dumps(dict(build=number, configuration="Release", release="1.0.0",
                                                modified=False, revision="abc", fingerprint="123")))
        with patch("subprocess.run"):
            deploy.publish(self.paths, number, self.directory, self.state)

    def test_history_and_counter_survive_rollback(self):
        for number in range(90001, 90006):
            self.install(number)
        self.assertEqual(len(list(self.state.rglob("*.vst3"))), 3)
        self.assertEqual(deploy.reserve(self.state, self.directory), 90006)
        with patch("subprocess.run"):
            deploy.publish(self.paths, None, self.directory, self.state)
        self.assertIn("90004", deploy.describe(self.target))
        self.assertEqual(deploy.reserve(self.state, self.directory), 90007)
        with patch("subprocess.run"):
            deploy.publish(self.paths, None, self.directory, self.state, rollback=3)
        self.assertIn("90002", deploy.describe(self.target))

    def test_second_swap_failure_restores_whole_group(self):
        self.paths = self.paths + ["effects/VST3/Amaranth Delay.vst3"]
        self.install(1)
        rename = Path.rename

        def fail_second(source, destination):
            if source.name == "Amaranth Delay.vst3" and destination.parent == self.directory:
                raise OSError("swap failed")
            return rename(source, destination)

        with patch.object(Path, "rename", fail_second), self.assertRaisesRegex(OSError, "swap failed"):
            self.install(2)
        for path in self.paths:
            self.assertIn("1.0.0.1 ", deploy.describe(self.directory / Path(path).name))
