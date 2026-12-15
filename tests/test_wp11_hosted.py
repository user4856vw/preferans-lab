"""Offline controls for WP11 hosted admission. Fixture keys never attest real work."""
import argparse
import ast
import base64
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
from datetime import datetime, timezone
import os
from pathlib import Path
import re
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

import wp11_posix_reference as posix
from tools.release_engineering import hosted
from tools.release_engineering.checkpoint import authorized
from tools.release_engineering.cli import ci_run
from tools.release_engineering.common import Rejected, canonical, checked, file_sha, read_json, sha, write_json
from tools.release_engineering.contract import Contract, PIN
from tools.release_engineering.evidence import Trust
from tools.release_engineering.operations import trigger_block

ROOT = Path(__file__).resolve().parents[1]
BASE = "15cc64116c9c1c95a19215d6564fba6e062a5bd7"
CANDIDATE = {"repository": "github.com/user4856vw/preferans-lab#1477926718", "commit": "1" * 40, "tree": "2" * 40}
CONTROLLER = "3" * 40
WORKFLOW_SHA = "4" * 64
STORE = "5" * 64
NOW = 1_798_000_000
RUN = 77
JOB = 88


def runner_env():
    return {"GITHUB_ACTIONS": "true", "GITHUB_REPOSITORY": hosted.REPO, "GITHUB_REPOSITORY_ID": str(hosted.REPO_ID),
            "GITHUB_EVENT_NAME": "workflow_dispatch", "GITHUB_REF": "refs/heads/" + hosted.BRANCH,
            "GITHUB_SHA": CANDIDATE["commit"], "GITHUB_WORKFLOW_SHA": CANDIDATE["commit"],
            "GITHUB_WORKFLOW_REF": f"{hosted.REPO}/{hosted.WORKFLOW}@refs/heads/{hosted.BRANCH}",
            "GITHUB_ACTOR": hosted.OWNER, "GITHUB_TRIGGERING_ACTOR": hosted.OWNER, "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_JOB": "wp11-hosted", "GITHUB_RUN_ID": str(RUN), "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux", "RUNNER_ARCH": "X64", "ImageOS": "ubuntu24"}


def permit():
    return {"version": 1, "candidate": deepcopy(CANDIDATE), "controller": CONTROLLER, "workflow_sha256": WORKFLOW_SHA,
            "store": STORE, "opens": NOW - 10, "expires": NOW + hosted.TOTAL_SECONDS,
            "seconds": dict(hosted.SECONDS), "max_builds": 1, "max_attempts": 1, "additional_charge_usd": 0,
            "driver_sha256": "6" * 64, "scratch_bytes": 3 * 1024**3, "evidence_bytes": 2 * 1024**3}


def provider_fixtures():
    repository = {"id": hosted.REPO_ID, "private": False}
    run = {"id": RUN, "run_attempt": 1, "workflow_id": hosted.WORKFLOW_ID, "event": "workflow_dispatch",
           "head_branch": hosted.BRANCH, "head_sha": CANDIDATE["commit"], "path": hosted.WORKFLOW,
           "repository": repository, "head_repository": dict(repository), "actor": {"login": hosted.OWNER},
           "triggering_actor": {"login": hosted.OWNER}, "status": "in_progress", "conclusion": None}
    job = {"id": JOB, "run_id": RUN, "name": hosted.JOB_NAME, "head_sha": CANDIDATE["commit"],
           "labels": [hosted.RUNNER], "runner_group_name": "GitHub Actions", "runner_id": 9,
           "status": "in_progress", "conclusion": None,
           "started_at": datetime.fromtimestamp(NOW - 12, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}
    return run, job


def provider_fixture(run, job):
    def fetch(path):
        if path == f"actions/runs/{RUN}/attempts/1/jobs?per_page=100":
            return {"total_count": 1, "jobs": [job]}
        if path == f"actions/runs/{RUN}/attempts/1":
            return run
        raise AssertionError(f"unexpected provider path {path}")
    return fetch


class HostedFaults(unittest.TestCase):
    def setUp(self):
        td = tempfile.TemporaryDirectory(prefix="wp11-hosted-offline-")
        self.addCleanup(td.cleanup)
        self.root = Path(td.name)
        self.state = self.root / "state"
        self.state.mkdir()
        self.source = self.root / "source"
        self.source.mkdir()
        write_json(self.state / "store.json", {"version": 1, "store": STORE})
        self.grant = {"version": 1, "candidate": CANDIDATE, "issued_by": "offline fixture only", "reference": "test grant",
                      "expires_ns": time.time_ns() + 180 * 10**9, "limits": {
                          "remote_ci": {"attempts": 3, "seconds": hosted.TOTAL_SECONDS},
                          "signing": {"attempts": 1, "seconds": 2400}, "device_verify": {"attempts": 1, "seconds": 5400}}}

    def assert_no_claims(self):
        self.assertEqual(list(self.state.glob("claims/*.json")), [])
        self.assertEqual(list(self.state.glob("budgets/*.json")), [])

    def campaign(self, lane, run=RUN):
        return posix.Campaign(self.state, CANDIDATE, {"lane": lane, "run_id": run}, "a" * 64, self.grant)

    def test_runner_and_provider_invocation_has_positive_control(self):
        self.assertEqual(hosted.invocation(runner_env(), CANDIDATE), RUN)
        run, job = provider_fixtures()
        actual = hosted.provider_run(CANDIDATE, RUN, 600, NOW, provider_fixture(run, job))
        self.assertEqual(actual, (JOB, NOW + 588))
        self.assert_no_claims()

    def test_misclassified_runner_or_accidental_event_rejected(self):
        checks = {"RUNNER_ENVIRONMENT": "self-hosted", "RUNNER_ARCH": "ARM64", "ImageOS": "ubuntu22",
                  "GITHUB_EVENT_NAME": "push", "GITHUB_ACTOR": "other-user", "GITHUB_TRIGGERING_ACTOR": "other-user",
                  "GITHUB_WORKFLOW_SHA": CONTROLLER, "GITHUB_SHA": CONTROLLER, "GITHUB_RUN_ATTEMPT": "2",
                  "GITHUB_REPOSITORY_ID": "7", "GITHUB_JOB": "emulator", "GITHUB_RUN_ID": "0"}
        for key, value in checks.items():
            with self.subTest(key=key), self.assertRaises(Rejected):
                hosted.invocation({**runner_env(), key: value}, CANDIDATE)
        for event in ("issue_comment", "schedule", "pull_request", "workflow_call"):
            with self.subTest(event=event), self.assertRaisesRegex(Rejected, "GITHUB_EVENT_NAME"):
                hosted.invocation({**runner_env(), "GITHUB_EVENT_NAME": event}, CANDIDATE)
        self.assert_no_claims()

    def test_independent_provider_identity_disagrees_with_env(self):
        run, job = provider_fixtures()
        for bad in ({"id": RUN + 1}, {"run_attempt": 2}, {"workflow_id": 9}, {"head_sha": CONTROLLER},
                    {"head_repository": {"id": 12}}, {"repository": {"id": hosted.REPO_ID, "private": True}},
                    {"status": "completed"}, {"triggering_actor": {"login": "another"}}):
            with self.subTest(bad=bad), self.assertRaisesRegex(Rejected, "provider run"):
                hosted.provider_run(CANDIDATE, RUN, 600, NOW, provider_fixture({**run, **bad}, job))
        for bad in ({"name": "unrelated"}, {"labels": ["ubuntu-24.04-16cores"]}, {"labels": ["self-hosted", "ubuntu-24.04"]},
                    {"runner_group_name": "private"}, {"head_sha": CONTROLLER}, {"run_id": RUN + 1}, {"runner_id": None}):
            with self.subTest(bad=bad), self.assertRaisesRegex(Rejected, "provider job"):
                hosted.provider_run(CANDIDATE, RUN, 600, NOW, provider_fixture(run, {**job, **bad}))
        self.assert_no_claims()

    def test_grant_source_scope_time_and_cost_positive_and_negative(self):
        valid = permit()
        hosted.check_campaign(valid, CANDIDATE, CONTROLLER, WORKFLOW_SHA, NOW)
        self.assertEqual(hosted.TOTAL_SECONDS, 21600)
        for mutation in ({"candidate": {**CANDIDATE, "tree": "7" * 40}}, {"controller": "7" * 40},
                         {"workflow_sha256": "8" * 64}, {"opens": NOW + 1}, {"expires": NOW},
                         {"max_attempts": 2}, {"max_builds": 2}, {"additional_charge_usd": 1},
                         {"additional_charge_usd": False}, {"seconds": {**hosted.SECONDS, "reuse": 601}},
                         {"seconds": {**hosted.SECONDS, "extra": 1}}, {"scratch_bytes": 1}):
            with self.subTest(mutation=mutation), self.assertRaises(Rejected):
                hosted.check_campaign({**valid, **mutation}, CANDIDATE, CONTROLLER, WORKFLOW_SHA, NOW)
        self.assert_no_claims()

    def test_provider_deadline_and_command_deadline_reject_expired_attempts(self):
        run, job = provider_fixtures()
        with self.assertRaisesRegex(Rejected, "time budget"):
            hosted.provider_run(CANDIDATE, RUN, 600, NOW + 600, provider_fixture(run, job))
        with patch.object(hosted.time, "time", return_value=NOW):
            self.assertEqual(hosted.remaining(NOW + 900, 600), 600)
            with self.assertRaisesRegex(Rejected, "deadline exhausted"):
                hosted.remaining(NOW, 600)
        self.assert_no_claims()

    def test_missing_unmounted_and_substituted_state_rejected(self):
        with self.assertRaisesRegex(Rejected, "state mount required"):
            posix.verify_store(self.root / "missing", STORE, self.source, inspect_mount=lambda _: True)
        with self.assertRaisesRegex(Rejected, "approved shared POSIX mount"):
            posix.verify_store(self.state, STORE, self.source, inspect_mount=lambda _: False)
        with self.assertRaisesRegex(Rejected, "wrong durable store identity"):
            posix.verify_store(self.state, "9" * 64, self.source, inspect_mount=lambda _: True)
        (self.state / "store.json").unlink()
        with self.assertRaisesRegex(Rejected, "invalid or unavailable JSON"):
            posix.verify_store(self.state, STORE, self.source, inspect_mount=lambda _: True)
        self.assert_no_claims()

    def test_posix_probe_exercises_a_separate_process_and_atomic_writes(self):
        posix.verify_store(self.state, STORE, self.source, inspect_mount=lambda _: True)
        with patch.object(posix, "LOCK_PROBE", "raise SystemExit(1)"):
            with self.assertRaisesRegex(Rejected, "exited 1"):
                posix.verify_store(self.state, STORE, self.source, inspect_mount=lambda _: True)
        self.assertEqual(sorted(p.name for p in self.state.iterdir()), ["store.json"])
        self.assert_no_claims()

    def test_state_permission_error_fails_before_claiming(self):
        with patch.object(posix, "write_json", side_effect=PermissionError("fixture: state write denied")):
            with self.assertRaisesRegex(PermissionError, "state write denied"):
                posix.verify_store(self.state, STORE, self.source, inspect_mount=lambda _: True)
        self.assert_no_claims()

    def test_provider_and_independent_witness_require_fresh_signed_evidence(self):
        roles = {"schedule": "scheduler", "watchdog": "watchdog", "witness": "watchdog-witness",
                 "provider_observation": "ci-observer"}
        keys = {}
        for key, role in roles.items():
            private = self.root / f"{key}.pem"
            checked(["openssl", "genpkey", "-algorithm", "ED25519", "-out", str(private)])
            public = checked(["openssl", "pkey", "-in", str(private), "-pubout"]).decode()
            keys[key] = {"role": role, "public_key": public}
        trust = Trust({"version": 1, "contract_sha256": PIN, "keys": keys, "test_sources": {}})
        identity = {"run_id": RUN, "run_attempt": 1, "job_id": JOB, "lane": "primary", "scope": "android-migration"}
        context = {k: str(self.root / f"{k}.json") for k in [*roles, "permit"]}
        write_json(context["permit"], permit())
        observed = {"version": 1, "identity": identity, "candidate": CANDIDATE, "store": STORE,
                    "permit_sha256": file_sha(context["permit"]), "shared_posix_tested": True,
                    "observed_at": NOW, "registered_charge_usd": 0}
        schedule = {"version": 1, "execution": "fixture", "candidate": CANDIDATE, "due": NOW - 60,
                    "dispatch_grace": 120, "heartbeat_grace": 120, "progress_grace": 120, "completion_grace": 120,
                    "watchdog_grace": 120, "observer_domain": "observer host", "witness_domain": "witness host"}
        watch = {"execution": "fixture", "candidate": CANDIDATE, "domain": "observer host", "at": NOW,
                 "dispatch_id": f"{RUN}/1", "dispatched_at": NOW - 10, "process": "alive", "worker_exit": None,
                 "heartbeat": NOW - 1, "progress_at": NOW - 1, "completed_at": None, "completion": None}
        witness = {"execution": "fixture", "candidate": CANDIDATE, "domain": "witness host", "observed_at": NOW,
                   "watchdog_at": NOW - 1}

        def sign(role, data):
            stmt = {"version": 1, "key_id": role, "payload": data}
            message = self.root / "message.json"
            message.write_bytes(canonical(stmt))
            sig = checked(["openssl", "pkeyutl", "-sign", "-inkey", str(self.root / f"{role}.pem"), "-rawin",
                           "-in", str(message)])
            write_json(context[role], {**stmt, "signature": base64.b64encode(sig).decode()})

        for key, data in zip(roles, (schedule, watch, witness, observed)):
            sign(key, data)
        hosted.verify_watchdog(trust, context, CANDIDATE, identity, permit(), NOW)
        for update in ({"shared_posix_tested": False}, {"observed_at": NOW - 121}, {"registered_charge_usd": 1},
                       {"identity": {**identity, "run_attempt": 2}}):
            sign("provider_observation", {**observed, **update})
            with self.subTest(update=update), self.assertRaisesRegex(Rejected, "provider and storage observation"):
                hosted.verify_watchdog(trust, context, CANDIDATE, identity, permit(), NOW)
        sign("provider_observation", observed)
        for update, expected in (({"domain": "observer host"}, "separate failure domain"),
                                 ({"watchdog_at": NOW - 121}, "heartbeat missing")):
            sign("witness", {**witness, **update})
            with self.assertRaisesRegex(Rejected, expected):
                hosted.verify_watchdog(trust, context, CANDIDATE, identity, permit(), NOW)
        Path(context["witness"]).unlink()
        with self.assertRaisesRegex(Rejected, "invalid or unavailable JSON"):
            hosted.verify_watchdog(trust, context, CANDIDATE, identity, permit(), NOW)
        self.assert_no_claims()

    def verify_evidence(self, value):
        self.assertEqual(value, sha(b"checked scoped bytes"))

    def complete_primary(self):
        campaign = self.campaign("primary")
        self.assertEqual(campaign.admit(self.verify_evidence)[0], "acquired")
        campaign.running()
        campaign.complete(sha(b"checked scoped bytes"), self.verify_evidence)
        return campaign

    def test_same_scope_reuse_distinct_fault_and_repeated_lane(self):
        primary = self.complete_primary()
        reuse = self.campaign("reuse", RUN + 1)
        self.assertEqual(reuse.admit(self.verify_evidence)[0], "reused")
        self.assertEqual(reuse.load()["reuse"]["evidence"], primary.load()["primary"]["evidence"])
        with self.assertRaisesRegex(Rejected, "unadmitted"):
            reuse.running()
        fault = self.campaign("fault", RUN + 2)
        self.assertEqual(fault.admit(self.verify_evidence)[0], "acquired")
        fault.running()
        with self.assertRaisesRegex(Rejected, "stale, duplicate"):
            fault.running()
        with self.assertRaisesRegex(Rejected, "already reserved"):
            self.campaign("fault", RUN + 3).admit(self.verify_evidence)
        ledger, = self.state.glob("budgets/*.json")
        reservations = read_json(ledger)["reservations"].values()
        self.assertEqual(len(reservations), 3)
        self.assertEqual(sum(r["seconds"] for r in reservations), 21600)
        self.assertEqual({r["operation"] for r in reservations}, {"remote_ci"})
        self.assertEqual(len(list(self.state.glob("claims/*.json"))), 2)

    def test_reuse_cannot_create_or_replace_missing_success(self):
        primary = self.complete_primary()
        claim, = self.state.glob("claims/*.json")
        claim.unlink()
        with self.assertRaisesRegex(Rejected, "previously verified successful claim"):
            self.campaign("reuse", RUN + 1).admit(self.verify_evidence)
        self.assertFalse(claim.exists())
        self.assertEqual(set(primary.load()), {"primary"})

    def test_failed_or_concurrent_lane_never_reexecutes(self):
        barrier = threading.Barrier(2)

        def compete(run):
            contender = self.campaign("primary", run)
            barrier.wait(timeout=3)
            try:
                return contender.admit(self.verify_evidence)[0]
            except Rejected as exc:
                return str(exc)

        with ThreadPoolExecutor(max_workers=2) as pool:
            results = list(pool.map(compete, (RUN, RUN + 1)))
        self.assertEqual(results.count("acquired"), 1)
        rejected, = [r for r in results if r != "acquired"]
        self.assertRegex(rejected, "already reserved|operation already in progress")
        claim, = self.state.glob("claims/*.json")
        run = int(read_json(claim)["owner"].split("/")[0])
        worker = self.campaign("primary", run)
        worker.running()
        worker.transition("executing", "failed", None)
        with self.assertRaisesRegex(Rejected, "already reserved"):
            self.campaign("primary", RUN + 2).admit(self.verify_evidence)
        with self.assertRaisesRegex(Rejected, "completed primary"):
            self.campaign("fault", RUN + 3).admit(self.verify_evidence)
        ledger, = self.state.glob("budgets/*.json")
        self.assertEqual(len(read_json(ledger)["reservations"]), 1)

    def test_control_cannot_start_before_primary(self):
        for lane in ("reuse", "fault"):
            with self.subTest(lane=lane), self.assertRaisesRegex(Rejected, "completed primary"):
                self.campaign(lane).admit(self.verify_evidence)
        self.assert_no_claims()

    def test_budget_mismatch_denies_claim_and_preserves_no_signing(self):
        self.grant["limits"]["remote_ci"]["seconds"] = hosted.SECONDS["primary"] - 1
        with self.assertRaisesRegex(Rejected, "invalid allocation"):
            self.campaign("primary").admit(self.verify_evidence)
        self.assert_no_claims()
        with self.assertRaisesRegex(Rejected, "operation denied"):
            authorized(self.grant, "paid_execution", 1, {})

    def test_primary_driver_rejected_before_one_build_reservation_when_supply_fails(self):
        campaign = self.campaign("primary")
        campaign.admit(self.verify_evidence)
        campaign.running()
        driver_path = self.root / "fixture_driver.py"
        marker = self.root / "driver-ran"
        driver_path.write_text(f"from pathlib import Path\nPath({str(marker)!r}).touch()\n")
        approved = {**permit(), "driver_sha256": file_sha(driver_path)}
        args = argparse.Namespace(context=self.root / "fixture-context.json")
        work = self.state / "isolated"
        work.mkdir()
        with patch.object(hosted, "resource_preflight", side_effect=Rejected("offline supply verification failed")):
            with self.assertRaisesRegex(Rejected, "offline supply verification failed"):
                hosted.primary(args, {"driver": str(driver_path)}, campaign, approved, self.source, CANDIDATE,
                               None, None, work, NOW + 2400)
        self.assertFalse(marker.exists())
        self.assertFalse((work / "one-signed-pair.json").exists())
        ledger, = self.state.glob("budgets/*.json")
        self.assertEqual({e["operation"] for e in read_json(ledger)["reservations"].values()}, {"remote_ci"})

    def test_primary_driver_cannot_be_substituted(self):
        campaign = self.campaign("primary")
        driver = self.root / "substituted.py"
        driver.write_text("raise SystemExit('unexpected invocation')\n")
        with self.assertRaisesRegex(Rejected, "driver digest mismatch"):
            hosted.primary(None, {"driver": str(driver)}, campaign, permit(), self.source, CANDIDATE,
                           None, None, self.root, NOW + 2400)
        self.assert_no_claims()

    def test_real_bounded_driver_subprocess_preserves_timeout(self):
        driver = self.root / "slow.py"
        driver.write_text("import time\nprint('started disposable workload', flush=True)\ntime.sleep(30)\n")
        repository = argparse.Namespace(path=self.source)
        with patch.dict(os.environ, {"RUNNER_TEMP": str(self.root)}), self.assertRaisesRegex(Rejected, "exited 124"):
            hosted.run_driver(driver, repository, self.state, self.root / "context.json", int(time.time()) + 2,
                              lambda: None)
        self.assertIn("started disposable workload", (self.state / "driver.stdout.log").read_text())
        result = read_json(self.state / "driver.exit.json")
        self.assertEqual(result["exit_status"], 124)
        with self.assertRaises(ProcessLookupError):
            os.kill(result["pid"], 0)
        self.assert_no_claims()

    def test_driver_is_terminated_when_live_supervision_is_lost(self):
        driver = self.root / "slow.py"
        driver.write_text("import time\ntime.sleep(30)\n")
        execution = argparse.Namespace(path=self.source)

        def watch():
            end = time.monotonic() + 1
            while not (self.state / "driver.process.json").exists() and time.monotonic() < end:
                time.sleep(0.01)
            self.assertEqual(read_json(self.state / "driver.process.json")["state"], "running")
            raise Rejected("fixture witness disappeared during execution")

        with patch.dict(os.environ, {"RUNNER_TEMP": str(self.root)}):
            with self.assertRaisesRegex(Rejected, "fixture witness disappeared during execution"):
                hosted.run_driver(driver, execution, self.state, self.root / "context.json", int(time.time()) + 30, watch)
        result = read_json(self.state / "driver.exit.json")
        self.assertEqual((result["exit_status"], result["state"]), (125, "supervision-failed"))
        with self.assertRaises(ProcessLookupError):
            os.kill(result["pid"], 0)
        self.assert_no_claims()

    def test_self_hosted_guard_rejects_hosted_without_changing_original_path(self):
        args = argparse.Namespace(candidate=CANDIDATE["commit"], scope="fault", workspace=self.state,
                                  context="context.json", timeout=60, retry_of=None)
        # Stop just after the original runner guard. No real job or fixture claim is created.
        repo = argparse.Namespace(path=ROOT)
        with patch("tools.release_engineering.cli.repository_and_candidate", return_value=(repo, CANDIDATE)), \
             patch("tools.release_engineering.cli.read_json", return_value={"trust": "trust", "authorization": "grant"}), \
             patch("tools.release_engineering.cli.Trust"), \
             patch("tools.release_engineering.cli.authorized_release", return_value=self.grant), \
             patch("tools.release_engineering.cli.Claims", side_effect=Rejected("existing self-hosted claim path")):
            with patch.dict(os.environ, {**runner_env(), "RUNNER_ENVIRONMENT": "github-hosted"}):
                with self.assertRaisesRegex(Rejected, "hosted remote CI requires separate integration"):
                    ci_run(args)
            with patch.dict(os.environ, {**runner_env(), "RUNNER_ENVIRONMENT": "self-hosted"}):
                with self.assertRaisesRegex(Rejected, "existing self-hosted claim path"):
                    ci_run(args)
        self.assert_no_claims()


class WorkflowRouting(unittest.TestCase):
    def setUp(self):
        self.text = (ROOT / hosted.WORKFLOW).read_text()
        self.baseline = checked(["git", "show", f"{BASE}:{hosted.WORKFLOW}"], cwd=ROOT).decode()
        self.legacy, self.wp11 = self.text.split("\n  wp11-hosted:\n")

    def test_triggers_and_existing_workflow_are_preserved(self):
        trigger = lambda text: [l.strip() for l in trigger_block(text.encode()) if l.startswith(b"  ") and not l.startswith(b"   ")]
        self.assertEqual(trigger(self.text), trigger(self.baseline))
        self.assertEqual(trigger(self.text), [b"push:", b"workflow_dispatch:"])
        legacy_steps = self.legacy.split("    steps:\n", 1)[1]
        self.assertEqual(legacy_steps.rstrip(), self.baseline.split("    steps:\n", 1)[1].rstrip())
        old = checked(["git", "show", f"{BASE}:.github/workflows/atomic-verification.yml"], cwd=ROOT)
        self.assertEqual((ROOT / ".github/workflows/atomic-verification.yml").read_bytes(), old)
        self.assertEqual(len(Contract(ROOT / "release/atomic/contract-v1.json").scopes), 13)

    def test_caller_requires_explicit_owner_attested_first_attempt_and_no_fallthrough(self):
        # Evaluate the limited boolean routing expression over an offline provider-event matrix.
        m = re.search(r"(?m)^    if: >-\n(.*?)^    runs-on:", self.wp11, re.S | re.M)
        expression = " ".join(m[1].split()).replace("&&", "and").replace("||", "or")
        tree = ast.parse(expression, mode="eval")
        self.assertTrue(all(isinstance(n, (ast.Expression, ast.BoolOp, ast.And, ast.Or, ast.Compare, ast.Eq,
                                          ast.Attribute, ast.Name, ast.Load, ast.Constant)) for n in ast.walk(tree)))
        env = {"event_name": "workflow_dispatch", "repository": hosted.REPO, "repository_id": str(hosted.REPO_ID),
               "ref": "refs/heads/" + hosted.BRANCH, "actor": hosted.OWNER, "triggering_actor": hosted.OWNER,
               "run_attempt": "1", "sha": CANDIDATE["commit"]}

        def selected(github, lane, *, enabled="true", candidate=CANDIDATE["commit"], retry_run=""):
            return eval(compile(tree, "<literal workflow predicate>", "eval"), {"__builtins__": {}},
                        {"github": argparse.Namespace(**github), "vars": argparse.Namespace(WP11_HOSTED_ENABLED=enabled),
                         "inputs": argparse.Namespace(wp11_lane=lane, candidate=candidate, retry_run=retry_run)})

        for lane in ("primary", "reuse", "fault"):
            self.assertTrue(selected(env, lane))
        for event in ("push", "schedule", "issue_comment", "pull_request", "workflow_call"):
            self.assertFalse(selected({**env, "event_name": event}, "primary"))
        for key, value in (("actor", "other"), ("triggering_actor", "other"), ("run_attempt", "2"),
                           ("ref", "refs/heads/engineering/0.4.5-consolidated")):
            self.assertFalse(selected({**env, key: value}, "primary"))
        self.assertFalse(selected(env, "legacy"))
        self.assertFalse(selected(env, "unexpected"))
        self.assertFalse(selected(env, "primary", enabled=""))
        self.assertFalse(selected(env, "primary", candidate="0" * 40))
        self.assertFalse(selected(env, "primary", retry_run="42"))
        self.assertIn("if: github.event_name != 'workflow_dispatch' || inputs.wp11_lane == 'legacy'", self.legacy)
        self.assertNotRegex(self.wp11, r"secrets\.|upload-artifact|actions/cache|workflow_dispatch\(")
        self.assertIn("runs-on: ubuntu-24.04", self.wp11)
        self.assertIn("inputs.wp11_lane == 'primary' && 340 || 10", self.wp11)
        self.assertTrue(all(re.fullmatch(r"actions/checkout@[a-f0-9]{40}", ref)
                            for ref in re.findall(r"(?m)^      - uses: (.*)$", self.wp11)))


if __name__ == "__main__":
    unittest.main()
