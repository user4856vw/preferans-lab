"""Fault injections against temporary Git remotes, processes and a local HTTP server."""
import base64
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
import unittest

from tools.release_engineering.artifact import CERTIFICATE, verify_identity, verify_tested_apk
from tools.release_engineering.checkpoint import authorized, record_iteration, resume_progress
from tools.release_engineering.common import Rejected, Unavailable, canonical, checked, file_sha, read_json, sha, write_json
from tools.release_engineering.contract import Contract, PIN
from tools.release_engineering.controller import Controller, ReleaseInputs, STAGES, rehearsal_grant, stage_order
from tools.release_engineering.dependencies import Cache
from tools.release_engineering.evidence import Repository, Trust, run_test, verify_execution
from tools.release_engineering.operations import Claims, qualify, update_engineering_ref
from tools.release_engineering.supervision import evaluate, process_start, process_status
from tools.saved_session import SessionLost, restore_check


ROOT = Path(__file__).resolve().parents[1]
GRAPH = read_json(ROOT / "release/atomic/graph-v1.json")
BRANCH = "refs/heads/engineering/atomic-release-harness"


class Faults(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="preferans-release-fault-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "source"
        self.origin = self.root / "origin.git"
        self.source.mkdir()
        self.command("init", "--quiet")
        self.command("config", "user.name", "Release fault fixture")
        self.command("config", "user.email", "release-fixture@example.invalid")
        self.command("config", "commit.gpgsign", "false")
        checked(["git", "init", "--bare", "--quiet", str(self.origin)])
        self.command("remote", "add", "origin", str(self.origin))
        self.base = self.commit("tools/main.py", "print('baseline application')\n")
        self.repo = Repository(self.source, origin=str(self.origin), baseline=self.base, identity="local fixture")
        self.revision = self.commit("tools/main.py", "print('implemented application')\n")
        self.candidate = self.repo.candidate(self.revision)

    def command(self, *args):
        return checked(["git", *args], cwd=self.source)

    def commit(self, path, text):
        target = self.source / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text)
        self.command("add", "--", path)
        self.command("commit", "--quiet", "-m", "fault fixture [skip ci]")
        return self.command("rev-parse", "HEAD").decode().strip()

    def controller(self, name="run", *, graph=GRAPH):
        workspace = self.root / name
        grant = rehearsal_grant(self.candidate)
        ctrl = Controller(self.repo, self.candidate, graph, workspace, "rehearsal", grant, {"fixture": True})
        driver = ReleaseInputs(self.repo, self.candidate, workspace, grant)
        return ctrl, driver

    def no_remote_ref(self):
        result = self.command("ls-remote", "origin", "refs/heads/*")
        self.assertEqual(result, b"")

    def positive_execution(self, scope="fault"):
        command = ["python3", "-c",
                   "import json, os; print('real executed command'); "
                   "open(os.environ['ATOMIC_REPORT_PATH'],'w').write(json.dumps("
                   "{'version':1,'tests':{'probe':{'status':'pass','details':['real test subprocess']}}}))"]
        root = self.root / "actual-run"
        test = run_test(self.repo, self.candidate, scope, command, {"probe"}, root, 15)
        verify_execution(root, test, self.candidate, scope, command, {"probe"})
        return root, test, command

    def signed_fixture(self, payload):
        private = self.root / "ephemeral-evidence.pem"
        public = self.root / "public-evidence.pem"
        checked(["openssl", "genpkey", "-algorithm", "Ed25519", "-out", str(private)])
        checked(["openssl", "pkey", "-in", str(private), "-pubout", "-out", str(public)])
        trust = Trust({"version": 1, "contract_sha256": PIN, "test_sources": {}, "keys": {
            "fixture": {"role": "producer:fault", "public_key": public.read_text()}}})
        statement = {"version": 1, "key_id": "fixture", "payload": payload}
        data = self.root / "signed-message"
        data.write_bytes(canonical(statement))
        signature = checked(["openssl", "pkeyutl", "-sign", "-inkey", str(private), "-rawin", "-in", str(data)])
        private.unlink()
        return trust, {**statement, "signature": base64.b64encode(signature).decode()}

    def test_FI_01(self):
        root, record, command = self.positive_execution()
        trust, attestation = self.signed_fixture(record)
        self.assertEqual(trust.verify(attestation, "producer:fault"), record)
        invented = {"test_status": "PASS", "command": command, "source_sha": self.revision}
        with self.assertRaisesRegex(Rejected, "execution record"):
            verify_execution(root, invented, self.candidate, "fault", command, {"probe"})
        changed = deepcopy(attestation)
        changed["payload"]["exit_status"] = 0
        changed["payload"]["inventory"] = ["invented"]
        self.assertNotEqual(changed["payload"], record)
        with self.assertRaisesRegex(Rejected, "invalid evidence signature"):
            trust.verify(changed, "producer:fault")
        self.no_remote_ref()
        print("FI-01 real subprocess and valid signature passed; fabricated PASS and altered signed payload rejected")

    def test_FI_02(self):
        ctrl, driver = self.controller()
        nonexistent = "b" * 40
        self.assertNotEqual(subprocess.run(["git", "cat-file", "-e", nonexistent], cwd=self.source,
                                           capture_output=True).returncode, 0)
        with self.assertRaisesRegex(Rejected, "nonexistent claimed commit"):
            self.repo.candidate(nonexistent)
        self.assertFalse(ctrl.store.path.exists())
        self.assertFalse((driver.workspace / "handoff").exists())
        self.no_remote_ref()
        print("FI-02 Git cat-file failed for the claimed object; qualification rejected before side effects")

    def test_FI_03(self):
        ctrl, _ = self.controller()
        state = ctrl.store.initialize(self.candidate, "rehearsal", ctrl.grant, ctrl.execution_inputs)
        progress = state["no_progress"]
        self.assertFalse(record_iteration(progress, self.repo, self.revision, self.base, "implementation"))
        status_one = self.commit("release/status.md", "First report and a timestamp.\n")
        status_two = self.commit("release/status.md", "Second report and a new timestamp.\n")
        self.assertNotEqual(status_one, status_two)
        self.assertFalse(record_iteration(progress, self.repo, status_one, self.base, "report-one"))
        self.assertTrue(record_iteration(progress, self.repo, status_two, self.base, "report-two"))
        ctrl.store.fail(state, {"cause": "two iterations without substantive progress"})
        recovered = ctrl.store.load()
        self.assertEqual((recovered["stage"], recovered["no_progress"]["count"]), ("failure", 2))
        with self.assertRaisesRegex(Rejected, "materially different"):
            resume_progress(recovered["no_progress"], self.repo, status_two)
        substantive = self.commit("tools/main.py", "print('different corrective approach')\n")
        self.assertEqual(resume_progress(recovered["no_progress"], self.repo, substantive)["count"], 0)
        self.no_remote_ref()
        print("FI-03 two distinct status commits preserved one fingerprint; persisted failure and validated remediation")

    def test_FI_04(self):
        graph = deepcopy(GRAPH)
        graph["qualification"] = ["delivery"]
        self.assertEqual(graph["qualification"], ["delivery"])
        with self.assertRaisesRegex(Rejected, "circular stage"):
            self.controller(graph=graph)
        self.assertFalse((self.root / "run").exists())
        self.assertEqual(stage_order(GRAPH), STAGES)
        self.no_remote_ref()
        print("FI-04 injected delivery-to-qualification circuit rejected before workspace or ref changes")

    def test_FI_05(self):
        root, record, command = self.positive_execution()
        previous = self.repo.candidate(self.base)
        self.assertNotEqual(previous["tree"], self.candidate["tree"])
        with self.assertRaisesRegex(Rejected, "stale or unrelated"):
            verify_execution(root, record, previous, "fault", command, {"probe"})
        with self.assertRaisesRegex(Rejected, "inventory mismatch"):
            verify_execution(root, record, self.candidate, "fault", command, {"probe", "required"})
        (root / "stdout.log").write_text("substituted output")
        with self.assertRaisesRegex(Rejected, "substituted artifact"):
            verify_execution(root, record, self.candidate, "fault", command, {"probe"})
        self.no_remote_ref()
        print("FI-05 genuine but stale execution and edited result log rejected")

    def test_FI_06(self):
        ctrl, driver = self.controller()
        payload = self.root / "source-fixture.apk"
        payload.write_bytes(b"fixture APK original bytes")
        fixture = {"sha256": file_sha(payload)}
        verify_tested_apk(fixture, [file_sha(payload)])
        payload.write_bytes(b"fixture APK replaced bytes")
        self.assertNotEqual(file_sha(payload), fixture["sha256"])
        with self.assertRaisesRegex(Rejected, "authorized delivery artifact"):
            driver.deliver(payload, "fixture.apk", fixture["sha256"])
        self.assertFalse((driver.workspace / "handoff").exists())
        original = driver.execute

        def execute(stage, state):
            if stage == "artifact":
                verify_tested_apk(fixture, [file_sha(payload)])
            return original(stage, state)

        driver.execute = execute
        state = ctrl.run(driver)
        self.assertEqual(state["stage"], "failure")
        self.assertIn("differs from delivery bytes", state["diagnostics"][-1]["error"])
        self.assertFalse((driver.workspace / "handoff").exists())
        self.no_remote_ref()
        print("FI-06 unit fixture bytes really changed; artifact stage blocked handoff")

    def test_FI_07(self):
        ctrl, driver = self.controller()
        valid_metadata = {"certificate": CERTIFICATE, "application_id": "org.preferanslab", "version_code": 11}
        self.assertEqual(verify_identity(valid_metadata, valid_metadata), valid_metadata)
        wrong = {**valid_metadata, "certificate": "9E" * 32}
        self.assertNotEqual(wrong["certificate"], valid_metadata["certificate"])
        original = driver.execute

        def execute(stage, state):
            if stage == "artifact":
                verify_identity(wrong, valid_metadata)
            return original(stage, state)

        driver.execute = execute
        state = ctrl.run(driver)
        self.assertEqual(state["stage"], "failure")
        self.assertIn("unexpected APK signing certificate", state["diagnostics"][-1]["error"])
        self.assertFalse((driver.workspace / "handoff").exists())
        self.no_remote_ref()
        print("FI-07 unit adapter injected an unexpected certificate; release blocked pending real APK controls")

    def http_server(self, responses):
        observed = []

        class Server(BaseHTTPRequestHandler):
            def do_GET(self):
                code, payload = responses[min(len(observed), len(responses) - 1)]
                observed.append((self.path, code))
                self.send_response(code)
                self.send_header("Retry-After", "0")
                self.end_headers()
                self.wfile.write(payload)

            def log_message(self, fmt, *args):
                pass

        server = ThreadingHTTPServer(("127.0.0.1", 0), Server)
        worker = threading.Thread(target=server.serve_forever, kwargs={"poll_interval": 0.025}, daemon=True)
        worker.start()
        self.addCleanup(server.server_close)
        self.addCleanup(worker.join, 2)
        self.addCleanup(server.shutdown)
        return f"http://127.0.0.1:{server.server_port}/dependency", observed

    def test_FI_08(self):
        url, received = self.http_server([(429, b"rate-limited")])
        ctrl, driver = self.controller()
        cache = Cache(self.root / "cache", attempts=3, timeout=3, max_delay=0, allow_loopback=True)
        original = driver.execute

        def execute(stage, state):
            if stage == "qualification":
                cache.get("dependency.jar", sha(b"pinned"), url, online=True)
            return original(stage, state)

        driver.execute = execute
        start = time.monotonic()
        result = ctrl.run(driver)
        self.assertEqual(received, [("/dependency", 429)] * 3)
        self.assertLess(time.monotonic() - start, 10)
        self.assertEqual(result["stage"], "failure")
        self.assertIn("retries exhausted", result["diagnostics"][-1]["error"])
        self.assertFalse((self.root / "cache" / "dependency.jar").exists())
        self.assertFalse((driver.workspace / "handoff").exists())
        self.no_remote_ref()
        print("FI-08 actual HTTP server received exactly three requests, returned three HTTP 429s and exhausted policy")

    def test_FI_09(self):
        claims = Claims(self.root / "claims")
        barrier = threading.Barrier(2)

        def compete(owner):
            barrier.wait(timeout=5)
            return claims.acquire(self.candidate, "native", owner)

        with ThreadPoolExecutor(max_workers=2) as pool:
            one, two = pool.submit(compete, "worker-one"), pool.submit(compete, "worker-two")
            attempts = [one.result(), two.result()]
        self.assertCountEqual([status for status, _ in attempts], ["acquired", "duplicate"])
        self.assertEqual(attempts[0][1]["owner"], attempts[1][1]["owner"])
        self.assertEqual(claims.acquire(self.candidate, "android", "separate")[0], "acquired")
        owner = attempts[0][1]["owner"]
        actual, record, command = self.positive_execution("native")
        attested = file_sha(actual / "execution.json")

        def verify(value):
            self.assertEqual(attested, value)
            verify_execution(actual, record, self.candidate, "native", command, {"probe"})

        claims.finish(self.candidate, "native", owner, 1, "passed", attested,
                      verify=lambda value, status, handover: verify(value))
        with self.assertRaisesRegex(Rejected, "requires revalidation"):
            claims.acquire(self.candidate, "native", "third")
        self.assertEqual(claims.acquire(self.candidate, "native", "third", validate_evidence=verify)[0], "reused")
        claims.finish(self.candidate, "android", "separate", 1, "interrupted", sha(b"process stopped"),
                      handover=sha(b"independent inspection"), verify=lambda *args: None)
        with self.assertRaisesRegex(Rejected, "exact failed attempt"):
            claims.acquire(self.candidate, "android", "retry")
        acquired, entry = claims.acquire(self.candidate, "android", "retry", retry_of=1)
        self.assertEqual((acquired, entry["attempt"]), ("acquired", 2))
        self.no_remote_ref()
        print("FI-09 two concurrent contenders yielded one claim; separate scope, validated reuse and explicit retry passed")

    def test_FI_10(self):
        self.command("push", "origin", f"{self.base}:{BRANCH}",
                     f"{self.base}:refs/heads/integration/consolidated-rc1")
        stale = self.command("ls-remote", "origin", BRANCH).decode().split()[0]
        self.assertEqual(stale, self.base)
        self.command("push", "origin", f"{self.revision}:{BRANCH}")
        forwarded = self.commit("tools/main.py", "print('candidate on top of concurrent edit')\n")
        candidate = self.repo.candidate(forwarded)
        grant = rehearsal_grant(candidate)
        grant["limits"]["engineering_ref"] = {"attempts": 2, "seconds": 2}
        self.repo.ancestor(self.revision, forwarded)
        workflows = sha(self.repo.git("ls-tree", "-r", forwarded, "--", ".github/workflows"))
        with self.assertRaisesRegex(Rejected, "stale info"):
            update_engineering_ref(self.repo, candidate, stale, grant=grant, inspected_workflows=workflows)
        self.assertEqual(self.command("ls-remote", "origin", BRANCH).decode().split()[0], self.revision)
        update_engineering_ref(self.repo, candidate, self.revision, grant=grant, inspected_workflows=workflows)
        self.assertEqual(self.command("ls-remote", "origin", BRANCH).decode().split()[0], forwarded)
        self.assertEqual(self.command("ls-remote", "origin", "refs/heads/integration/consolidated-rc1").decode().split()[0],
                         self.base)
        print("FI-10 local bare remote rejected stale lease on a fast-forward and accepted the inspected head")

    def test_FI_11(self):
        ctrl, driver = self.controller()
        pid = os.fork()
        if pid == 0:
            try:
                def interrupt(stage):
                    if stage == "build":
                        os._exit(73)
                ctrl.run(driver, after_stage=interrupt)
            finally:
                os._exit(98)
        _, code = os.waitpid(pid, 0)
        self.assertEqual(os.waitstatus_to_exitcode(code), 73)
        paused = ctrl.store.load()
        self.assertEqual((paused["stage"], paused["inflight"]), ("build", "build"))
        self.assertEqual(set(paused["completed"]), set(STAGES[:3]))
        archive = driver.workspace / "rehearsal.tar"
        stamp = archive.stat().st_mtime_ns
        result = ctrl.run(driver)
        self.assertEqual(result["stage"], "success", result["diagnostics"])
        self.assertEqual(archive.stat().st_mtime_ns, stamp)
        self.assertEqual(result["execution"], paused["execution"])
        self.assertEqual(file_sha(driver.workspace / "handoff/package.tar"), file_sha(archive))
        self.no_remote_ref()
        print("FI-11 child actually exited during reserved build; durable receipt reused without rewriting the archive")

    def observations(self):
        plan = {"version": 1, "execution": "planned-run", "candidate": self.candidate, "due": 20,
                "dispatch_grace": 5, "heartbeat_grace": 4, "progress_grace": 10, "completion_grace": 8,
                "watchdog_grace": 5, "observer_domain": "supervisor process", "witness_domain": "parent process"}
        obs = {"execution": plan["execution"], "candidate": self.candidate, "domain": plan["observer_domain"],
               "at": 24, "dispatch_id": None, "dispatched_at": None, "process": "none", "worker_exit": None,
               "heartbeat": None, "progress_at": None, "completed_at": None, "completion": None}
        witness = {"execution": plan["execution"], "candidate": self.candidate, "domain": plan["witness_domain"],
                   "observed_at": 24, "watchdog_at": 24}
        return plan, obs, witness

    def test_FI_12(self):
        child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(30)"])
        born = process_start(child.pid)
        self.assertEqual(process_status(child.pid, born), "alive")
        child.kill()
        self.assertEqual(child.wait(timeout=5), -9)
        self.assertEqual(process_status(child.pid, born), "missing")
        plan, obs, witness = self.observations()
        self.assertEqual(evaluate(plan, obs, witness, 24, self.fail)[0], "waiting")
        witness.update(observed_at=31)
        obs.update(at=31)
        failure = evaluate(plan, obs, witness, 31, self.fail)
        self.assertEqual(failure, ("failure", "watchdog or independent witness heartbeat missing"))
        self.no_remote_ref()
        print("FI-12 actual watchdog process killed, parent observed disappearance, verdict failed closed")

    def test_FI_13(self):
        plan, obs, witness = self.observations()
        dispatch_source = self.root / "scheduler.json"
        write_json(dispatch_source, {"scheduled": [plan["execution"]], "dispatched": []})
        scheduler = read_json(dispatch_source)
        self.assertEqual(scheduler["dispatched"], [])
        self.assertEqual(evaluate(plan, obs, witness, 24, self.fail)[0], "waiting")
        obs.update(at=26)
        witness.update(observed_at=26, watchdog_at=26)
        self.assertEqual(evaluate(plan, obs, witness, 26, self.fail), ("failure", "scheduled dispatch missing"))
        self.no_remote_ref()
        print("FI-13 local schedule source had a planned occurrence and zero dispatch records; deadline transitioned to failure")

    def test_FI_14(self):
        ctrl, driver = self.controller()
        before = {"profile": 0, "leader": 1, "number": 2, "declared": 1, "auction": [1, -1, -1],
                  "defence": [0, 1], "pool": [2, 0, 0], "mountain": [0, 0, 0],
                  "whists": [[0] * 3 for _ in range(3)], "seed": 100, "analysis": 200,
                  "path": [4, 17, 18], "rounds": [{"number": 1}], "recorded": False}
        restore_check(before, deepcopy(before))
        save = self.root / "migration-fixture.json"
        write_json(save, before)
        save.unlink()
        self.assertFalse(save.exists())
        original = driver.execute

        def execute(stage, state):
            if stage == "artifact":
                restore_check(before, read_json(save) if save.exists() else None)
            return original(stage, state)

        driver.execute = execute
        result = ctrl.run(driver)
        self.assertEqual(result["stage"], "failure")
        self.assertIn("did not restore", result["diagnostics"][-1]["error"])
        self.assertFalse((driver.workspace / "handoff").exists())
        self.no_remote_ref()
        print("FI-14 unit fixture deleted and controller rejected lost state; genuine Android acceptance is separate")

    def test_FI_15(self):
        ctrl, driver = self.controller()
        final = ctrl.run(driver, heartbeat=True)
        self.assertEqual(final["stage"], "success", final["diagnostics"])
        self.assertEqual(set(final["completed"]), set(STAGES))
        self.assertEqual(final["outstanding"], [])
        heartbeat = driver.workspace / "heartbeat.json"
        sealed = (heartbeat.stat().st_mtime_ns, file_sha(heartbeat))
        self.assertEqual(read_json(heartbeat)["worker"], final["execution"])
        self.assertEqual(ctrl.run(driver, heartbeat=True), final)
        self.assertEqual((heartbeat.stat().st_mtime_ns, file_sha(heartbeat)), sealed)
        self.assertEqual(file_sha(driver.workspace / "handoff/package.tar"),
                         file_sha(driver.workspace / "rehearsal.tar"))
        self.assertTrue(all(row["operation"] in final["authorization"]["limits"]
                            for row in final["reservations"].values()))
        self.no_remote_ref()
        print("FI-15 real controller, Git archive and atomic local handoff reached success and idempotent rerun")

    def test_FI_16(self):
        contract = Contract(ROOT / "release/atomic/contract-v1.json")
        source = read_json(ROOT / "release/atomic/acceptance-v1.json")
        self.assertEqual(len(contract.inventory(ROOT / "release/atomic/acceptance-v1.json")), 28)
        test_path = self.root / "acceptance.json"
        source["requirements"] = [row for row in source["requirements"] if row["id"] != "REL-12"]
        self.assertEqual(len(source["requirements"]), 27)
        write_json(test_path, source)
        with self.assertRaisesRegex(Rejected, "exactly REL-01"):
            contract.inventory(test_path)
        source = read_json(ROOT / "release/atomic/acceptance-v1.json")
        last = next(row for row in source["requirements"] if row["id"] == "REL-12")
        for mutation in ({"id": "REL-99"}, {"optional": True}, {"checks": {"fault": {"tests": ["weaker"]}}}):
            mutated = deepcopy(source)
            target = next(row for row in mutated["requirements"] if row["id"] == last["id"])
            target.update(mutation)
            write_json(test_path, mutated)
            with self.assertRaises(Rejected):
                contract.inventory(test_path)
        actual = Repository(ROOT)
        revision = actual.candidate(actual.git("rev-parse", "HEAD").decode().strip())
        pins = contract.test_source_pins(actual, revision)
        contract.verify_test_sources(actual, revision, pins)
        pins["tests/test_atomic_release.py"] = sha(b"same test IDs; weakened implementation")
        with self.assertRaisesRegex(Rejected, "independently pinned sources"):
            contract.verify_test_sources(actual, revision, pins)
        self.no_remote_ref()
        print("FI-16 deleted, renamed, optional, weakened inventory and changed same-name test digests rejected")

    def test_exact_patch_and_tree(self):
        evidence = self.repo.implementation(self.candidate)
        patch = self.repo.patch(self.base, self.revision)
        self.repo.verify_implementation(self.candidate, evidence, patch)
        with self.assertRaisesRegex(Rejected, "unrelated implementation patch"):
            self.repo.verify_implementation(self.candidate, evidence, patch + b"alien patch")
        bogus = {**self.candidate, "tree": "a" * 40}
        with self.assertRaisesRegex(Rejected, "tree or repository"):
            self.repo.implementation(bogus)
        self.no_remote_ref()

    def test_real_runner_record(self):
        root, execution, _ = self.positive_execution()
        self.assertEqual(read_json(root / "execution.json"), execution)
        self.assertIn("real executed command", (root / "stdout.log").read_text())
        self.assertEqual(execution["exit_status"], 0)

    def test_qualification_failure(self):
        grant = rehearsal_grant(self.candidate)
        out = self.root / "qualification"
        with self.assertRaisesRegex(Unavailable, "missing toolchain"):
            qualify(self.repo, self.candidate, out, grant, tools=("missing-tool-fixture",))
        with self.assertRaisesRegex(Unavailable, "insufficient free"):
            qualify(self.repo, self.candidate, out, grant, min_free=10**30)
        self.assertTrue(qualify(self.repo, self.candidate, out, grant)["free_bytes"] > 0)

    def test_authorization_and_budget(self):
        grant = rehearsal_grant(self.candidate)
        for action in ("paid_execution", "remote_ci", "signing", "publishing", "integration_ref", "engineering_ref"):
            with self.subTest(action=action), self.assertRaisesRegex(Rejected, "operation denied"):
                authorized(grant, action, 1, {})
        grant["limits"]["local_verify"] = {"attempts": 1, "seconds": 2}
        first = authorized(grant, "local_verify", 2, {})
        with self.assertRaisesRegex(Rejected, "budget exhausted"):
            authorized(grant, "local_verify", 1, {"earlier": first})
        with self.assertRaisesRegex(Rejected, "expired"):
            authorized(grant, "local_verify", 1, {}, grant["expires_ns"])

    def test_verified_cache(self):
        data = b"pinned dependency fixture"
        url, received = self.http_server([(200, data)])
        cache = Cache(self.root / "deps", allow_loopback=True)
        target = cache.get("artifact", sha(data), url, online=True)
        self.assertEqual(cache.get("artifact", sha(data), url), target)
        self.assertEqual(received, [("/dependency", 200)])
        target.write_bytes(b"corrupt hit")
        with self.assertRaisesRegex(Unavailable, "corrupt"):
            cache.get("artifact", sha(data), url)
        self.assertEqual(received, [("/dependency", 200)])
        cache.get("artifact", sha(data), url, online=True)
        self.assertEqual(file_sha(target), sha(data))

    def test_worker_signals(self):
        plan, obs, witness = self.observations()
        completion = sha(b"actual receipt")
        obs.update(dispatch_id="dispatch", dispatched_at=21, process="exited", worker_exit=0,
                   completed_at=23, completion=completion)
        self.assertEqual(evaluate(plan, obs, witness, 24, lambda value: self.assertEqual(value, completion))[0],
                         "success")
        self.assertEqual(evaluate(plan, {**obs, "worker_exit": 3}, witness, 24, self.fail)[1],
                         "contradictory completion evidence")
        obs.update(at=35, completed_at=None, completion=None)
        witness.update(observed_at=35, watchdog_at=35)
        self.assertIn("without engineering completion", evaluate(plan, obs, witness, 35, self.fail)[1])
        self.assertEqual(evaluate(plan, {**obs, "worker_exit": 3}, witness, 35, self.fail)[1], "worker exited 3")
        obs.update(process="alive", worker_exit=None)
        self.assertEqual(evaluate(plan, obs, witness, 35, self.fail)[1], "worker heartbeat missing")
        self.assertEqual(evaluate(plan, {**obs, "heartbeat": 33}, witness, 35, self.fail)[1], "worker execution stalled")
        self.assertIn("disappeared", evaluate(plan, {**obs, "process": "missing"}, witness, 35, self.fail)[1])

    def test_checkpoint_validation(self):
        ctrl, driver = self.controller()
        result = ctrl.run(driver)
        self.assertEqual(result["stage"], "success")
        original = read_json(ctrl.store.path)
        corrupt = deepcopy(original)
        corrupt["payload"]["version"] = 99
        write_json(ctrl.store.path, corrupt)
        with self.assertRaisesRegex(Rejected, "integrity"):
            ctrl.store.load()
        corrupt["sha256"] = sha(canonical(corrupt["payload"]))
        write_json(ctrl.store.path, corrupt)
        with self.assertRaisesRegex(Rejected, "schema"):
            ctrl.store.load()
        write_json(ctrl.store.path, original)
        result = ctrl.run(driver)
        self.assertEqual(result["stage"], "success")


if __name__ == "__main__":
    unittest.main()
