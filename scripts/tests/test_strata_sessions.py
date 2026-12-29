import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

SCRIPTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SCRIPTS))

from cycle_automation_support.lifecycle import strata_sessions
from cycle_automation_support.session import command


CLI = [sys.executable, str(SCRIPTS / "cycle_automation.py")]


class SessionDiscovery(unittest.TestCase):
    def test_stale_socket_is_ignored_and_left_alone(self):
        with tempfile.TemporaryDirectory(prefix=f"strata-{os.getuid()}-123-", dir="/tmp") as directory:
            path = Path(directory) / "agent.sock"
            with socket.socket(socket.AF_UNIX) as stale:
                stale.bind(str(path))
            self.assertNotIn(str(path), [entry["socket"] for entry in strata_sessions()])
            self.assertTrue(path.is_socket())

    def test_unknown_pid_does_not_start_a_managed_app(self):
        result = subprocess.run([*CLI, "repl", "--product", "daw", "--attach", "-1"],
                                input="", text=True, capture_output=True, timeout=5)
        self.assertEqual(result.returncode, 2)
        self.assertIn("PID -1", result.stderr)


@unittest.skipUnless(os.environ.get("DAW_HOST"), "Set DAW_HOST to the built Strata executable")
class StrataSessions(unittest.TestCase):
    def launch(self, *args):
        child = subprocess.Popen([os.environ["DAW_HOST"], "--temporary-catalog", *args])
        self.addCleanup(self.stop, child)
        return child

    @staticmethod
    def stop(child):
        if child.poll() is None:
            child.kill()
            child.wait(timeout=5)

    def find(self, child):
        for _ in range(100):
            self.assertIsNone(child.poll())
            entries = strata_sessions(child.pid)
            if entries:
                self.assertEqual(len(entries), 1)
                return entries[0]
            time.sleep(.05)
        self.fail("Strata did not publish a session")

    def test_two_ordinary_launches_keep_independent_live_documents(self):
        first = self.launch()
        a = self.find(first)
        second = self.launch()
        b = self.find(second)
        self.assertNotEqual(a["socket"], b["socket"])
        directory = Path(a["socket"]).parent
        self.assertEqual(directory.stat().st_mode & 0o777, 0o700)
        status = json.loads(subprocess.check_output([*CLI, "status"], timeout=5))
        self.assertIn(a, status["strata_sessions"])
        self.assertIn(b, status["strata_sessions"])
        edit = json.dumps({"type": "renameProject", "name": "Live edits"})
        output = subprocess.check_output([*CLI, "repl", "--product", "daw", "--attach", str(first.pid)],
                                         input=edit + "\n:reconnect\ninspectSession\n:exit\n", text=True, timeout=5)
        summary = json.loads(output.splitlines()[-1])["result"]["data"]
        self.assertEqual(summary["project"], "Live edits")
        self.assertTrue(summary["modified"])
        self.assertEqual(self.find(first)["project"], "Live edits")
        self.assertEqual(self.find(second)["project"], "Untitled")
        command(a["socket"], {"type": "quit"})
        self.assertEqual(first.wait(timeout=10), 0)
        self.assertFalse(directory.exists())
        self.assertEqual(self.find(second)["socket"], b["socket"])
        command(b["socket"], {"type": "quit"})
        self.assertEqual(second.wait(timeout=10), 0)

    def test_explicit_session_stays_under_caller_control(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as directory:
            path = Path(directory) / "explicit.sock"
            child = self.launch("--headless", "--agent-session", str(path))
            for _ in range(100):
                if path.is_socket():
                    break
                time.sleep(.05)
            self.assertEqual(command(path, {"type": "ping"})["result"]["data"], "Strata")
            self.assertNotIn(child.pid, [entry["pid"] for entry in strata_sessions()])
            command(path, {"type": "quit"})
            self.assertEqual(child.wait(timeout=10), 0)
            self.assertTrue(path.parent.exists())
            self.assertFalse(path.exists())

    def wait_for_project(self, call, allow_errors=False):
        for _ in range(200):
            result = call("inspectProject")
            if not result["loading"]:
                if not allow_errors:
                    self.assertFalse(result["errors"])
                return result
            time.sleep(.05)
        self.fail("Plugin load timed out")

    @unittest.skipUnless(sys.platform == "darwin" and os.environ.get("DAW_PLUGIN"),
                         "Set DAW_PLUGIN to a local Release CycleV2 VST3")
    def test_build_recall(self):
        import deploy_plugins as deploy

        source = Path(os.environ["DAW_PLUGIN"]).resolve()
        if source.name != "CycleV2.vst3" or not (source / deploy.MANIFEST).is_file():
            self.skipTest("Requires a versioned CycleV2 bundle")
        data = json.loads((source / deploy.MANIFEST).read_text())
        if data.get("published") or data["configuration"] != "Release":
            self.skipTest("Requires a development copy built in Release")
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            dev = root / "workspace" / source.name
            published = root / "published" / source.name
            shutil.copytree(source, dev)
            deploy.prepare(source, published, data["build"])
            child = self.launch("--headless")
            address = self.find(child)["socket"]

            def call(op, **params):
                return command(address, {"type": op, **params})["result"]["data"]

            for bundle in (dev, published):
                job = call("scanPlugins", path=str(bundle))
                for _ in range(400):
                    status = call("getScanStatus", **job)
                    if status["status"] != "running":
                        break
                    time.sleep(.05)
                self.assertEqual(status["status"], "done", status)
            self.assertEqual(call("listPlugins")["plugins"][0]["path"], str(published))
            call("addTrack", trackId="lead")
            target = dict(trackId="lead", slotId="synth")
            call("loadInstrument", **target, plugin=str(dev))
            self.wait_for_project(call)
            call("pinPlugin", **target, pinned=True)
            call("saveProject", path=str(root / "pinned.amr"))
            call("pinPlugin", **target, pinned=False)
            self.wait_for_project(call)
            (dev / deploy.MANIFEST).write_text(json.dumps(dict(data, fingerprint="b" * 64)))
            call("saveProject", path=str(root / "free.amr"))
            report = call("inspectPlugin", slotId="synth")
            self.assertEqual(report["savedBuild"], data)
            self.assertNotEqual(report["diskBuild"], report["loadedBuild"])
            call("newProject")
            self.wait_for_project(call)
            shutil.rmtree(dev)
            call("openProject", path=str(root / "pinned.amr"))
            self.assertIn("Pinned build unavailable", " ".join(self.wait_for_project(call, allow_errors=True)["errors"]))
            call("openProject", path=str(root / "free.amr"))
            self.wait_for_project(call)
            report = call("inspectPlugin", slotId="synth")
            self.assertTrue(report["loadedBuild"]["published"])
            self.assertEqual(report["savedBuild"], data)
            call("quit")
            self.assertEqual(child.wait(timeout=10), 0)

    @unittest.skipUnless(sys.platform == "darwin" and os.environ.get("DAW_PLUGIN") and os.environ.get("DAW_EFFECT"),
                         "Set DAW_PLUGIN and DAW_EFFECT to an instrument and effect VST3 on macOS")
    def test_recursive_vst3_catalog_refresh(self):
        with tempfile.TemporaryDirectory(dir="/tmp") as home:
            vendor = Path(home) / "Library/Audio/Plug-Ins/VST3/Vendor"
            vendor.mkdir(parents=True)
            synth = vendor / "Synth.vst3"
            effect = vendor / "Effect.vst3"
            broken = vendor / "Broken.vst3"
            synth.symlink_to(Path(os.environ["DAW_PLUGIN"]).resolve(strict=True))
            effect.symlink_to(Path(os.environ["DAW_EFFECT"]).resolve(strict=True))
            broken.mkdir()
            child = subprocess.Popen([os.environ["DAW_HOST"], "--temporary-catalog", "--headless"],
                                     env={**os.environ, "CFFIXED_USER_HOME": home})
            self.addCleanup(self.stop, child)
            path = self.find(child)["socket"]

            def call(op, **params):
                return command(path, {"type": op, **params})["result"]["data"]

            def scan(**params):
                job = call("scanPlugins", **params)
                deadline = time.monotonic() + 90
                while time.monotonic() < deadline:
                    result = call("getScanStatus", **job)
                    if result["status"] != "running":
                        self.assertEqual(result["status"], "done", result)
                        return call("listPlugins")
                    time.sleep(.05)
                self.fail("Scan timed out")

            custom = str(Path(os.environ["DAW_PLUGIN"]).resolve())
            scan(path=custom)
            catalog = scan()
            entries = [(p["path"], p["instrument"]) for p in catalog["plugins"]]
            self.assertIn((str(synth), True), entries)
            self.assertIn((str(effect), False), entries)
            self.assertIn((custom, True), entries)
            self.assertIn(str(broken), catalog["failed"])

            self.assertFalse(call("inspectSession")["modified"])
            call("addTrack", trackId="lead")
            call("loadInstrument", trackId="lead", slotId="synth", plugin=str(synth))
            self.wait_for_project(call)
            parameter = next(p for p in call("listParameters", slotId="synth") if p["parameterId"])
            call("createAutomationClip", trackId="lead", clipId="curve", startBeat=0, lengthBeats=4,
                 slotId="synth", parameterId=parameter["parameterId"])
            archive = str(Path(home) / "song.amr")
            call("saveProject", path=archive)
            call("newProject")
            self.wait_for_project(call)
            synth.unlink()
            broken.rmdir()
            refreshed = scan()
            paths = [p["path"] for p in refreshed["plugins"]]
            self.assertNotIn(str(synth), paths)
            self.assertNotIn(str(broken), refreshed["failed"])
            self.assertEqual(paths.count(str(effect)), 1)
            self.assertIn(custom, paths)
            call("openProject", path=archive)
            missing = self.wait_for_project(call, allow_errors=True)
            self.assertTrue(missing["errors"])
            target = dict(trackId="lead", slotId="synth")
            with self.assertRaises(RuntimeError):
                call("relinkPlugin", **target, plugin=str(effect))
            self.assertFalse(call("inspectSession")["modified"])
            call("relinkPlugin", **target, plugin=custom)
            self.wait_for_project(call)
            self.assertTrue(call("inspectSession")["modified"])
            call("undo")
            self.assertTrue(self.wait_for_project(call, allow_errors=True)["errors"])
            call("redo")
            self.wait_for_project(call)
            call("saveProject", path=archive)
            call("openProject", path=archive)
            self.wait_for_project(call)
            children = call("inspectTrack", trackId="lead")["children"]
            slot = next(c for c in children if c["kind"] == "instrument")
            self.assertEqual(slot["id"], "synth")
            self.assertIn(custom, slot["description"])
            curve = call("inspectClip", clipId="curve")
            self.assertEqual(curve["slotId"], "synth")
            self.assertEqual(curve["parameterId"], parameter["parameterId"])
            self.check_effect_relink(call, scan, str(effect))
            call("quit")
            self.assertEqual(child.wait(timeout=10), 0)

    def check_effect_relink(self, call, scan, original):
        other = str(Path(os.environ["DAW_EFFECT"]).resolve())
        scan(path=other)
        target = dict(trackId="lead", slotId="fx")
        call("addEffect", **target, plugin=original, insertIndex=2)
        self.wait_for_project(call)
        call("bypassEffect", **target, bypass=True)
        call("relinkPlugin", **target, plugin=other)
        self.wait_for_project(call)
        slot = next(c for c in call("inspectTrack", trackId="lead")["children"] if c["id"] == "fx")
        self.assertIn(other, slot["description"])
        self.assertTrue(slot["bypass"])
        self.assertEqual(slot["insertIndex"], 2)

    @unittest.skipUnless(sys.platform == "darwin" and os.environ.get("STRATA_THREE_GLASS"),
                         "Set STRATA_THREE_GLASS to the three-part Sytrus project on a Mac with FL Studio")
    def test_isolated_sytrus(self):
        child = self.launch("--headless")
        address = self.find(child)["socket"]

        def call(op, **params):
            return command(address, {"type": op, **params})["result"]["data"]

        def wait(probe):
            deadline = time.monotonic() + 20
            while time.monotonic() < deadline:
                value = probe()
                if value:
                    return value
                time.sleep(.05)
            self.fail("Timed out waiting for isolated playback")

        def meters():
            return {m["trackId"]: max(m["left"], m["right"]) for m in call("readMeters")}

        def plugin():
            return call("inspectPlugin", trackId="sy")

        def audible():
            levels = meters()
            return all(levels[t] > .0001 for t in ("sy", "sy2", "sy3"))

        def check_child(pid):
            # Only signal a helper belonging to this test's disposable host.
            self.assertGreater(pid, 1)
            parent = subprocess.check_output(["ps", "-p", str(pid), "-o", "ppid="], text=True)
            self.assertEqual(int(parent), child.pid)

        with tempfile.TemporaryDirectory(dir="/tmp") as folder:
            project = str(Path(folder) / "copy.amr")
            wav = Path(folder) / "mix.wav"
            call("openProject", path=str(Path(os.environ["STRATA_THREE_GLASS"]).resolve(strict=True)))
            self.wait_for_project(call)
            pid = plugin()["helperPid"]
            check_child(pid)
            self.assertEqual(pid, call("inspectPlugin", trackId="sy3")["helperPid"])
            call("saveProject", path=project)
            call("openProject", path=project)
            self.wait_for_project(call)
            self.assertNotEqual(pid, plugin()["helperPid"])

            job = call("renderAudio", path=str(wav))

            def completed():
                result = call("getRenderStatus", **job)
                return result if result["status"] != "running" else None

            render = wait(completed)
            self.assertEqual(render["status"], "done", render)
            self.assertGreater(render["report"]["peak"], .001)
            self.assertEqual(render["report"]["nonFinite"], 0)
            data = wav.read_bytes()
            start = data.index(b"data") + 8
            self.assertTrue(any(data[start:start + 4800 * 8]), "First 100 ms are silent")

            call("addTrack", trackId="control", audio=True)
            call("createAudioClip", trackId="control", clipId="recording", path=str(wav), startBeat=0)
            self.wait_for_project(call)
            call("play", beat=0)
            wait(audible)
            pid = plugin()["helperPid"]
            call("openPluginEditor", trackId="sy")
            check_child(pid)
            os.kill(pid, signal.SIGKILL)
            wait(lambda: plugin()["helperFailed"])
            wait(lambda: meters()["sy"] == 0)
            self.assertGreater(meters()["control"], 0)
            self.assertTrue(call("inspectProject")["errors"])
            call("openPluginEditor", trackId="sy")
            self.assertFalse(call("inspectSession")["loading"])
            self.assertGreater(meters()["control"], 0)
            wait(lambda: plugin()["helperPid"] != pid)
            wait(audible)
            self.assertFalse(call("inspectProject")["errors"])
            call("closePluginEditor", trackId="sy")
            call("quit")
            self.assertEqual(child.wait(timeout=10), 0)
