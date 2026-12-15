"""Offline Git transport integration and private-evidence contract controls."""
import argparse
import base64
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
import multiprocessing
import os
from pathlib import Path
import shutil
import tempfile
import time
import unittest
from unittest.mock import patch

from test_wp11_hosted import CANDIDATE, permit
from test_wp11_review import SignedFixtures
from tools.release_engineering import hosted, integrations
from tools.release_engineering.common import Rejected, canonical, checked, file_sha, sha, write_json
from tools.release_engineering.hosted_journal import GitJournal, HostedCampaign, JournalCampaign
from tools.release_engineering.private_evidence import PinnedService, PrivateEvidence, pack, unpack


REF = "refs/heads/wp11/" + CANDIDATE["commit"]
EXECUTION = sha(b"offline evidence")
MANIFEST = sha(b"private envelope fixture")
SERVER_BARRIER = """#!/usr/bin/env python3
from pathlib import Path
import sys
import time
barrier = Path('race')
rows = sys.stdin.read().splitlines()
if len(rows) != 1:
    raise SystemExit(2)
old, new, ref = rows[0].split()
(barrier / new).write_text(old + ' ' + ref)
deadline = time.monotonic() + 8
while len(list(barrier.iterdir())) < 2:
    if time.monotonic() >= deadline:
        raise SystemExit(3)
    time.sleep(.01)
"""


class OfflineService:
    def __init__(self, root, sign):
        self.root, self.sign = root, sign
        root.mkdir()
        self.objects, self.records = {}, {}
        self.mode = None

    def call(self, operation, /, **data):
        if operation == "put-once":
            path = Path(data.pop("path"))
            if self.mode == "quota":
                raise Rejected("fixture private quota exhausted")
            key = data["operation"]
            file_id = "fixture_id_" + key[:10]
            if key in self.objects:
                if self.objects[key] != data:
                    raise Rejected("immutable private operation conflicts")
            else:
                shutil.copyfile(path, self.root / file_id)
                self.objects[key] = data
            return {"file_id": file_id}
        if operation == "attest":
            return self.sign("evidence", data["manifest"])
        if operation == "get":
            source = self.root / data["file_id"]
            path = Path(data["path"])
            if not source.is_file() or self.mode == "missing":
                raise Rejected("fixture private object missing")
            if self.mode == "unreadable":
                raise Rejected("fixture private object unreadable")
            shutil.copyfile(source, path)
            if self.mode == "truncated":
                path.write_bytes(path.read_bytes()[:-1])
            if self.mode == "substituted_bytes":
                path.write_bytes(b"Z" * data["byte_size"])
            return {**{key: data[key] for key in ("byte_size", "sha256")},
                    "file_id": "other_id" if self.mode == "substituted_id" else data["file_id"]}
        if operation == "index":
            key = data["key"]
            self.records.setdefault(key, deepcopy(data["envelope"]))
            return {"indexed": key}
        if operation == "resolve":
            key = data["key"]
            if key not in self.records:
                raise Rejected("fixture private locator missing")
            envelope = self.records[key]
            return {"unexpected": True} if self.mode == "substituted_locator" else deepcopy(envelope)
        raise AssertionError(operation)


class ExistingServices(SignedFixtures):
    def setUp(self):
        super().setUp()
        self.origin = self.root / "remote.git"
        checked(["git", "init", "--bare", str(self.origin)])
        self.policy = self.trust({"observer": "ci-observer", "writer": "hosted-journal-writer",
                                  "evidence": "hosted-evidence-writer", "authorizer": "authorizer"})
        self.now = int(time.time())
        self.permit = {**permit(), "opens": self.now - 100, "expires": self.now + 22_000}
        self.grant = {"version": 1, "candidate": CANDIDATE, "issued_by": "offline",
                      "reference": "local Git integration fixture", "expires_ns": (self.now + 23_000) * 10**9,
                      "limits": {"remote_ci": {"attempts": 3, "seconds": 21600},
                                 "local_verify": {"attempts": 1, "seconds": 240},
                                 "device_verify": {"attempts": 1, "seconds": 5400},
                                 "signing": {"attempts": 1, "seconds": 2400}}}
        self.number = 0
        self.anchor = None

    def signed(self, key, payload):
        body = {"version": 1, "key_id": key, "payload": payload}
        with tempfile.TemporaryDirectory(dir=self.root) as work:
            data = Path(work) / "message"
            data.write_bytes(canonical(body))
            sig = checked(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", str(self.root / f"{key}.pem"),
                           "-in", str(data)])
        return {**body, "signature": base64.b64encode(sig).decode()}

    def client(self, lane="primary", run=100, job=None, deadline=None):
        self.number += 1
        git = GitJournal(self.root / f"client-{self.number}.git", self.origin, REF)
        identity = {"run_id": run, "run_attempt": 1, "job_id": job or run * 2, "lane": lane,
                    "scope": "fault" if lane == "fault" else "android-migration"}
        if deadline is None:
            deadline = self.now + (19_500 if lane == "primary" else 500)
        campaign = JournalCampaign(git, CANDIDATE, self.permit, getattr(self, "permit_sha", sha(canonical(self.permit))), self.grant, identity,
                                   deadline, self.policy, lambda event: self.signed("writer", event), lambda: None)
        campaign.guard = lambda: self.observation(campaign)
        return campaign

    def observation(self, client, **changes):
        return self.signed("observer", {"version": 2, "binding": client.binding, "identity": client.info,
                         "store": client.permit["store"], "deadline": client.deadline, "observed_at": int(time.time()),
                         "journal_head": self.anchor, "journal_verified": True, "private_readback_verified": True,
                         "registered_charge_usd": 0, **changes})

    def completed(self, primary):
        primary.transaction(primary.read(None), "admit")
        for name in ("supply", "device", "sign"):
            primary.transaction(primary.read(None), name)
        return primary.transaction(primary.read(None), "complete", evidence=EXECUTION, manifest=MANIFEST)

    def receipt(self, primary, **changes):
        row = primary.read(None).lanes["primary"]
        return self.signed("observer", {"version": 1, "binding": primary.binding, "identity": primary.info,
                           "completion": row["commit"], "manifest_sha256": row["manifest"],
                           "execution_sha256": row["evidence"], "concluded_at": int(time.time()),
                           "observed_at": int(time.time()), "conclusion": "success", **changes})

    def barrier(self):
        work = self.origin / "race"
        work.mkdir()
        hook = self.origin / "hooks/pre-receive"
        hook.write_text(SERVER_BARRIER)
        hook.chmod(0o700)

        def disable():
            hook.unlink(missing_ok=True)
            shutil.rmtree(work)
        return work, disable

    def race(self, call_a, call_b, expected_old):
        work, disable = self.barrier()
        try:
            with ThreadPoolExecutor(max_workers=2) as pool:
                futures = (pool.submit(call_a), pool.submit(call_b))
                outcomes = []
                for future in futures:
                    try:
                        outcomes.append(future.result(timeout=25))
                    except Rejected as exc:
                        outcomes.append(str(exc))
            self.assertEqual(len(list(work.iterdir())), 2, outcomes)
            self.assertEqual({f.read_text() for f in work.iterdir()}, {f"{expected_old} {REF}"})
            self.assertEqual(sum(isinstance(x, dict) for x in outcomes), 1, outcomes)
            self.assertTrue(any(isinstance(x, str) and "not confirmed" in x for x in outcomes), outcomes)
            print("server barrier admitted two Git clients; one exact compare-and-swap committed", flush=True)
            return outcomes
        finally:
            disable()

    def test_two_client_ref_creation_has_one_atomic_claim_and_charge(self):
        one, two = self.client(), self.client(run=101)
        self.race(lambda: one.transaction(one.read(None), "admit"),
                  lambda: two.transaction(two.read(None), "admit"), "0" * 40)
        ledger = self.client().read(None)
        self.assertEqual(len(ledger.lanes), 1)
        self.assertEqual([r["seconds"] for r in ledger.reservations.values()], [20400])

    def test_identical_operation_cannot_be_acknowledged_by_both_clients(self):
        one, two = self.client(), self.client()
        self.assertEqual(one.operation_id(one.info, "admit"), two.operation_id(two.info, "admit"))
        self.race(lambda: one.transaction(one.read(None), "admit"),
                  lambda: two.transaction(two.read(None), "admit"), "0" * 40)
        self.assertEqual(len(self.client().read(None).commits), 1)

    def test_two_client_update_races_without_replacing_the_parent(self):
        one, two = self.client(), self.client()
        one.transaction(one.read(None), "admit")
        head = one.read(None).head
        self.race(lambda: one.transaction(one.read(head), "supply"),
                  lambda: two.transaction(two.read(head), "supply"), head)
        ledger = self.client().read(head)
        self.assertEqual(len(ledger.reservations), 2)
        self.assertTrue(ledger.lanes["primary"]["supplied"])

    def test_no_reexecution_after_crash_before_or_after_the_ref_update(self):
        one = self.client()
        original_publish = one.backend.publish
        for phase in ("before-update", "after-update"):
            def interruption(old, new, deadline):
                if phase == "after-update":
                    original_publish(old, new, deadline)
                os._exit(63)
            one.backend.publish = interruption
            child = multiprocessing.get_context("fork").Process(target=lambda: one.transaction(one.read(None), "admit"))
            child.start()
            child.join(timeout=20)
            if child.is_alive():
                child.kill()
                child.join()
                self.fail("disposable interrupted writer did not terminate")
            self.assertEqual(child.exitcode, 63)
            ledger = self.client().read(None)
            self.assertEqual(len(ledger.reservations), int(phase == "after-update"))
            print(f"worker exited 63 {phase}; authoritative ref read from a fresh client", flush=True)
        next_client = self.client()
        with self.assertRaisesRegex(Rejected, "already committed"):
            next_client.transaction(next_client.read(None), "admit")
        self.assertEqual(len(next_client.read(None).reservations), 1)

    def test_lost_ack_recovers_exact_committed_sign_reservation_without_retry(self):
        one = self.client()
        for operation in ("admit", "supply", "device"):
            one.transaction(one.read(None), operation)
        publish = one.backend.publish
        invoked = []

        def acknowledge_lost(*args):
            invoked.append(args[1])
            publish(*args)
            raise Rejected("fixture discarded successful server reply")
        with patch.object(one.backend, "publish", acknowledge_lost):
            record = one.transaction(one.read(None), "sign")
        self.assertEqual(record["operation"], "signing")
        self.assertEqual(len(invoked), 1)
        self.assertEqual(one.read(None).commits[record["request"]], invoked[0])
        separate = self.client()
        with self.assertRaisesRegex(Rejected, "already committed"):
            separate.transaction(separate.read(None), "sign")
        self.assertEqual(sum(r["operation"] == "signing" for r in separate.read(None).reservations.values()), 1)

    def test_unconfirmed_readback_cannot_report_success_or_replace_reservation(self):
        client = self.client()
        publish, history = client.backend.publish, client.backend.history
        unavailable = False

        def lose_ack(*args):
            nonlocal unavailable
            publish(*args)
            unavailable = True
            raise Rejected("fixture journal acknowledgment lost")

        def connection():
            if unavailable:
                raise Rejected("fixture remote unavailable")
            return history()
        with patch.multiple(client.backend, publish=lose_ack, history=connection):
            with self.assertRaisesRegex(Rejected, "acknowledgment unresolved"):
                client.transaction(client.read(None), "admit")
        self.assertEqual(len(self.client().read(None).reservations), 1)

    def test_stale_head_does_not_reserve_another_lane_or_signing_budget(self):
        one, two = self.client(), self.client()
        stale = two.read(None)
        one.transaction(one.read(None), "admit")
        head = one.read(None).head
        with self.assertRaisesRegex(Rejected, "moved"):
            two.transaction(stale, "admit")
        self.assertEqual(two.read(head).head, head)
        self.assertEqual(len(two.read(head).reservations), 1)

    def test_rollback_and_deleted_ref_are_detected_by_fresh_and_returning_clients(self):
        one = self.client()
        one.transaction(one.read(None), "admit")
        parent = one.read(None).head
        one.transaction(one.read(parent), "supply")
        witness = one.read(parent).head
        checked(["git", "-C", str(self.origin), "update-ref", REF, parent, witness])
        with self.assertRaisesRegex(Rejected, "rollback"):
            self.client().read(witness)
        with self.assertRaisesRegex(Rejected, "rollback"):
            one.read(None)
        checked(["git", "-C", str(self.origin), "update-ref", "-d", REF, parent])
        with self.assertRaisesRegex(Rejected, "rollback"):
            self.client().read(witness)

    def test_malformed_signed_history_and_budget_substitution_are_detected(self):
        one = self.client()
        one.transaction(one.read(None), "admit")
        original, _, envelope = one.backend.history()[0]
        for changes, message in (({"budget": {**envelope["payload"]["budget"], "seconds": 1}}, "budget"),
                                 ({"old": original}, "parent"),
                                 ({"at": self.now + 30_000}, "clock"), ({"version": 2}, "campaign")):
            with self.subTest(changes=changes):
                bad = self.signed("writer", {**envelope["payload"], **changes})
                # Seed the disposable remote with the forged event outside the transaction API.
                modified = one.backend.prepare(None, bad)
                checked(["git", "-C", str(self.origin), "fetch", "--no-tags", str(one.backend.directory), modified])
                checked(["git", "-C", str(self.origin), "update-ref", REF, modified, original])
                with self.assertRaisesRegex(Rejected, message):
                    self.client().read(None)
                checked(["git", "-C", str(self.origin), "update-ref", REF, original, modified])

    def test_forked_and_unavailable_repository_fail_closed(self):
        one = self.client()
        one.transaction(one.read(None), "admit")
        witness = one.read(None).head
        remote = self.origin.with_name("temporarily-unavailable.git")
        self.origin.rename(remote)
        try:
            with self.assertRaisesRegex(Rejected, "ls-remote"):
                one.read(witness)
        finally:
            remote.rename(self.origin)
        self.assertEqual(one.read(witness).head, witness)
        _, _, envelope = one.backend.history()[0]
        fork = self.signed("writer", {**envelope["payload"], "nonce": "d" * 32})
        other = one.backend.prepare(None, fork)
        checked(["git", "-C", str(self.origin), "fetch", "--no-tags", str(one.backend.directory), other])
        checked(["git", "-C", str(self.origin), "update-ref", REF, other, witness])
        with self.assertRaisesRegex(Rejected, "fork"):
            self.client().read(witness)

    def test_expired_and_unauthenticated_observations_cannot_change_a_ref(self):
        one = self.client()
        for changes in ({"observed_at": self.now - 121}, {"journal_head": "e" * 40},
                        {"deadline": one.deadline + 1}, {"registered_charge_usd": 1},
                        {"private_readback_verified": False}):
            with self.subTest(changes=changes):
                with patch.object(one, "guard", lambda: self.observation(one, **changes)):
                    with self.assertRaises(Rejected):
                        one.transaction(one.read(None), "admit")
                self.assertIsNone(one.read(None).head)
        bad = self.observation(one)
        bad["signature"] = base64.b64encode(b"0" * 64).decode()
        with patch.object(one, "guard", lambda: bad), self.assertRaisesRegex(Rejected, "signature"):
            one.transaction(one.read(None), "admit")
        one.transaction(one.read(None), "admit")
        self.assertIsNotNone(one.read(None).head)

    def test_deadline_before_publish_consumes_no_claim(self):
        one = self.client(deadline=self.now + 60)
        sign = one.sign
        def expire(event):
            signed = sign(event)
            one.deadline = self.now
            return signed
        with patch.object(one, "sign", expire), self.assertRaisesRegex(Rejected, "deadline"):
            one.transaction(one.read(None), "admit")
        self.assertIsNone(self.client().read(None).head)

    def test_deadline_after_server_commit_retains_budget_without_success(self):
        one = self.client(deadline=self.now + 60)
        publish = one.backend.publish

        def late_response(*args):
            publish(*args)
            one.deadline = self.now

        with patch.object(one.backend, "publish", late_response), self.assertRaisesRegex(Rejected, "retained.*deadline"):
            one.transaction(one.read(None), "admit")
        self.assertEqual(len(one.read(None).reservations), 1)

    def test_failed_run_and_insufficient_operation_budget_do_not_reopen_lane(self):
        self.grant["limits"]["remote_ci"]["seconds"] = 20399
        denied = self.client()
        with self.assertRaisesRegex(Rejected, "invalid allocation"):
            denied.transaction(denied.read(None), "admit")
        self.assertIsNone(denied.read(None).head)
        self.grant["limits"]["remote_ci"]["seconds"] = 21600
        first = self.client()
        first.transaction(first.read(None), "admit")
        first.transaction(first.read(None), "fail")
        retry = self.client(run=101)
        with self.assertRaisesRegex(Rejected, "duplicate"):
            retry.transaction(retry.read(None), "admit")
        self.assertEqual(retry.read(None).lanes["primary"]["stage"], "failed")

    def test_reuse_cannot_race_an_incomplete_or_late_primary(self):
        one = self.client()
        for action in ("admit", "supply", "device", "sign"):
            one.transaction(one.read(None), action)
        reuse = self.client("reuse", run=101)
        with self.assertRaisesRegex(Rejected, "committed primary"):
            reuse.transaction(reuse.read(None), "reuse", evidence=EXECUTION, manifest=MANIFEST)
        one.transaction(one.read(None), "complete", evidence=EXECUTION, manifest=MANIFEST)
        for changes in ({"conclusion": "timed_out"}, {"concluded_at": one.deadline}, {"completion": "d" * 40},
                        {"manifest_sha256": "d" * 64}):
            with self.subTest(changes=changes):
                with self.assertRaisesRegex(Rejected, "independent provider success"):
                    reuse.transaction(reuse.read(None), "reuse", evidence=EXECUTION, manifest=MANIFEST,
                                      receipt=self.receipt(one, **changes))
        valid = self.receipt(one)
        reuse.transaction(reuse.read(None), "reuse", evidence=EXECUTION, manifest=MANIFEST, receipt=valid)
        self.assertEqual(reuse.read(None).lanes["reuse"]["stage"], "reused")

    def test_independent_reuse_and_fault_lanes_cannot_lose_each_others_reservation(self):
        one = self.client()
        head = self.completed(one)
        receipt = self.receipt(one)
        fault, reuse = self.client("fault", run=101), self.client("reuse", run=102)
        self.race(lambda: fault.transaction(fault.read(head), "admit", receipt=receipt),
                  lambda: reuse.transaction(reuse.read(head), "reuse", evidence=EXECUTION, manifest=MANIFEST,
                                            receipt=receipt), head)
        ledger = self.client().read(head)
        self.assertEqual(len(ledger.lanes), 2)
        self.assertEqual(sum(r["seconds"] for r in ledger.reservations.values() if r["operation"] == "remote_ci"),
                         21000)

    def test_reuse_is_denied_while_completion_is_waiting_at_the_server(self):
        one = self.client()
        for action in ("admit", "supply", "device", "sign"):
            one.transaction(one.read(None), action)
        reuse = self.client("reuse", run=101)
        hook = self.origin / "hooks/pre-receive"
        hook.write_text("#!/bin/sh\ncat >/dev/null\ntouch preparing\n"
                        "for _ in $(seq 1 100); do test -e proceed && exit 0; sleep .05; done\nexit 3\n")
        hook.chmod(0o700)
        try:
            with ThreadPoolExecutor(max_workers=1) as pool:
                future = pool.submit(lambda: one.transaction(one.read(None), "complete",
                                                             evidence=EXECUTION, manifest=MANIFEST))
                wait = time.monotonic() + 4
                while not (self.origin / "preparing").exists() and time.monotonic() < wait:
                    time.sleep(.02)
                try:
                    self.assertTrue((self.origin / "preparing").exists())
                    self.assertEqual(reuse.read(None).lanes["primary"]["stage"], "executing")
                    with self.assertRaisesRegex(Rejected, "committed primary"):
                        reuse.transaction(reuse.read(None), "reuse", evidence=EXECUTION, manifest=MANIFEST)
                finally:
                    (self.origin / "proceed").touch()
                self.assertTrue(future.result(timeout=10))
        finally:
            hook.unlink()
        reuse.transaction(reuse.read(None), "reuse", evidence=EXECUTION, manifest=MANIFEST, receipt=self.receipt(one))
        self.assertEqual(reuse.read(None).lanes["reuse"]["stage"], "reused")

    def test_changed_journal_authenticator_and_helper_cannot_be_used(self):
        credential = self.root / "fixture-askpass"
        credential.write_text("#!/bin/sh\nexit 1\n")
        credential.chmod(0o700)
        identity = file_sha(credential)
        git = GitJournal(self.root / "asked.git", self.origin, REF, credential, identity)
        self.assertEqual(git.history(), [])
        self.assertIsNotNone(PinnedService(credential, identity, self.now + 40, lambda: None))
        credential.write_text("#!/bin/sh\nexit 2\n")
        with self.assertRaisesRegex(Rejected, "executable changed"):
            git.history()
        with self.assertRaisesRegex(Rejected, "executable differs"):
            PinnedService(credential, identity, self.now + 40, lambda: None).call("get", byte_size=1)

    def test_private_helper_real_child_is_terminated_if_supervision_is_lost(self):
        helper = self.root / "fixture-helper"
        pid_file = self.root / "fixture-helper-pid"
        helper.write_text("#!/usr/bin/env python3\nimport os, time\nfrom pathlib import Path\n"
                          f"Path({str(pid_file)!r}).write_text(str(os.getpid()))\ntime.sleep(120)\n")
        helper.chmod(0o700)
        def watch():
            if pid_file.exists():
                raise Rejected("fixture independent witness disappeared")
        broker = PinnedService(helper, file_sha(helper), self.now + 80, watch)
        with self.assertRaisesRegex(Rejected, "witness disappeared"):
            broker.call("get", byte_size=1)
        with self.assertRaises(ProcessLookupError):
            os.kill(int(pid_file.read_text()), 0)

    def test_independent_reader_requires_exact_journal_head_and_all_lanes(self):
        key = self.root / "read-credential"
        key.write_text("#!/bin/sh\nexit 1\n")
        key.chmod(0o700)
        workflow = b"fixture workflow"
        self.permit.update(version=2, workflow_sha256=sha(workflow),
                           journal={"url": "https://github.com/user4856vw/private-journal.git", "ref": REF},
                           service_sha256="a" * 64, askpass_sha256="b" * 64)
        permit_file = self.root / "permit.json"
        write_json(permit_file, self.signed("authorizer", self.permit))
        self.permit_sha = file_sha(permit_file)
        authorization = self.root / "grant.json"
        write_json(authorization, self.signed("authorizer", self.grant))
        primary = self.client()
        started = self.completed(primary)
        receipt = self.receipt(primary)
        reuse, fault = self.client("reuse", run=101), self.client("fault", run=102)
        reuse.transaction(reuse.read(started), "reuse", evidence=EXECUTION, manifest=MANIFEST, receipt=receipt)
        fault.transaction(fault.read(started), "admit", receipt=receipt)
        completed = fault.transaction(fault.read(started), "complete", evidence=sha(b"fault proof"), manifest=MANIFEST)
        witness = self.root / "head.json"
        independent = {"version": 1, "binding": primary.binding, "journal_head": completed,
                       "observed_at": int(time.time()), "read_credential_sha256": file_sha(key)}
        write_json(witness, self.signed("observer", independent))
        config = {"permit": permit_file, "authorization": authorization, "head_observation": witness,
                  "read_askpass": key}
        repository = argparse.Namespace(path=self.root / "sources", git=lambda *_: workflow)
        with patch("tools.release_engineering.hosted_journal.GitJournal",
                   lambda directory, _url, ref, askpass, pin: GitJournal(directory, self.origin, ref, askpass, pin)):
            claims = integrations.read_hosted_claims(repository, CANDIDATE, self.policy, config)
            self.assertEqual({run: value[0] for run, value in claims.items()}, {100: "primary", 101: "reuse", 102: "fault"})
            write_json(witness, self.signed("observer", {**independent, "journal_head": started}))
            with self.assertRaisesRegex(Rejected, "witnessed head"):
                integrations.read_hosted_claims(repository, CANDIDATE, self.policy, config)

    def private_fixture(self):
        primary = self.client()
        service = OfflineService(self.root / "private-store", self.signed)
        evidence = PrivateEvidence(service, self.policy, primary.binding, self.permit["store"], 1024**2)
        source = self.root / "completed-scope"
        source.mkdir()
        (source / "execution.json").write_bytes(b"offline evidence")
        (source / "raw.txt").write_text("test fixture bytes")
        return primary, service, evidence, source

    def verify_result(self, location, executed):
        self.assertEqual(file_sha(location / "execution.json"), executed)
        self.assertEqual((location / "raw.txt").read_text(), "test fixture bytes")

    def test_private_manifest_recovery_binds_exact_object_without_disclosing_id(self):
        primary, service, evidence, source = self.private_fixture()
        for operation in ("admit", "supply", "device", "sign"):
            primary.transaction(primary.read(None), operation)
        context = {"primary_receipt": self.root / "primary-receipt.json"}
        campaign = HostedCampaign(primary, evidence, self.root, context)
        campaign.complete(source, EXECUTION, self.verify_result)
        row = primary.read(None).lanes["primary"]
        self.assertEqual(len(service.objects), 1)
        self.assertEqual(len(service.records), 1)
        self.assertNotIn(b"fixture_id_", canonical(primary.backend.history()))
        write_json(context["primary_receipt"], self.receipt(primary))
        reuse = self.client("reuse", run=101)
        recovered = HostedCampaign(reuse, evidence, self.root, context)
        self.assertEqual(recovered.admit(self.verify_result)[0], "reused")
        self.assertEqual(row["manifest"], reuse.read(None).lanes["reuse"]["manifest"])
        self.assertEqual(len(service.objects), 1)
        with self.assertRaisesRegex(Rejected, "already reserved"):
            recovered.admit(self.verify_result)

    def test_lost_private_locator_and_swapped_or_unreadable_object_rejected(self):
        primary, service, evidence, source = self.private_fixture()
        key = evidence.store_result(source, primary.info, EXECUTION, self.root, self.verify_result)
        for fault in ("missing", "unreadable", "truncated", "substituted_id", "substituted_bytes", "substituted_locator"):
            with self.subTest(fault=fault):
                service.mode = fault
                with self.assertRaisesRegex(Rejected, "private"):
                    evidence.revalidate(key, primary.info, EXECUTION, self.root, self.verify_result)
        service.mode = None
        evidence.revalidate(key, primary.info, EXECUTION, self.root, self.verify_result)
        service.records.clear()
        with self.assertRaisesRegex(Rejected, "locator missing"):
            evidence.revalidate(key, primary.info, EXECUTION, self.root, self.verify_result)
        self.assertEqual(len(service.objects), 1)

    def test_quota_and_changed_bytes_fail_without_second_upload_or_completion(self):
        primary, service, evidence, source = self.private_fixture()
        evidence.limit = 512
        with self.assertRaisesRegex(Rejected, "byte budget"):
            evidence.store_result(source, primary.info, EXECUTION, self.root, self.verify_result)
        self.assertFalse(service.objects)
        evidence.limit = 1024**2
        service.mode = "quota"
        with self.assertRaisesRegex(Rejected, "quota"):
            evidence.store_result(source, primary.info, EXECUTION, self.root, self.verify_result)
        self.assertFalse(service.objects)
        service.mode = None
        key = evidence.store_result(source, primary.info, EXECUTION, self.root, self.verify_result)
        self.assertEqual(evidence.store_result(source, primary.info, EXECUTION, self.root, self.verify_result), key)
        (source / "raw.txt").write_text("changed during a future call")
        with self.assertRaisesRegex(Rejected, "conflicts"):
            evidence.store_result(source, primary.info, EXECUTION, self.root, self.verify_result)
        self.assertEqual(len(service.objects), 1)
        evidence.revalidate(key, primary.info, EXECUTION, self.root, self.verify_result)
        self.assertIsNone(primary.read(None).head)

    def test_symlink_is_not_packed_and_traversal_or_duplicate_members_are_rejected(self):
        import io
        import tarfile
        _, _, _, source = self.private_fixture()
        (source / "alias").symlink_to(source / "execution.json")
        target = self.root / "hostile.tar"
        with self.assertRaisesRegex(Rejected, "regular files"):
            pack(source, target, 1024**2)
        for i, names in enumerate((("../escape",), ("repeat", "repeat"))):
            with self.subTest(names=names):
                with tarfile.open(target, "w") as archive:
                    for name in names:
                        info = tarfile.TarInfo(name)
                        info.size = 1
                        archive.addfile(info, io.BytesIO(b"x"))
                with self.assertRaisesRegex(Rejected, "unsafe|repeated"):
                    unpack(target, self.root / f"readback-{i}", 1024**2)
        self.assertFalse((self.root / "escape").exists())

    def test_hosted_version_two_permit_requires_dedicated_store_and_zero_charge(self):
        source = self.client()
        workflow = sha(b"workflow")
        record = {**self.permit, "version": 2, "workflow_sha256": workflow,
                  "journal": {"url": "https://github.com/user4856vw/private-journal.git", "ref": REF},
                  "service_sha256": "a" * 64, "askpass_sha256": "b" * 64}
        hosted.check_campaign(record, CANDIDATE, record["controller"], workflow, self.now)
        for changes in ({"journal": {**record["journal"], "url": "https://github.com/user4856vw/preferans-lab.git"}},
                        {"additional_charge_usd": 1}, {"max_attempts": 2}, {"max_builds": 2}):
            with self.subTest(changes=changes), self.assertRaises(Rejected):
                hosted.check_campaign({**record, **changes}, CANDIDATE, record["controller"], workflow, self.now)
        self.assertIsNone(source.read(None).head)


if __name__ == "__main__":
    unittest.main(verbosity=2)
