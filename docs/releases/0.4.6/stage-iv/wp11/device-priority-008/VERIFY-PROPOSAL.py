"""Offline checks for the WP11 device-candidate proposal. No Android calls."""
import ast
import collections
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

import yaml

ROOT = Path.cwd()
WORKFLOW = ROOT / ".github/workflows/android-ui.yml"
LAUNCHER = ROOT / ".github/scripts/wp11-device-008.sh"
DRIVER = ROOT / ".github/scripts/wp11-device-008.py"
REF = "engineering/0.4.6-wp11-device-candidate-008"
SOURCE = "4d4036ef51357056db4e7593023c5c500cd38cb5"
BASE = "8e746113dc0e588ec79046976e794f455c37796d"
spec = importlib.util.spec_from_file_location("device_candidate", DRIVER)
driver = importlib.util.module_from_spec(spec)
spec.loader.exec_module(driver)


class ProposedRoute(unittest.TestCase):
    def test_manual_route_does_not_advance_or_modify_either_existing_job(self):
        current = yaml.load(WORKFLOW.read_text(), Loader=yaml.BaseLoader)
        previous = yaml.load(subprocess.check_output(
            ["git", "show", f"{BASE}:.github/workflows/android-ui.yml"]), Loader=yaml.BaseLoader)
        legacy = current["jobs"]["emulator"].copy()
        self.assertEqual(legacy.pop("if"), f"github.ref != 'refs/heads/{REF}' && "
                         "(github.event_name != 'workflow_dispatch' || inputs.wp11_lane == 'legacy')")
        previous_emulator = previous["jobs"]["emulator"].copy()
        previous_emulator.pop("if")
        self.assertEqual(legacy, previous_emulator)
        self.assertEqual(current["jobs"]["wp11-hosted"], previous["jobs"]["wp11-hosted"])
        self.assertEqual(set(current["on"]), set(previous["on"]))
        self.assertIn(REF, current["on"]["push"]["branches-ignore"])
        self.assertIn("device-candidate", current["on"]["workflow_dispatch"]["inputs"]["wp11_lane"]["options"])
        job = current["jobs"]["wp11-device-candidate"]
        for term in ("workflow_dispatch", "github.run_attempt == '1'", SOURCE, REF,
                     "WP11_DEVICE_ZERO_CHARGE_SHA", "WP11_DEVICE_ARTIFACT_APPROVAL_SHA"):
            self.assertIn(term, job["if"])
        self.assertEqual(job["runs-on"], "ubuntu-24.04")
        self.assertEqual(job["timeout-minutes"], "265")
        self.assertEqual(job["permissions"], {"contents": "read", "actions": "read"})
        self.assertEqual(job["concurrency"]["cancel-in-progress"], "false")
        secret_steps = [step["name"] for step in job["steps"]
                        if any("secrets." in item for item in step.get("env", {}).values())]
        self.assertEqual(secret_steps, ["Build one app and test pair with the permanent identity"])
        upload_steps = [s for s in job["steps"] if s.get("uses", "").startswith("actions/upload-artifact@")]
        self.assertEqual(len(upload_steps), 2)
        self.assertTrue(all(s["with"]["retention-days"] == "1" for s in upload_steps))
        self.assertTrue(any("success()" in s["if"] for s in upload_steps))

    def test_scripts_parse_and_product_checkout_is_separate_from_build(self):
        subprocess.run(["bash", "-n", str(LAUNCHER)], check=True)
        ast.parse(DRIVER.read_text())
        embedded = re.findall(r"python3 - <<'PY'\n(.*?)^PY$", LAUNCHER.read_text(), re.S | re.M)
        self.assertEqual(len(embedded), 3)
        for script in embedded:
            ast.parse(script)
        text = LAUNCHER.read_text()
        self.assertEqual(text.count(":app:assembleDebug :app:assembleDebugAndroidTest"), 1)
        self.assertIn('env GITHUB_SHA="$source_commit"', text)
        self.assertIn('git worktree add --detach "$state/build-source" "$source_commit"', text)
        self.assertIn('cd "$state/build-source"', text)
        self.assertIn('gradle --offline --no-daemon --dependency-verification strict', text)
        self.assertIn('verify_gradle_cache', text)

    def test_proposal_rejects_unauthorized_invocation_before_state_creation(self):
        with tempfile.TemporaryDirectory() as work:
            run = subprocess.run(["bash", str(LAUNCHER), "qualify"], capture_output=True, timeout=5,
                                 env={"PATH": os.environ["PATH"], "RUNNER_TEMP": work,
                                      "GITHUB_WORKSPACE": work, "GITHUB_REPOSITORY": "unauthorized/repo"})
            self.assertNotEqual(run.returncode, 0)
            self.assertEqual(list(Path(work).iterdir()), [])

    def test_full_reviewed_instrumentation_inventory_matches_actual_source(self):
        inventory = json.loads((ROOT / "docs/releases/0.4.6/stage-iv/wp11/preparation/ANDROID-INVENTORY.json")
                               .read_text())["compiled_and_discovered"]
        found = []
        for source in (ROOT / "app/src/androidTest/java/org/preferanslab").glob("*.java"):
            found.extend(f"org.preferanslab.{source.stem}#{method}" for method in
                         re.findall(r"@Test\s+public\s+void\s+(\w+)", source.read_text()))
        self.assertEqual(len(inventory), 52)
        self.assertEqual(collections.Counter(inventory), collections.Counter(found))
        self.assertEqual(len(set(found)), 52)

    def test_result_counts_require_verified_outcomes_and_keep_fault_distinct(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, state in (("ok", "passed"), ("expected-kill", "expected_process_termination"),
                                ("failed", "failed"), ("in-progress", "started")):
                out = root / "ui" / name
                out.mkdir(parents=True)
                (out / "status.json").write_text(json.dumps(
                    {"selected": name, "state": state, "completed": [name] if state == "passed" else []}))
            raw = root / "migration/instrumentation"
            raw.mkdir(parents=True)
            (raw / "reported-transport-success.stdout").write_text("OK (1 test)")
            (raw / "passed.verified.json").write_text(json.dumps({"method": "verified", "public_boundary": True}))
            (raw / "bad.verified.json").write_text(json.dumps({"method": "unverified", "public_boundary": False}))
            expected = {"ok", "expected-kill", "failed", "in-progress", "verified", "unverified", "undiscovered"}
            result = driver.summary(root, expected)
            self.assertEqual(result["executed_count"], 3)
            self.assertEqual(result["executed_methods_with_verified_outcome"]["expected-kill"],
                             ["expected_process_termination"])
            self.assertEqual(set(result["not_verified"]), expected - {"ok", "expected-kill", "verified"})
            self.assertEqual(result["failed_invocations"], ["ui/failed/status.json"])
            self.assertEqual(result["unexpected"], [])

    def test_app_product_frozen_in_proposal(self):
        changed = subprocess.check_output(["git", "diff", "--name-only", BASE, "--",
            "app", "src", "CMakeLists.txt", "vendor", "release/atomic", "tools"]).strip()
        self.assertEqual(changed, b"")


if __name__ == "__main__":
    unittest.main(verbosity=2)
