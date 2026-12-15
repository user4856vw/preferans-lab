"""Environment qualification, candidate-scoped workflow claims and Git CAS."""
import os
from pathlib import Path
import shutil
import tempfile
import time

from .checkpoint import authorized, grant_valid
from .common import (Rejected, Unavailable, canonical, checked, digest, fields, lock,
                     oid, read_json, require, sha, write_json)
from .evidence import OPERATIONS_BRANCH, REPOSITORY_ID


def qualify(repository, candidate, workspace, grant, *, operation="local_verify", tools=("git", "python3"),
            min_free=64 * 1024**2, min_cpus=1, dependencies=None, network=None, seconds=1):
    grant_valid(grant, candidate)
    authorized(grant, operation, seconds, {})
    require(repository.candidate(candidate["commit"]) == candidate, "repository access or candidate mismatch")
    workspace = Path(workspace)
    require(not workspace.resolve().is_relative_to(repository.path), "execution state belongs outside the source checkout")
    workspace.mkdir(parents=True, exist_ok=True)
    missing = [name for name in tools if not shutil.which(name)]
    if missing:
        raise Unavailable("missing toolchain: " + ", ".join(missing))
    try:
        with tempfile.NamedTemporaryFile(dir=workspace) as file:
            file.write(b"workspace write probe")
            file.flush()
            os.fsync(file.fileno())
    except OSError as exc:
        raise Unavailable(f"no execution workspace write access: {exc}") from exc
    free = shutil.disk_usage(workspace).free
    cpus = len(os.sched_getaffinity(0))
    if free < min_free or cpus < min_cpus:
        raise Unavailable(f"insufficient free resources: {free} bytes, {cpus} CPUs")
    if dependencies is not None:
        dependencies()
    if network is not None:
        network()
    return {"candidate": candidate, "tools": {name: shutil.which(name) for name in tools},
            "free_bytes": free, "cpus": cpus, "network_required": network is not None,
            "dependencies_checked": dependencies is not None, "authorization": grant["reference"]}


def execution_key(candidate, scope):
    require(isinstance(scope, str) and scope and len(scope) <= 64
            and all(c in "abcdefghijklmnopqrstuvwxyz0123456789-" for c in scope), "invalid execution scope")
    fields(candidate, "repository commit tree", "candidate")
    require(oid(candidate["commit"]) and oid(candidate["tree"])
            and isinstance(candidate["repository"], str) and candidate["repository"], "invalid candidate identity")
    return sha(canonical({"candidate": candidate, "scope": scope, "version": 1}))


class Claims:
    """Single durable claim per repository, immutable candidate and verification scope."""
    def __init__(self, root):
        self.root = Path(root)

    def acquire(self, candidate, scope, owner, *, retry_of=None, validate_evidence=None, max_attempts=2,
                reuse_only=False, before_replace=None):
        require(isinstance(owner, str) and owner and 1 <= max_attempts <= 3, "invalid claim owner or retry policy")
        key = execution_key(candidate, scope)
        path = self.root / (key + ".json")
        with lock(path.with_suffix(".lock"), nonblocking=before_replace is not None):
            prior = read_json(path) if path.exists() else None
            if prior:
                self.validate(prior, candidate, scope)
                if prior["status"] == "passed":
                    require(validate_evidence is not None, "existing success requires revalidation before reuse")
                    validate_evidence(prior["evidence"])
                    return "reused", prior
                require(not reuse_only, "reuse requires a previously verified successful claim")
                if prior["status"] == "running":
                    return "duplicate", prior
                require(type(retry_of) is int and retry_of == prior["attempt"] and prior["handover"],
                        "retry requires the exact failed attempt and an independent handover")
                require(prior["attempt"] < max_attempts, "retry budget exhausted")
            else:
                require(not reuse_only, "reuse requires a previously verified successful claim")
                require(retry_of is None, "retry has no prior attempt")
            previous = [] if prior is None else [*prior["history"], {k: v for k, v in prior.items() if k != "history"}]
            entry = {"version": 1, "key": key, "candidate": candidate, "scope": scope,
                     "attempt": len(previous) + 1, "owner": owner, "status": "running",
                     "evidence": None, "handover": None, "history": previous, "updated_ns": time.time_ns()}
            write_json(path, entry, before_replace=before_replace)
            return "acquired", entry

    @staticmethod
    def validate(entry, candidate, scope):
        fields(entry, "version key candidate scope attempt owner status evidence handover history updated_ns", "claim")
        require(entry["version"] == 1 and entry["candidate"] == candidate and entry["scope"] == scope
                and entry["key"] == execution_key(candidate, scope) and entry["status"] in
                ("running", "passed", "failed", "interrupted"), "invalid claim identity or status")
        require(type(entry["attempt"]) is int and isinstance(entry["history"], list)
                and entry["attempt"] == len(entry["history"]) + 1, "invalid claim history")

    def finish(self, candidate, scope, owner, attempt, status, evidence, *, verify, handover=None,
               before_replace=None):
        require(status in ("passed", "failed", "interrupted"), "invalid claim completion")
        require(digest(evidence), "completion requires evidence")
        require(verify is not None, "claim completion requires evidence validation")
        verify(evidence, status, handover)
        require(status == "passed" or digest(handover), "failed claim requires an independent retry decision")
        path = self.root / (execution_key(candidate, scope) + ".json")
        with lock(path.with_suffix(".lock"), nonblocking=before_replace is not None):
            entry = read_json(path)
            self.validate(entry, candidate, scope)
            require(entry["owner"] == owner and entry["attempt"] == attempt and entry["status"] == "running",
                    "stale or foreign claim completion")
            entry.update(status=status, evidence=evidence, handover=handover, updated_ns=time.time_ns())
            write_json(path, entry, before_replace=before_replace)
            return entry


def trigger_block(content):
    lines = content.splitlines()
    require(lines.count(b"on:") == 1, "workflow trigger form requires fresh inspection")
    start = lines.index(b"on:") + 1
    end = next((i for i in range(start, len(lines)) if lines[i] and not lines[i].startswith((b" ", b"#"))), len(lines))
    return [line for line in lines[start:end] if line]


def verify_engineering_triggers(repository, candidate):
    """The protected engineering ref can only carry the audited trigger changes."""
    if repository.identity != REPOSITORY_ID:
        return
    ref = candidate["commit"]
    baseline = repository.baseline
    changes = repository.git("diff", "--name-only", "-z", baseline, ref, "--", ".github/workflows")
    allowed = {b".github/workflows/" + name for name in (b"build.yml", b"android-ui.yml", b"atomic-verification.yml")}
    require(set(changes.split(b"\x00")) - {b""} <= allowed, "an unrelated workflow needs a fresh trigger audit")
    for name in ("android-ui.yml", "build.yml"):
        path = f".github/workflows/{name}"
        before = trigger_block(repository.git("show", f"{baseline}:{path}"))
        after = trigger_block(repository.git("show", f"{ref}:{path}"))
        require(before.count(b"  push:") == 1, "prior workflow push triggers require fresh inspection")
        position = before.index(b"  push:") + 1
        before.insert(position, b"    branches-ignore: ['engineering/atomic-release-harness']")
        require(after == before, f"{name} must explicitly exclude the engineering branch")
    dormant = ".github/workflows/atomic-verification.yml"
    require(repository.git("cat-file", "-t", f"{ref}:{dormant}") == b"blob\n", "reusable workflow missing")
    block = trigger_block(repository.git("show", f"{ref}:{dormant}"))
    require(block and [line for line in block if line.startswith(b"  ") and
            not line.startswith(b"   ")] == [b"  workflow_call:"], "atomic CI must be reusable only")


def update_engineering_ref(repository, candidate, expected, *, grant, inspected_workflows, dry_run=False):
    """Only creation or a proven fast-forward, with a server-side exact lease."""
    require(repository.candidate(candidate["commit"]) == candidate, "ref update candidate mismatch")
    grant_valid(grant, candidate)
    authorized(grant, "engineering_ref", 1, {})
    workflows = repository.git("ls-tree", "-r", candidate["commit"], "--", ".github/workflows")
    require(inspected_workflows == sha(workflows), "workflow trigger audit does not match the candidate")
    verify_engineering_triggers(repository, candidate)
    require(b"[skip ci]" in repository.git("show", "-s", "--format=%B", candidate["commit"]),
            "engineering ref updates require [skip ci] on the candidate")
    if expected is not None:
        require(oid(expected), "expected head must be a full Git object ID")
        repository.ancestor(expected, candidate["commit"])
    require(repository.git("remote", "get-url", "--push", "origin").decode().strip() == repository.origin,
            "unexpected push remote")
    command = ["git", "-c", "core.hooksPath=/dev/null", "-c", "credential.helper=!gh auth git-credential",
               "push", "--porcelain", "--atomic", f"--force-with-lease={OPERATIONS_BRANCH}:{expected or ''}"]
    if dry_run:
        command.append("--dry-run")
    env = {key: value for key, value in os.environ.items() if not key.startswith("GIT_")}
    env["GIT_TERMINAL_PROMPT"] = "0"
    result = checked([*command, "origin", f"{candidate['commit']}:{OPERATIONS_BRANCH}"],
                     cwd=repository.path, timeout=60, env=env)
    require(expected == candidate["commit"] or not any(line.startswith(b"=\t") for line in result.splitlines()),
            "engineering ref already advanced to the proposed revision; the expected head is stale")
    return result
