"""Offline reproductions for OTK H01/H02. Fixture signatures are not device evidence."""
import argparse
import base64
from contextlib import ExitStack
from copy import deepcopy
import os
from pathlib import Path

import sys
import tempfile
import time
import unittest
from unittest.mock import patch

from test_wp11_hosted import CANDIDATE, CONTROLLER, NOW, permit, runner_env
from wp11_posix_reference import Campaign, ChildTestStorage
from tools.release_engineering import hosted
from tools.release_engineering.artifact import CERTIFICATE, PREDECESSORS
from tools.release_engineering.common import Rejected, canonical, checked, file_sha, read_json, sha, write_json
from tools.release_engineering.contract import PIN
from tools.release_engineering.evidence import Trust
from tools.release_engineering.migration_contract import CORRUPTIONS, PHASES, verify_matrix
from tools.saved_session import OBSERVATION, RUNNER, SESSION, TEST_CLASS
from tools.wp11_045_upgrade import ARCHIVE, DELIVERED_045, SETTINGS, TRAINING

FIXTURE_VERSION = int(os.environ.get("WP11_REVIEW_FIXTURE_VERSION", "2"))
H = "d" * 64
INSTRUMENTATION = "e" * 64
APP = {"sha256": H, "application_id": "org.preferanslab", "version_name": "0.4.6", "version_code": 13,
       "certificate": CERTIFICATE}
SERIAL = "emulator-5554"


class SignedFixtures(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="wp11-otk-offline-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def trust(self, roles):
        keys = {}
        for key, role in roles.items():
            private = self.root / f"{key}.pem"
            checked(["openssl", "genpkey", "-algorithm", "Ed25519", "-out", str(private)])
            material = checked(["openssl", "pkey", "-in", str(private), "-pubout"]).decode()
            keys[key] = {"role": role, "public_key": material}
        return Trust({"version": 1, "contract_sha256": PIN, "test_sources": {}, "keys": keys})

    def sign(self, key, payload, path):
        body = {"version": 1, "key_id": key, "payload": payload}
        p = self.root / "payload.json"
        p.write_bytes(canonical(body))
        sig = checked(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", str(self.root / f"{key}.pem"), "-in", str(p)])
        write_json(path, {**body, "signature": base64.b64encode(sig).decode()})


def matrix_row(case, variant):
    before = {"phase": 2, "actor": 0, "bid": 1, "mode": 0, "tricks": [1, 0, 0],
              "raspas": False, "done": False, "unplayed": False}
    counts = {"bids": 1, "defence": 0, "played": 3, "selected": 0}
    if case == "MIG-01":
        before.update(phase=0, tricks=[0, 0, 0]); counts["played"] = 0
    elif case == "MIG-02":
        before.update(phase=1, tricks=[0, 0, 0]); counts.update(selected=1, played=0)
    elif case == "MIG-04":
        before["bid"] = 15
    elif case == "MIG-05":
        before["raspas"] = True
    elif case == "MIG-06":
        before.update(done=True, tricks=[5, 3, 2]); counts["played"] = 30
    fault = None
    if case == "MIG-08":
        fault = {"variant": variant, "confirmed": True, "rejected": True, "original_recovered": True}
    if case == "MIG-09":
        fault = {"confirmed": True, "rejected": True, "replacement_launch_did_not_pass": True}
    if case == "MIG-10":
        fault = {"confirmed": True, "terminated": True, "partial_write_recovered": True,
                 "statistics_repaired_once": True, "unfinished_public_boundary": True}
    paused = case == "MIG-07"
    deals = 2 if case == "MIG-06" else 1
    return {"predecessor": deepcopy(DELIVERED_045), "candidate_apk": deepcopy(APP), "instrumentation_sha256": INSTRUMENTATION,
            "installed": {"application_id": APP["application_id"], "version_code": 13, "version_name": "0.4.6",
                          "same_installation": True}, "phase": PHASES[case], "before_position": before,
            "after_position": deepcopy(before), "fixture_counts": counts, "public_boundary": True,
            "pause": {"before": paused, "after": paused, "auto_history_before": paused, "auto_history_after": paused,
                      "samples_before": 8, "samples_after": 8}, "before_sha256": H, "expected_sha256": H,
            "after_sha256": ("f" * 64 if case == "MIG-09" else H), "fault": fault,
            "settlement": None if case == "MIG-09" else {"deals": deals, "statistics": deals, "tricks": 10,
                                                        "unplayed": False, "exactly_once": True}}


def invocation_methods(case):
    methods = ["prepare045UpgradeData" if case == "MIG-06" else "preparePosition"]
    if case == "MIG-06":
        methods.append("verify045ArchiveAfterUpgrade")
    if case == "MIG-08":
        methods.append("rejectsDamagedPersistence")
    if case == "MIG-09":
        return methods + ["observeMissingSessionLaunch"]
    return methods + ["observeRestoredPosition", "continueAndSettle"] + ["observeRestoredPosition"] * (5 if case == "MIG-10" else 2)


class DeliveredSemantics(SignedFixtures):
    def setUp(self):
        super().setUp()
        self.policy = self.trust({"producer": "producer:android-migration"})
        self.evidence = self.root / "evidence"
        self.matrix = {"version": 1, "candidate": CANDIDATE, "cases": {
            case: [matrix_row(case, variant) for variant in CORRUPTIONS if case == "MIG-08"] or [matrix_row(case, None)]
            for case in PHASES}}

    def fixture(self, *, omit_retention=False):
        root = self.evidence
        write_json(root / "inputs.json", {"candidate": CANDIDATE, "predecessor": DELIVERED_045, "candidate_apk": APP,
                   "instrumentation_sha256": INSTRUMENTATION, "device_serial": SERIAL,
                   "snapshot": "synthetic-fixture", "environment": {}, "device": {}, "independent_attestation": False})
        write_json(root / "migration-matrix.json", self.matrix)
        index = invocation = 0
        for case, rows in self.matrix["cases"].items():
            for offset, row in enumerate(rows):
                index += 1
                stem = f"{case}-{CORRUPTIONS[offset]}" if case == "MIG-08" else case
                position = {key: deepcopy(value) for key, value in row.items() if key != "settlement"}
                if case == "MIG-10" and position["fault"] is not None:
                    position["fault"].pop("statistics_repaired_once", None)
                write_json(root / "position-observations" / f"{stem}.json", position)
                retained = {SESSION: H, SETTINGS: INSTRUMENTATION}
                archive = None
                if case == "MIG-06":
                    retained.update({ARCHIVE: H, TRAINING: H})
                    archive = {"publicBoundary": True, "predecessorArchiveReopened": True, "competitiveSnapshotUnchanged": True}
                if not (omit_retention and index == 1):
                    write_json(root / "retained-data" / f"{index:02}-{case}.json", {
                        "case": case, "before": retained, "after_replacement": dict(retained),
                        "after_restore": None if case == "MIG-09" else dict(retained), "archive_reopen": archive,
                        "same_uid_and_first_install_time": True})
                for method in invocation_methods(case):
                    invocation += 1
                    prefix = root / "instrumentation" / f"{invocation:03}-{case}-{method}"
                    write_json(prefix.with_suffix(".json"), {"argv": ["adb", "-s", SERIAL, "shell", "am", "instrument", "-w", "-r",
                               "-e", "class", f"{TEST_CLASS}#{method}", "-e", "migration_case", case, RUNNER],
                               "seconds": 0.1, "timed_out": False, "exit_status": 0})
                    fields = f"INSTRUMENTATION_STATUS: class={TEST_CLASS}\nINSTRUMENTATION_STATUS: test={method}\n"
                    prefix.with_suffix(".stdout").write_text(fields + "INSTRUMENTATION_STATUS_CODE: 1\n" + fields +
                                                             "INSTRUMENTATION_STATUS_CODE: 0\nINSTRUMENTATION_CODE: -1\n")
                    prefix.with_suffix(".stderr").write_bytes(b"")
        write_json(root / "local-observations.json", {"candidate": CANDIDATE, "cases": sorted(PHASES), "exit_status": 0,
                   "fixtures": index, "instrumentation_invocations": invocation, "independent_attestation": False})
        self.seal()

    def seal(self):
        names = ["inputs.json", "local-observations.json", "migration-matrix.json"]
        if FIXTURE_VERSION == 2:
            names.extend(p.relative_to(self.evidence).as_posix() for p in self.evidence.glob("*/*") if p.is_file())
        self.sign("producer", {"version": FIXTURE_VERSION, "candidate": CANDIDATE, "scope": "delivered-045",
                  "apk_sha256": H, "instrumentation_sha256": INSTRUMENTATION,
                  "files": {name: file_sha(self.evidence / name) for name in names}}, self.evidence / "attestation.json")

    def verify(self):
        return hosted.verify_delivered(self.evidence, CANDIDATE, APP, INSTRUMENTATION, self.policy)

    def reject_row(self, case, action, diagnostic):
        original = deepcopy(self.matrix)
        try:
            action(self.matrix["cases"][case][0])
            self.fixture()
            with self.assertRaisesRegex(Rejected, diagnostic):
                self.verify()
        finally:
            self.matrix = original

    def test_signed_positive_fixture_and_frozen_old_predecessors(self):
        self.fixture()
        self.verify()
        original = deepcopy(self.matrix)
        for case, rows in original["cases"].items():
            code = 11 if case == "MIG-07" else 10
            checksum, version = PREDECESSORS[code]
            for row in rows:
                row["predecessor"].update(sha256=checksum, version_name=version, version_code=code)
        self.assertEqual(verify_matrix(original, CANDIDATE, H), original)
        with self.assertRaisesRegex(Rejected, "signed predecessor"):
            verify_matrix(self.matrix, CANDIDATE, H)

    def test_authenticated_wrong_restored_position_is_rejected(self):
        self.reject_row("MIG-03", lambda row: row["after_position"].update(actor=1), "restored position changed")

    def test_authenticated_wrong_restored_hash_is_rejected(self):
        self.reject_row("MIG-01", lambda row: row.update(after_sha256="a" * 64), "restored position changed")

    def test_authenticated_wrong_phase_and_pause_are_rejected(self):
        def wrong_contract(row):
            row["before_position"]["bid"] = row["after_position"]["bid"] = 7

        for case, update, diagnostic in (("MIG-04", wrong_contract, "required phase"),
                ("MIG-07", lambda row: row["pause"].update(after=False), "automatic play did not remain paused"),
                ("MIG-02", lambda row: row["pause"].update(samples_after=16), "solver budget observations")):
            with self.subTest(case=case):
                self.reject_row(case, update, diagnostic)

    def test_authenticated_duplicate_settlement_is_rejected(self):
        self.reject_row("MIG-05", lambda row: row["settlement"].update(deals=2, statistics=2),
                        "exactly-once settlement changed")

    def test_authenticated_missing_and_rejected_fault_proofs_are_rejected(self):
        for case, update, diagnostic in (("MIG-08", lambda row: row["fault"].update(rejected=False), "fault or recovery"),
                ("MIG-09", lambda row: row.update(fault=None), "deletion did not block restoration"),
                ("MIG-10", lambda row: row["fault"].update(statistics_repaired_once=False), "fault or recovery")):
            with self.subTest(case=case):
                self.reject_row(case, update, diagnostic)

    def test_authenticated_missing_retention_observation_is_rejected(self):
        self.fixture(omit_retention=True)
        with self.assertRaises(Rejected):
            self.verify()

    def test_authenticated_replaced_inventory_or_archive_failure_is_rejected(self):
        for number, change in (("01-MIG-01.json", lambda row: row["after_restore"].update({SETTINGS: "a" * 64})),
                               ("06-MIG-06.json", lambda row: row["archive_reopen"].update(predecessorArchiveReopened=False))):
            with self.subTest(number=number):
                self.fixture()
                path = self.evidence / "retained-data" / number
                item = read_json(path)
                change(item)
                write_json(path, item)
                self.seal()
                with self.assertRaises(Rejected):
                    self.verify()

    def test_unbound_or_substituted_raw_observation_is_rejected(self):
        self.fixture()
        path = self.evidence / "position-observations" / "MIG-03.json"
        item = read_json(path)
        item["after_position"]["actor"] = 2
        write_json(path, item)
        with self.assertRaises(Rejected):
            self.verify()
        self.seal()
        with self.assertRaises(Rejected):
            self.verify()


class ReviewWatchdog(SignedFixtures):
    def test_late_but_running_signed_dispatch(self):
        trust = self.trust({"schedule": "scheduler", "watchdog": "watchdog", "witness": "watchdog-witness",
                            "provider_observation": "ci-observer"})
        context = {key: str(self.root / f"{key}.json") for key in ("permit", *trust.keys)}
        write_json(context["permit"], permit())
        identity = {"run_id": 77, "run_attempt": 1, "job_id": 88, "lane": "fault", "scope": "fault"}
        self.sign("provider_observation", {"version": 1, "identity": identity, "candidate": CANDIDATE,
                  "permit_sha256": file_sha(context["permit"]), "store": permit()["store"], "observed_at": NOW,
                  "shared_posix_tested": True, "registered_charge_usd": 0}, context["provider_observation"])
        schedule = {"version": 1, "execution": "offline", "candidate": CANDIDATE, "due": NOW - 9,
                    "dispatch_grace": 3, "heartbeat_grace": 120, "progress_grace": 120, "completion_grace": 120,
                    "watchdog_grace": 120, "observer_domain": "offline-one", "witness_domain": "offline-two"}
        self.sign("schedule", schedule, context["schedule"])
        witness = {"execution": "offline", "candidate": CANDIDATE, "domain": "offline-two", "observed_at": NOW,
                   "watchdog_at": NOW - 1}
        self.sign("witness", witness, context["witness"])
        observation = {"execution": "offline", "candidate": CANDIDATE, "domain": "offline-one", "at": NOW,
                       "dispatch_id": "77/1", "dispatched_at": NOW - 6, "process": "alive", "worker_exit": None,
                       "heartbeat": NOW - 1, "progress_at": NOW - 1, "completed_at": None, "completion": None}
        self.sign("watchdog", observation, context["watchdog"])
        hosted.verify_watchdog(trust, context, CANDIDATE, identity, permit(), NOW)
        self.sign("watchdog", {**observation, "dispatched_at": NOW - 5}, context["watchdog"])
        with self.assertRaisesRegex(Rejected, "dispatch.*deadline"):
            hosted.verify_watchdog(trust, context, CANDIDATE, identity, permit(), NOW)


class ChildIntegration(SignedFixtures):
    def setUp(self):
        super().setUp()
        self.begin = int(time.time())
        self.clock = self.begin
        self.ceiling = self.clock + 100
        self.state = self.root / "state"
        self.state.mkdir()
        self.context = {key: str(self.root / key) for key in ("trust", "permit", "authorization", "witness")}
        self.context["state"] = str(self.state)
        for key in ("trust", "witness"):
            write_json(self.context[key], {})
        self.permit = {**permit(), "expires": self.ceiling, "opens": self.clock - 1}
        write_json(self.context["permit"], self.permit)
        self.grant = {"version": 1, "candidate": CANDIDATE, "issued_by": "offline", "reference": "local fixture",
                      "expires_ns": (self.clock + 200) * 10**9, "limits": {
                      "remote_ci": {"attempts": 3, "seconds": 21600}}}
        write_json(self.context["authorization"], self.grant)
        self.first = Campaign(self.state, CANDIDATE, {"lane": "primary", "run_id": 70},
                                     file_sha(self.context["permit"]), self.grant)
        self.first.admit(lambda _: None)
        self.first.running()
        marker = self.root / "began"
        self.finished = self.root / "finished"
        self.proof = sha(b'{"fixture":"local evidence"}')
        src = self.root / "src"
        src.mkdir()
        self.repo = argparse.Namespace(path=src, candidate=lambda _: CANDIDATE, checkout=lambda _: None, git=lambda *args: b"fixture")
        self.first.complete(self.proof, lambda _: None)
        result = self.state / "results" / self.proof
        result.mkdir(parents=True)
        (result / "execution.json").write_bytes(b'{"fixture":"local evidence"}')
        write_json(result / "apk-pair.json", {"app": H})
        write_json(result / "migration-matrix.json", {})
        self.command = ["python3", "-c", (
            "import json,os,time; from pathlib import Path; "
            f"Path({str(marker)!r}).touch(); time.sleep(1.8); Path({str(self.finished)!r}).touch(); "
            "Path(os.environ['ATOMIC_REPORT_PATH']).write_text(json.dumps({'version': 1,'tests':"
            "{'control': {'status':'pass','details':['offline child work']}}}))")]
        self.marker = marker
        self.contract = argparse.Namespace(contract_sha256=PIN, verify_test_sources=lambda *args: None,
                       commands={"fault": self.command, "android-migration": []},
                       scopes={"fault": {"control"}, "android-migration": set()})

    def execute(self, lane, watchdog, verify):
        class TrustFixture:
            contract_sha256 = PIN
            test_sources = {}
            def verify(self, envelope, role):
                return envelope

        args = argparse.Namespace(context=self.root / "context", candidate=CANDIDATE["commit"], lane=lane,
                                  controller=CONTROLLER, trust_sha256=file_sha(self.context["trust"]))
        with ExitStack() as stack:
            patches = {"Repository": lambda _: self.repo, "provider_run": lambda *_: (88, self.ceiling),
                       "external_context": lambda *_: self.context, "check_campaign": lambda *_: None,
                       "open_campaign": lambda ctx, _src, candidate, _permit, grant, identity, _deadline, _trust, check:
                       ChildTestStorage(ctx, candidate, grant, identity, check), "verify_watchdog": watchdog,
                       "checked": lambda *_: (CONTROLLER + "\n").encode(), "Trust": lambda _: TrustFixture(),
                       "Contract": lambda *args, **kw: self.contract, "verify_primary": lambda *_, **__: None,
                       "verify_execution": verify}
            for key, value in patches.items():
                stack.enter_context(patch.object(hosted, key, value))
            stack.enter_context(patch.dict(os.environ, runner_env()))
            stack.enter_context(patch.object(time, "time", lambda: self.clock))
            stack.enter_context(patch("tools.release_engineering.migration_contract.verify_matrix", lambda *_: None))
            return hosted.execute(args)

    def test_healthy_reuse_succeeds_without_new_claim(self):
        self.assertEqual(self.execute("reuse", lambda *_: None, lambda *_: None), 0)
        self.assertEqual(self.first.load()["reuse"]["stage"], "reused")
        self.assertEqual(len(list((self.state / "claims").glob("*.json"))), 1)

    def test_reuse_expiration_during_verification_cannot_publish_success(self):
        def verify(*_):
            self.clock = self.ceiling
        with self.assertRaisesRegex(Rejected, "deadline"):
            self.execute("reuse", lambda *_: None, verify)
        self.assertNotEqual(self.first.load().get("reuse", {}).get("stage"), "reused")

    def test_fault_child_is_reaped_when_witness_disappears(self):
        def watch(*_):
            if self.marker.exists():
                Path(self.context["witness"]).unlink(missing_ok=True)
                raise Rejected("independent witness disappeared during fault work")
        with self.assertRaisesRegex(Rejected, "witness"):
            self.execute("fault", watch, lambda *_: None)
        self.assertTrue(self.marker.exists())
        self.assertFalse(self.finished.exists(), "fault child completed after witness loss")
        run = self.state / "runs/77-1/scope"
        process = read_json(run / "process.json")
        self.assertEqual(process["status"], "supervision-failed")
        self.assertEqual(read_json(run / "execution.json")["exit_status"], 125)
        with self.assertRaises(ProcessLookupError):
            os.kill(process["pid"], 0)
        self.assertEqual(self.first.load()["fault"]["stage"], "failed")
        self.assertTrue(all(record["operation"] == "remote_ci" for ledger in (self.state / "budgets").glob("*.json")
                            for record in read_json(ledger)["reservations"].values()))

    def test_claim_completion_is_blocked_if_evidence_validation_crosses_deadline(self):
        def verify(*_):
            self.clock = self.ceiling
        with self.assertRaisesRegex(Rejected, "deadline"):
            self.execute("fault", lambda *_: None, verify)
        self.assertTrue(self.finished.exists())
        self.assertNotEqual(self.first.load().get("fault", {}).get("stage"), "passed")
        self.assertTrue(all(c["scope"] != "fault" or c["status"] != "passed" for c in
                            (read_json(path) for path in (self.state / "claims").glob("*.json"))))

    def test_healthy_fault_child_publishes_the_claim(self):
        self.assertEqual(self.execute("fault", lambda *_: None, lambda *_: None), 0)
        self.assertTrue(self.finished.exists())
        self.assertEqual(self.first.load()["fault"]["stage"], "passed")


if __name__ == "__main__":
    unittest.main(verbosity=2)
