"""Actual subprocess checks for observer timeout, deadline, and process failure."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest


SCRIPT = Path("tools/verify_process.py").resolve()


class MigrationSupervisionTest(unittest.TestCase):
    def shell(self, action, root, *args):
        return subprocess.run([sys.executable, str(SCRIPT), action, str(root), *args],
                              capture_output=True, text=True, timeout=14, check=False)

    def test_wait_timeout_preserves_and_recovers_single_process(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            cmd = ["--timeout", "8", "--", sys.executable, "-c",
                   "import sys,time; print('started',flush=True); print('diagnostic',file=sys.stderr); time.sleep(2.5)"]
            self.assertEqual(self.shell("start", root, *cmd).returncode, 0)
            first = self.shell("wait", root, "--seconds", "1")
            self.assertEqual(first.returncode, 2, first.stderr)
            active = json.loads(first.stdout)
            self.assertEqual(active["state"], "running")
            self.assertTrue(active["supervisor_alive"] and active["process_alive"])
            self.assertEqual(self.shell("start", root, *cmd).returncode, 0)
            completed = self.shell("wait", root, "--seconds", "6")
            self.assertEqual(completed.returncode, 0, completed.stderr)
            self.assertEqual(json.loads(completed.stdout)["pid"], active["pid"])
            self.assertEqual((root / "stdout.log").read_text().splitlines(), ["started"])
            self.assertEqual((root / "stderr.log").read_text().splitlines(), ["diagnostic"])

    def test_process_timeout_is_durable(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            self.assertEqual(self.shell("start", root, "--timeout", "1", "--",
                                        sys.executable, "-c", "import time; time.sleep(30)").returncode, 0)
            result = self.shell("wait", root, "--seconds", "5")
            self.assertEqual(result.returncode, 124, result.stderr)
            state = json.loads((root / "status.json").read_text())
            self.assertEqual((state["state"], state["exit_status"], state["child_exit_status"]),
                             ("process-timeout", 124, -9))

    def test_process_failure_preserves_exit_and_streams(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            self.assertEqual(self.shell("start", root, "--timeout", "8", "--", sys.executable, "-c",
                                        "import sys; print('out'); print('err',file=sys.stderr); sys.exit(9)").returncode, 0)
            result = self.shell("wait", root, "--seconds", "5")
            self.assertEqual(result.returncode, 9, result.stderr)
            self.assertEqual(json.loads(result.stdout)["state"], "process-failed")
            self.assertEqual((root / "stdout.log").read_text().strip(), "out")
            self.assertEqual((root / "stderr.log").read_text().strip(), "err")
