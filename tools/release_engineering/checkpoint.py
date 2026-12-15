"""Atomic execution state, durable budget reservations and progress tracking."""
import contextlib
from pathlib import Path
import time
import uuid

from .common import canonical, digest, fields, lock, oid, read_json, require, sha, write_json


OPERATIONS = {
    "local_verify", "dependency_network", "engineering_ref", "remote_ci", "paid_execution",
    "artifact_import", "device_verify", "local_handoff", "signing", "publishing", "integration_ref",
}
LOCAL_OPERATIONS = {"local_verify", "dependency_network", "artifact_import", "device_verify", "local_handoff"}
TERMINAL = {"success", "failure"}
RECOVERY = ("Revalidate the candidate, authorization and completed evidence. Replay a reserved stage "
            "only when its operation is idempotent. Inspect the first outstanding stage and preserve diagnostics.")


def grant_valid(grant, candidate):
    fields(grant, "version candidate issued_by reference expires_ns limits", "authorization")
    require(type(grant["version"]) is int and grant["version"] == 1 and grant["candidate"] == candidate,
            "authorization is for another candidate or schema")
    require(all(isinstance(grant[key], str) and grant[key].strip() for key in ("issued_by", "reference"))
            and type(grant["expires_ns"]) is int and grant["expires_ns"] > 0, "invalid authorization identity")
    require(isinstance(grant["limits"], dict) and grant["limits"].keys() <= OPERATIONS,
            "unknown authorized operation")
    for limit in grant["limits"].values():
        fields(limit, "attempts seconds", "operation budget")
        require(all(type(value) is int and value > 0 for value in limit.values()),
                "budget limits must be positive integers")


def authorized(grant, operation, seconds, reservations, now_ns=None):
    now_ns = time.time_ns() if now_ns is None else now_ns
    require(now_ns < grant["expires_ns"], "execution authorization has expired")
    limit = grant["limits"].get(operation)
    require(limit is not None, f"operation denied: {operation}")
    require(type(seconds) is int and 0 < seconds <= limit["seconds"], f"invalid allocation: {operation}")
    matching = [r for r in reservations.values() if r["operation"] == operation]
    require(len(matching) < limit["attempts"] and sum(r["seconds"] for r in matching) + seconds <= limit["seconds"],
            f"budget exhausted: {operation}")
    return {"operation": operation, "seconds": seconds, "reserved_ns": now_ns}


class Checkpoint:
    def __init__(self, path, stages, graph_hash):
        self.path = Path(path)
        self.stages = list(stages)
        self.graph_hash = graph_hash

    @contextlib.contextmanager
    def locked(self):
        with lock(self.path.with_suffix(".lock"), nonblocking=True):
            yield

    def initialize(self, candidate, mode, grant, inputs):
        require(not self.path.exists(), "execution already initialized")
        state = {
            "version": 1, "execution": uuid.uuid4().hex, "candidate": candidate, "mode": mode,
            "graph_sha256": self.graph_hash, "inputs": inputs, "stage": self.stages[0],
            "completed": {}, "outstanding": self.stages.copy(), "inflight": None, "evidence": {},
            "retries": {}, "no_progress": {"count": 0, "seen": [], "iterations": []},
            "authorization": grant, "reservations": {}, "diagnostics": [], "recovery": RECOVERY,
        }
        self.save(state)
        return state

    def load(self):
        envelope = read_json(self.path)
        fields(envelope, "payload sha256", "checkpoint envelope")
        state = envelope["payload"]
        require(envelope["sha256"] == sha(canonical(state)), "checkpoint integrity failure")
        self.validate(state)
        return state

    def save(self, state):
        self.validate(state)
        write_json(self.path, {"payload": state, "sha256": sha(canonical(state))})

    def validate(self, state):
        fields(state, "version execution candidate mode graph_sha256 inputs stage completed outstanding inflight evidence "
                      "retries no_progress authorization reservations diagnostics recovery", "checkpoint")
        require(type(state["version"]) is int and state["version"] == 1, "unsupported checkpoint schema")
        require(isinstance(state["execution"], str) and len(state["execution"]) == 32
                and all(c in "0123456789abcdef" for c in state["execution"]), "invalid execution identity")
        require(state["mode"] in ("rehearsal", "release") and state["graph_sha256"] == self.graph_hash,
                "checkpoint graph or mode mismatch")
        fields(state["candidate"], "repository commit tree", "candidate")
        require(oid(state["candidate"]["commit"]) and oid(state["candidate"]["tree"])
                and isinstance(state["candidate"]["repository"], str) and state["candidate"]["repository"],
                "invalid checkpoint candidate")
        require(digest(state["inputs"]), "invalid immutable execution inputs")
        completed = state["completed"]
        for key in ("completed", "evidence", "retries", "reservations"):
            require(isinstance(state[key], dict), f"invalid checkpoint {key}")
        remaining = self.stages[len(completed):]
        require(set(completed) == set(self.stages[:len(completed)]) and state["outstanding"] == remaining,
                "checkpoint stage sequence is inconsistent")
        require(completed == state["evidence"], "checkpoint evidence inventory is inconsistent")
        for record in completed.values():
            fields(record, "path sha256 size", "checkpoint evidence")
            require(isinstance(record["path"], str) and digest(record["sha256"])
                    and type(record["size"]) is int and record["size"] >= 0, "invalid evidence reference")
        stage = state["stage"]
        require(stage == "failure" or stage == ("success" if not remaining else remaining[0]),
                "checkpoint at wrong stage")
        inflight = state["inflight"]
        require(inflight is None or (stage == inflight and f"{inflight}:{state['retries'].get(inflight, 0)}" in state["reservations"]),
                "checkpoint has an unrelated in-flight operation")
        require(state["retries"].keys() <= set(self.stages) and all(type(n) is int and n >= 0
                for n in state["retries"].values()), "invalid retry counters")
        require(isinstance(state["diagnostics"], list) and all(isinstance(d, dict) for d in state["diagnostics"])
                and isinstance(state["recovery"], str) and state["recovery"], "missing recovery instructions")
        self.validate_progress(state["no_progress"])
        grant_valid(state["authorization"], state["candidate"])
        usage = {}
        for stage_name, item in state["reservations"].items():
            stage, separator, attempt = stage_name.partition(":")
            require(separator and stage in self.stages and attempt in ("0", "1"), "unknown budget reservation")
            fields(item, "operation seconds reserved_ns", "budget reservation")
            spent = authorized(state["authorization"], item["operation"], item["seconds"], usage, item["reserved_ns"])
            require(type(item["reserved_ns"]) is int and item["reserved_ns"] > 0 and item == spent,
                    "invalid budget reservation")
            usage[stage_name] = item

    @staticmethod
    def validate_progress(progress):
        fields(progress, "count seen iterations", "progress tracking")
        require(type(progress["count"]) is int and 0 <= progress["count"] <= 2
                and isinstance(progress["iterations"], list) and isinstance(progress["seen"], list)
                and all(digest(x) for x in progress["seen"]), "invalid progress history")

    def fail(self, state, diagnostic, action=RECOVERY):
        state["diagnostics"].append(diagnostic)
        state.update(stage="failure", inflight=None, recovery=action)
        self.save(state)


def record_iteration(progress, repository, revision, baseline, iteration):
    """Use actual Git snapshots. Repeating a previous substantive tree cannot reset progress."""
    Checkpoint.validate_progress(progress)
    require(progress["count"] < 2, "circuit breaker is open")
    require(isinstance(iteration, str) and iteration and iteration not in
            {row["iteration"] for row in progress["iterations"]}, "duplicate or invalid iteration identity")
    candidate = repository.candidate(revision)
    fingerprint = repository.substantive(revision)
    if not progress["seen"]:
        progress["seen"].append(repository.substantive(baseline))
    novel = fingerprint not in progress["seen"]
    if novel:
        progress["seen"].append(fingerprint)
    progress["count"] = 0 if novel else progress["count"] + 1
    progress["iterations"].append({"iteration": iteration, "candidate": candidate, "fingerprint": fingerprint,
                                   "substantive": novel})
    return progress["count"] == 2


def resume_progress(previous, repository, revision):
    """Open a successor record after verifying a different substantive implementation."""
    Checkpoint.validate_progress(previous)
    require(previous["count"] == 2, "no open circuit breaker to resolve")
    repository.candidate(revision)
    latest = previous["iterations"][-1]
    repository.ancestor(latest["candidate"]["commit"], revision)
    fingerprint = repository.substantive(revision)
    require(fingerprint not in previous["seen"], "remediation must produce a materially different implementation")
    return {"count": 0, "seen": [*previous["seen"], fingerprint], "iterations": previous["iterations"].copy()}


def reserve_operation(root, grant, candidate, operation, seconds, request, *, before_replace=None):
    """Charge before starting an operation. Interrupted reservations remain charged."""
    grant_valid(grant, candidate)
    require(isinstance(request, str) and request, "budget reservation requires an execution identity")
    identity = sha(canonical(grant))
    path = Path(root) / (identity + ".json")
    with lock(path.with_suffix(".lock"), nonblocking=before_replace is not None):
        ledger = read_json(path) if path.exists() else {
            "version": 1, "authorization_sha256": identity, "candidate": candidate, "reservations": {}}
        fields(ledger, "version authorization_sha256 candidate reservations", "budget ledger")
        require(ledger["version"] == 1 and ledger["authorization_sha256"] == identity
                and ledger["candidate"] == candidate and isinstance(ledger["reservations"], dict),
                "invalid authorization ledger")
        spent = {}
        for key, entry in sorted(ledger["reservations"].items(), key=lambda item: item[1]["reserved_ns"]):
            fields(entry, "operation seconds reserved_ns", "budget reservation")
            require(entry == authorized(grant, entry["operation"], entry["seconds"], spent, entry["reserved_ns"]),
                    "invalid persisted budget reservation")
            spent[key] = entry
        require(request not in spent, "operation already reserved; use verified recovery")
        reservation = authorized(grant, operation, seconds, spent)
        ledger["reservations"][request] = reservation
        write_json(path, ledger, before_replace=before_replace)
    return {"authorization_sha256": identity, "reference": grant["reference"], "candidate": candidate,
            "request": request, **reservation}
