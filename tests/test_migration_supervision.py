"""Actual subprocess checks for observer timeout, deadline, and process failure."""
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest


SCRIPT = Path("tools/verify_process.py").resolve()
PREFLIGHT = Path(".github/scripts/android-build-preflight.sh").resolve()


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


class AndroidDependencyPreflightTest(unittest.TestCase):
    def run_preflight(self, root, allowed):
        stub = root / "gradle"
        stub.write_text("""#!/usr/bin/env bash
set -eu
source_id=$PREFERANS_CENTRAL_ENDPOINT
if [[ "$*" == *--offline* ]]; then
    printf 'offline:%s\n' "$source_id" >> invocations
    if [[ -f ready && $(cat ready) == "$source_id" ]]; then exit 0; fi
    printf '%s\n' 'No cached version available for offline mode.'
    exit 1
fi
printf 'online:%s\n' "$source_id" >> invocations
if [[ "$source_id" != "$TEST_AVAILABLE_ENDPOINT" ]]; then
    printf '%s\n' 'Received status code 429 from server: Too Many Requests'
    exit 1
fi
mkdir -p app/build/outputs/apk/debug
printf '%s\n' 'preflight test fixture' > app/build/outputs/apk/debug/app-debug.apk
printf '%s\n' "$source_id" > ready
""")
        stub.chmod(0o700)
        invocation = root / "invocations"
        invocation.unlink(missing_ok=True)
        result = subprocess.run(["bash", str(PREFLIGHT)], cwd=root, capture_output=True, text=True,
                                timeout=12, check=False,
                                env={**os.environ, "PATH": f"{root}:{os.environ['PATH']}",
                                     "PREFERANS_PERMANENT_SIGNING": "0", "PREFERANS_INITIAL_CENTRAL": "primary",
                                     "TEST_AVAILABLE_ENDPOINT": allowed})
        return result, invocation.read_text().splitlines()

    def test_android_preflight_reuses_the_mirror_cache_offline(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            result, calls = self.run_preflight(root, "mirror")
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(calls, ["offline:primary", "offline:alternate", "offline:mirror",
                                     "online:primary", "online:alternate", "online:mirror", "offline:mirror"])
            self.assertEqual((root / "ui-proof/central-endpoint.txt").read_text().strip(), "mirror")
            result, calls = self.run_preflight(root, "")
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual(calls, ["offline:primary", "offline:alternate", "offline:mirror"])

    def test_android_preflight_rate_limit_exhausts_the_bounded_endpoints(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            result, calls = self.run_preflight(root, "")
            self.assertEqual(result.returncode, 1)
            self.assertIn("Dependency acquisition exhausted", result.stdout)
            self.assertEqual(calls, ["offline:primary", "offline:alternate", "offline:mirror",
                                     "online:primary", "online:alternate", "online:mirror"])
            self.assertFalse((root / "ui-proof/prebuilt-apk.sha256").exists())
