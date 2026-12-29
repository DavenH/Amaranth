import json
import os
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
