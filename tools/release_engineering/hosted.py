"""Admission for the manually authorized WP11 standard GitHub runner campaign."""
import argparse
from datetime import datetime
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

from .checkpoint import authorized, grant_valid, reserve_operation
from .common import (Rejected, atomic_write, checked, digest, fields, file_sha, lock, oid,
                     path_in, read_json, require, sha, sync_dir, write_json)
from .contract import Contract
from .evidence import Repository, Trust, run_test, verify_execution
from .operations import Claims, execution_key
from .supervision import evaluate, process_start, worker_heartbeat

REPO = "user4856vw/preferans-lab"
REPO_ID = 1477926718
OWNER = "user4856vw"
BRANCH = "engineering/0.4.6-implementation"
WORKFLOW = ".github/workflows/android-ui.yml"
WORKFLOW_ID = 436102236
JOB_NAME = "WP11 standard hosted qualification"
RUNNER = "ubuntu-24.04"
SECONDS = {"primary": 340 * 60, "reuse": 10 * 60, "fault": 10 * 60}
SCOPES = {"primary": "android-migration", "reuse": "android-migration", "fault": "fault"}
TOTAL_SECONDS = sum(SECONDS.values())
LOCK_PROBE = """
import fcntl, sys
with open(sys.argv[1], 'a+b') as file:
    try:
        fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        sys.exit(0)
    sys.exit(1)
"""


def invocation(env, candidate):
    require(env.get("RUNNER_ENVIRONMENT") == "github-hosted" and env.get("RUNNER_OS") == "Linux"
            and env.get("RUNNER_ARCH") == "X64" and env.get("ImageOS") == "ubuntu24",
            "WP11 requires a GitHub-hosted Ubuntu 24.04 x64 runner")
    expected = {"GITHUB_ACTIONS": "true", "GITHUB_REPOSITORY": REPO, "GITHUB_REPOSITORY_ID": str(REPO_ID),
                "GITHUB_EVENT_NAME": "workflow_dispatch", "GITHUB_REF": "refs/heads/" + BRANCH,
                "GITHUB_SHA": candidate["commit"], "GITHUB_WORKFLOW_SHA": candidate["commit"],
                "GITHUB_WORKFLOW_REF": f"{REPO}/{WORKFLOW}@refs/heads/{BRANCH}", "GITHUB_ACTOR": OWNER,
                "GITHUB_TRIGGERING_ACTOR": OWNER, "GITHUB_RUN_ATTEMPT": "1", "GITHUB_JOB": "wp11-hosted"}
    for key, value in expected.items():
        require(env.get(key) == value, f"unexpected provider invocation: {key}")
    run = env.get("GITHUB_RUN_ID", "")
    require(re.fullmatch(r"[1-9][0-9]{0,19}", run) is not None, "invalid GitHub run ID")
    return int(run)


def provider_api(path):
    return json.loads(checked(["gh", "api", "--method", "GET", f"repos/{REPO}/{path}"], timeout=15))


def provider_run(candidate, run_id, seconds, now, fetch=provider_api):
    route = f"actions/runs/{run_id}/attempts/1"
    run = fetch(route)
    require(run["id"] == run_id and run["run_attempt"] == 1 and run["workflow_id"] == WORKFLOW_ID
            and run["event"] == "workflow_dispatch" and run["head_branch"] == BRANCH
            and run["head_sha"] == candidate["commit"] and run["path"] == WORKFLOW
            and run["repository"]["id"] == REPO_ID and run["head_repository"]["id"] == REPO_ID
            and run["repository"]["private"] is False and run["actor"]["login"] == OWNER
            and run["triggering_actor"]["login"] == OWNER and run["status"] == "in_progress"
            and run["conclusion"] is None, "provider run does not match the authorized manual execution")
    jobs = fetch(route + "/jobs?per_page=100")
    require(jobs["total_count"] == len(jobs["jobs"]), "incomplete provider job inventory")
    selected = [j for j in jobs["jobs"] if j["name"] == JOB_NAME]
    require(len(selected) == 1, "missing or ambiguous WP11 provider job")
    job = selected[0]
    require(job["run_id"] == run_id and job["head_sha"] == candidate["commit"]
            and job["labels"] == [RUNNER] and job["runner_group_name"] == "GitHub Actions"
            and type(job["id"]) is int and job["id"] > 0 and type(job["runner_id"]) is int
            and job["runner_id"] > 0 and job["status"] == "in_progress" and job["conclusion"] is None,
            "provider job is not the standard WP11 hosted runner")
    require(isinstance(job["started_at"], str) and job["started_at"].endswith("Z"), "missing provider job clock")
    started = int(datetime.fromisoformat(job["started_at"]).timestamp())
    require(0 < started <= now < started + seconds, "provider job is outside its time budget")
    return job["id"], started + seconds


def check_campaign(permit, candidate, controller, workflow_digest, now):
    fields(permit, "version candidate controller workflow_sha256 store opens expires seconds "
                   "max_builds max_attempts additional_charge_usd driver_sha256 scratch_bytes evidence_bytes",
           "hosted campaign permit")
    require(type(permit["version"]) is int and permit["version"] == 1
            and permit["candidate"] == candidate and permit["controller"] == controller
            and oid(controller) and permit["workflow_sha256"] == workflow_digest,
            "stale source, controller or workflow approval")
    require(type(permit["opens"]) is int and type(permit["expires"]) is int
            and 0 < permit["opens"] <= now < permit["expires"], "hosted campaign authorization outside its window")
    require(digest(permit["store"]) and digest(permit["driver_sha256"])
            and type(permit["additional_charge_usd"]) is int and permit["additional_charge_usd"] == 0
            and type(permit["max_builds"]) is int and permit["max_builds"] == 1
            and type(permit["max_attempts"]) is int and permit["max_attempts"] == 1
            and permit["seconds"] == SECONDS, "hosted scope, attempts, charge or time budget exceeds the approved campaign")
    require(all(type(permit[key]) is int and permit[key] >= 2 * 1024**3 for key in ("scratch_bytes", "evidence_bytes")),
            "missing approved Android and evidence space budgets")


def verify_watchdog(trust, context, candidate, identity, permit, now):
    ticket = trust.verify(read_json(context["provider_observation"]), "ci-observer")
    fields(ticket, "version identity candidate permit_sha256 store observed_at shared_posix_tested registered_charge_usd",
           "hosted provider attestation")
    require(type(ticket["version"]) is int and ticket["version"] == 1 and ticket["identity"] == identity
            and ticket["candidate"] == candidate and ticket["store"] == permit["store"]
            and ticket["permit_sha256"] == file_sha(context["permit"]) and ticket["shared_posix_tested"] is True
            and type(ticket["registered_charge_usd"]) is int and ticket["registered_charge_usd"] == 0
            and type(ticket["observed_at"]) is int and 0 <= now - ticket["observed_at"] <= 120,
            "missing, stale or mismatched independent provider and storage observation")
    plan, watchdog, witness = (trust.verify(read_json(context[key]), role) for key, role in (
        ("schedule", "scheduler"), ("watchdog", "watchdog"), ("witness", "watchdog-witness")))
    require(plan["candidate"] == candidate and watchdog["dispatch_id"] == f"{identity['run_id']}/1"
            and watchdog["process"] == "alive" and plan["watchdog_grace"] <= 120,
            "hosted execution has no matching independently observed worker")
    verdict, diagnostic = evaluate(plan, watchdog, witness, now, lambda _: None)
    require(verdict == "running", diagnostic)


def mounted_store(root):
    return checked(["findmnt", "-rn", "-o", "FSTYPE", "--mountpoint", str(root)], timeout=8).strip() in (b"nfs4", b"ceph")


def verify_store(root, store_id, source, *, inspect_mount=mounted_store):
    require(root.is_absolute() and root.resolve() == root and not source.is_relative_to(root)
            and not root.is_relative_to(source) and root.is_dir(), "external durable state mount required")
    require(inspect_mount(root), "state directory is not an approved shared POSIX mount")
    require(read_json(path_in(root, "store.json")) == {"version": 1, "store": store_id}, "wrong durable store identity")
    with tempfile.TemporaryDirectory(prefix=".wp11-probe-", dir=root) as directory:
        probe = Path(directory)
        with lock(probe / "probe.lock", nonblocking=True):
            checked([sys.executable, "-c", LOCK_PROBE, str(probe / "probe.lock")], timeout=5)
            write_json(probe / "probe.json", {"sequence": 1})
            write_json(probe / "probe.json", {"sequence": 2})
            require(read_json(probe / "probe.json") == {"sequence": 2}, "atomic state replacement probe failed")


class Campaign:
    """Consume at most one reservation per lane and keep the original scope claim format."""
    def __init__(self, root, candidate, info, permit_sha256, grant):
        self.root, self.candidate, self.info, self.grant = root, candidate, info, grant
        self.lane = info["lane"]
        self.scope = SCOPES[self.lane]
        self.owner = f"{info['run_id']}/1"
        self.claims = Claims(root / "claims")
        self.path = root / "hosted" / (execution_key(candidate, "wp11") + ".json")
        self.identity = {"version": 1, "candidate": candidate, "permit_sha256": permit_sha256}

    def load(self):
        if not self.path.exists():
            return {}
        state = read_json(self.path)
        fields(state, "version candidate permit_sha256 lanes", "hosted campaign state")
        require({k: state[k] for k in self.identity} == self.identity and isinstance(state["lanes"], dict)
                and state["lanes"].keys() <= SECONDS.keys(), "hosted campaign state does not match its permit")
        owners = set()
        for lane, entry in state["lanes"].items():
            fields(entry, "owner stage evidence seconds", "hosted run reservation")
            require(entry["seconds"] == SECONDS[lane] and isinstance(entry["owner"], str)
                    and re.fullmatch(r"[1-9][0-9]{0,19}/1", entry["owner"]) and entry["owner"] not in owners
                    and entry["stage"] in {"admitted", "executing", "passed", "reused", "failed"}
                    and (digest(entry["evidence"]) if entry["stage"] in {"passed", "reused"}
                         else entry["evidence"] is None), "invalid hosted run reservation")
            owners.add(entry["owner"])
        return state["lanes"]

    def save(self, lanes):
        write_json(self.path, {**self.identity, "lanes": lanes})

    def admit(self, verify_existing):
        with lock(self.path.with_suffix(".lock"), nonblocking=True):
            lanes = self.load()
            require(self.lane not in lanes and all(e["owner"] != self.owner for e in lanes.values()),
                    "hosted lane or run already reserved; use verified recovery")
            if self.lane != "primary":
                require(lanes.get("primary", {}).get("stage") == "passed", "controls require the completed primary claim")
            budget = reserve_operation(self.root / "budgets", self.grant, self.candidate, "remote_ci", SECONDS[self.lane],
                                       f"wp11/{self.candidate['commit']}/{self.lane}")
            outcome, row = self.claims.acquire(self.candidate, self.scope, self.owner, max_attempts=1,
                                               validate_evidence=verify_existing, reuse_only=self.lane == "reuse")
            expected = "reused" if self.lane == "reuse" else "acquired"
            require(outcome == expected, f"expected {expected} claim, observed {outcome}")
            if outcome == "reused":
                require(row["evidence"] == lanes["primary"]["evidence"], "primary and reused evidence differ")
            lanes[self.lane] = {"owner": self.owner, "stage": "reused" if outcome == "reused" else "admitted",
                                "evidence": row["evidence"], "seconds": SECONDS[self.lane]}
            self.save(lanes)
        return outcome, budget

    def running(self):
        self.transition("admitted", "executing", None)

    def complete(self, evidence, verify):
        self.claims.finish(self.candidate, self.scope, self.owner, 1, "passed", evidence,
                           verify=lambda value, _status, _handover: verify(value))
        self.transition("executing", "passed", evidence)

    def transition(self, expected, state, evidence):
        with lock(self.path.with_suffix(".lock"), nonblocking=True):
            lanes = self.load()
            entry = lanes.get(self.lane, {})
            require(entry.get("owner") == self.owner and entry.get("stage") == expected,
                    "stale, duplicate or unadmitted hosted execution")
            entry.update(stage=state, evidence=evidence)
            self.save(lanes)


def external_context(path, source):
    require(path.is_absolute() and path.resolve() == path and not path.is_relative_to(source),
            "hosted work requires an external operator context")
    context = read_json(path)
    fields(context, "state trust permit authorization provider_observation schedule watchdog witness driver android_context",
           "hosted context")
    require(all(isinstance(value, str) and Path(value).is_absolute() and Path(value).resolve() == Path(value)
                and not Path(value).is_relative_to(source) for value in context.values()),
            "hosted inputs must use explicit external absolute paths")
    return context


def resource_preflight(context, repository, candidate, contract, grant, work, permit, deadline):
    android = read_json(context["android_context"])
    require(android.get("trust") == context["trust"] and android.get("authorization") == context["authorization"],
            "dependency context uses another authority")
    sdk = Path(android["android_sdk"])
    require(Path(os.environ.get("ANDROID_HOME", "/")).resolve() == sdk
            and Path(os.environ.get("ANDROID_SDK_ROOT", str(sdk))).resolve() == sdk
            and Path(os.environ.get("GRADLE_USER_HOME", "/")).resolve() == Path(android["gradle_cache"]),
            "runner tools do not use the verified Android inputs")
    from .dependencies import checksums
    inventory = checksums(android["toolchain_checksums"])
    emulator = "emulator/emulator"
    require(emulator in inventory and os.access("/dev/kvm", os.R_OK | os.W_OK)
            and len(os.sched_getaffinity(0)) >= 4 and shutil.disk_usage(work.parent).free >= permit["evidence_bytes"]
            and shutil.disk_usage(os.environ["RUNNER_TEMP"]).free >= permit["scratch_bytes"],
            "accelerated emulator, four CPUs and measured work space are required")
    emulator_path = path_in(sdk, emulator)
    require(file_sha(emulator_path) == inventory[emulator], "emulator bytes differ from the inventory")
    scope = "android-dependencies"
    command, tests = contract.commands[scope], contract.scopes[scope]
    seconds = remaining(deadline, 240)
    budget = reserve_operation(Path(context["state"]) / "budgets", grant, candidate, "local_verify",
                               seconds, f"wp11/{candidate['commit']}/android-supply")
    execution = run_test(repository, candidate, scope, command, tests, work, seconds,
                         context=context["android_context"], budget=budget)
    verify_execution(work, execution, candidate, scope, command, tests)
    checked([str(emulator_path), "-accel-check"], timeout=remaining(deadline, 10))


def remaining(deadline, ceiling):
    seconds = min(int(deadline - time.time()), ceiling)
    require(seconds > 0, "hosted execution deadline exhausted")
    return seconds


def run_driver(executable, repository, work, context, deadline, watch):
    env = {name: os.environ[name] for name in ("PATH", "RUNNER_TEMP", "JAVA_HOME", "ANDROID_HOME",
           "ANDROID_SDK_ROOT", "GRADLE_USER_HOME", "GITHUB_SHA") if name in os.environ}
    env.update(PYTHONDONTWRITEBYTECODE="1", LC_ALL="C.UTF-8", TZ="UTC")
    argv = [sys.executable, str(executable), "--source", str(repository.path), "--context", str(context),
            "--output", str(work), "--deadline", str(deadline)]
    started = time.monotonic_ns()
    timeout = remaining(deadline, SECONDS["primary"])
    with (work / "driver.stdout.log").open("xb") as out, (work / "driver.stderr.log").open("xb") as err:
        process = subprocess.Popen(argv, cwd=repository.path, env=env, stdin=subprocess.DEVNULL,
                                   stdout=out, stderr=err, start_new_session=True)
        identity = {"pid": process.pid, "birth": process_start(process.pid), "argv": argv, "deadline": deadline}
        write_json(work / "driver.process.json", {**identity, "state": "running"})
        ends = time.monotonic() + timeout
        error = None
        try:
            while process.poll() is None:
                limit = min(5, ends - time.monotonic(), deadline - time.time())
                if limit <= 0:
                    raise subprocess.TimeoutExpired(argv, timeout)
                watch()
                try:
                    process.wait(timeout=limit)
                except subprocess.TimeoutExpired:
                    continue
        except (subprocess.TimeoutExpired, Rejected, OSError, KeyError, TypeError) as exc:
            error = exc
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            process.wait()
    status = 124 if isinstance(error, subprocess.TimeoutExpired) else 125 if error else process.returncode
    write_json(work / "driver.exit.json", {**identity, "exit_status": status, "child_exit_status": process.returncode,
               "state": "process-timeout" if status == 124 else "supervision-failed" if error else
                        "process-failed" if status else "success", "elapsed_ns": time.monotonic_ns() - started})
    if error is not None and not isinstance(error, subprocess.TimeoutExpired):
        raise Rejected(f"hosted driver supervision failed: {error}") from error
    require(status == 0, f"approved primary driver exited {status}")


def execute(args):
    repository = Repository(Path.cwd())
    candidate = repository.candidate(args.candidate)
    repository.checkout(candidate)
    run_id = invocation(os.environ, candidate)
    now = int(time.time())
    job, deadline = provider_run(candidate, run_id, SECONDS[args.lane], now)
    context = external_context(args.context, repository.path)
    require(digest(args.trust_sha256) and file_sha(context["trust"]) == args.trust_sha256,
            "external policy differs from the protected policy pin")
    trust = Trust(read_json(context["trust"]))
    contract = Contract(repository.path / "release/atomic/contract-v1.json", trusted_pin=trust.contract_sha256)
    contract.verify_test_sources(repository, candidate, trust.test_sources)
    controller = checked(["git", "-C", str(Path(__file__).resolve().parents[2]), "rev-parse", "HEAD"]).decode().strip()
    require(controller == args.controller, "independent controller checkout differs from the configured revision")
    permit = trust.verify(read_json(context["permit"]), "authorizer")
    check_campaign(permit, candidate, controller, sha(repository.git("show", f"{candidate['commit']}:{WORKFLOW}")), now)
    deadline = min(deadline, permit["expires"])
    grant = trust.verify(read_json(context["authorization"]), "authorizer")
    grant_valid(grant, candidate)
    authorized(grant, "remote_ci", SECONDS[args.lane], {})
    deadline = min(deadline, grant["expires_ns"] // 10**9)
    identity = {"run_id": run_id, "run_attempt": 1, "job_id": job, "lane": args.lane, "scope": SCOPES[args.lane]}
    verify_watchdog(trust, context, candidate, identity, permit, int(time.time()))
    root = Path(context["state"])
    verify_store(root, permit["store"], repository.path)
    campaign = Campaign(root, candidate, identity, file_sha(context["permit"]), grant)

    def verify_evidence(value):
        location = path_in(root, "results/" + value)
        require(file_sha(location / "execution.json") == value, "durable claim evidence hash changed")
        verify_execution(location, read_json(location / "execution.json"), candidate, campaign.scope,
                         contract.commands[campaign.scope], contract.scopes[campaign.scope])
        if campaign.scope == "android-migration":
            from .migration_contract import verify_matrix
            claim = read_json(location / "apk-pair.json")
            verify_primary(location, claim, contract, trust, repository, candidate)
            verify_matrix(read_json(location / "migration-matrix.json"), candidate, claim["app"])

    require(remaining(deadline, SECONDS[args.lane]) > 0, "hosted authorization expired before reservation")
    outcome, budget = campaign.admit(verify_evidence)
    print(f"{args.lane} {outcome} {run_id}/1", flush=True)
    if outcome == "reused":
        return 0
    work = path_in(root, f"runs/{run_id}-1")
    work.mkdir(parents=True, exist_ok=False)
    write_json(work / "reservation.json", {"identity": identity, "budget": budget, "deadline": deadline})
    campaign.running()
    try:
        with worker_heartbeat(work / "heartbeat.json", candidate, campaign.owner):
            if args.lane == "primary":
                primary(args, context, campaign, permit, repository, candidate, contract, trust, work, deadline)
            else:
                run_test(repository, candidate, campaign.scope, contract.commands[campaign.scope],
                         contract.scopes[campaign.scope], work / "scope", remaining(deadline, 540), budget=budget)
        result = work / "scope"
        evidence = file_sha(result / "execution.json")
        destination = path_in(root, "results/" + evidence)
        destination.parent.mkdir(exist_ok=True)
        require(not destination.exists(), "CI result already published")
        os.rename(result, destination)
        sync_dir(destination.parent)
        sync_dir(work)
        remaining(deadline, SECONDS[args.lane])
        verify_watchdog(trust, context, candidate, identity, permit, int(time.time()))
        campaign.complete(evidence, verify_evidence)
    except (OSError, KeyError, TypeError, Rejected) as exc:
        write_json(work / "failure.json", {"identity": identity, "error": str(exc)})
        campaign.transition("executing", "failed", None)
        raise
    return 0


def primary(args, context, campaign, permit, repository, candidate, contract, trust, work, deadline):
    driver = Path(context["driver"]).read_bytes()
    require(sha(driver) == permit["driver_sha256"], "approved primary driver digest mismatch")
    authorized(campaign.grant, "device_verify", 5400, {})
    authorized(campaign.grant, "signing", 2400, {})
    resource_preflight(context, repository, candidate, contract, campaign.grant, work / "supply", permit, deadline)
    verify_watchdog(trust, context, candidate, campaign.info, permit, int(time.time()))
    require(remaining(deadline, 2400) == 2400, "insufficient time for the approved signing reservation")
    signing = reserve_operation(campaign.root / "budgets", campaign.grant, candidate, "signing", 2400,
                                f"wp11/{candidate['commit']}/one-signed-pair")
    write_json(work / "one-signed-pair.json", {"reservation": signing, "identity": campaign.info,
               "deadline": min(deadline, int(time.time()) + 2400)})

    def watch():
        verify_watchdog(trust, context, candidate, campaign.info, permit, int(time.time()))

    with tempfile.TemporaryDirectory(prefix="wp11-approved-", dir=os.environ["RUNNER_TEMP"]) as private:
        executable = Path(private) / "campaign.py"
        atomic_write(executable, driver)
        run_driver(executable, repository, work, args.context, deadline, watch)
    repository.checkout(candidate)


def verify_primary(location, pair, contract, trust, repository, candidate):
    from .artifact import CERTIFICATE, apk_identity, expected_product, verify_identity
    fields(pair, "app instrumentation proof", "hosted APK pair")
    require(digest(pair["app"]) and digest(pair["instrumentation"]), "missing exact built APK digests")
    manifest = trust.verify(read_json(path_in(location, pair["proof"])), "builder")
    require(manifest == {"version": 1, "candidate": candidate, "app": pair["app"],
                         "instrumentation": pair["instrumentation"]}, "untrusted hosted APK pair")
    app = apk_identity(path_in(location, "app.apk"))
    tests = apk_identity(path_in(location, "instrumentation.apk"), instrumentation=True)
    verify_identity(app, {**expected_product(repository, candidate), "sha256": pair["app"]})
    verify_identity(tests, {"application_id": "org.preferanslab.test", "certificate": CERTIFICATE,
                            "sha256": pair["instrumentation"]})
    primary_scopes = ("android-dependencies", "signed-apk", "android", "android-migration", "android-migration-fault")
    for scope in primary_scopes:
        contract.verified_scope(location / "verified", candidate, scope, trust,
                                apk_sha256=None if scope == "android-dependencies" else pair["app"])
    require(file_sha(location / "execution.json") == file_sha(location / "verified/android-migration/execution.json")
            and file_sha(location / "migration-matrix.json") == file_sha(location / "verified/android-migration/migration-matrix.json"),
            "primary claim and independently verified frozen migration scope differ")
    android_context = read_json(location / "verified/android/context.json")
    require(android_context["instrumentation_sha256"] == pair["instrumentation"],
            "Android regression scope used another instrumentation APK")
    matrix = read_json(location / "migration-matrix.json")
    require(all(row["candidate_apk"] == app and row["instrumentation_sha256"] == pair["instrumentation"]
                for rows in matrix["cases"].values() for row in rows), "frozen migration used another built pair")
    verify_delivered(location / "delivered-045", candidate, app, pair["instrumentation"], trust)


def verify_delivered(root, candidate, app, instrumentation, trust):
    from .migration_contract import CASE_IDS, CORRUPTIONS
    from tools.wp11_045_upgrade import DELIVERED_045
    inputs, report, matrix = (read_json(root / name) for name in (
        "inputs.json", "local-observations.json", "migration-matrix.json"))
    files = ("inputs.json", "local-observations.json", "migration-matrix.json")
    proof = trust.verify(read_json(root / "attestation.json"), "producer:android-migration")
    require(proof == {"version": 1, "scope": "delivered-045", "candidate": candidate, "apk_sha256": app["sha256"],
                      "instrumentation_sha256": instrumentation, "files": {name: file_sha(root / name) for name in files}},
            "delivered 0.4.5 migration evidence is not independently authenticated")
    require(inputs["candidate"] == report["candidate"] == matrix["candidate"] == candidate
            and inputs["candidate_apk"] == app and inputs["instrumentation_sha256"] == instrumentation
            and inputs["predecessor"] == DELIVERED_045 and report["cases"] == sorted(CASE_IDS)
            and report["fixtures"] == len(CASE_IDS) + len(CORRUPTIONS) - 1 and type(report["exit_status"]) is int
            and report["exit_status"] == 0 and matrix["cases"].keys() == CASE_IDS,
            "delivered 0.4.5 migration inventory is incomplete or bound to other bytes")
    for case, rows in matrix["cases"].items():
        require(isinstance(rows, list) and len(rows) == (len(CORRUPTIONS) if case == "MIG-08" else 1)
                and all(row["predecessor"] == DELIVERED_045 and row["candidate_apk"] == app
                        and row["instrumentation_sha256"] == instrumentation and row["public_boundary"] is True
                        and row["installed"]["same_installation"] is True for row in rows),
                f"delivered predecessor fixture or APK identity differs: {case}")


def add_command(subparsers):
    parser = subparsers.add_parser("ci-hosted")
    parser.add_argument("--lane", choices=SECONDS, required=True)
    parser.add_argument("--candidate", required=True)
    parser.add_argument("--controller", required=True)
    parser.add_argument("--context", type=Path, required=True)
    parser.add_argument("--trust-sha256", required=True)
    parser.set_defaults(handler=execute)
