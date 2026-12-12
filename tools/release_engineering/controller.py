"""Deterministic orchestration for the existing release guard."""
from contextlib import nullcontext
from graphlib import CycleError, TopologicalSorter
import os
from pathlib import Path
import tempfile
import time

from .artifact import expected_product, verify_manifest, verify_tested_apk
from .checkpoint import Checkpoint, LOCAL_OPERATIONS, RECOVERY, TERMINAL, authorized, grant_valid
from .common import (Rejected, Unavailable, atomic_write, canonical, fields, file_sha, read_json,
                     reference, require, sha, sync_dir, verified_file, write_json)
from .contract import Contract, PIN
from .evidence import Trust, environment
from .operations import qualify
from .supervision import worker_heartbeat


STAGES = ("qualification", "implementation", "readiness", "build", "artifact", "device", "delivery")
STAGE_OPERATIONS = ("local_verify", "local_verify", "local_verify", "artifact_import",
                    "local_verify", "device_verify", "local_handoff")
BUDGET = dict(zip(STAGES, (15, 60, 90, 60, 60, 30, 60)))


def stage_order(graph):
    require(isinstance(graph, dict) and graph.keys() == set(STAGES), "missing or unknown release stage")
    for stage, prerequisites in graph.items():
        require(isinstance(prerequisites, list) and all(x in STAGES for x in prerequisites)
                and len(set(prerequisites)) == len(prerequisites), f"invalid prerequisites for {stage}")
    try:
        ordered = tuple(TopologicalSorter(graph).static_order())
    except CycleError as exc:
        raise Rejected(f"circular stage dependency: {exc.args[1]}") from exc
    require(ordered == STAGES and not graph[STAGES[0]] and all(
        STAGES[i - 1] in graph[stage] for i, stage in enumerate(STAGES) if i), "release prerequisites were weakened")
    return ordered


def rehearsal_grant(candidate):
    """The explicit local-only permission conveyed by the rehearse entry point."""
    return {"version": 1, "candidate": candidate, "issued_by": "local operator",
            "reference": "explicit non-publishing release rehearsal",
            "expires_ns": time.time_ns() + 24 * 3600 * 10**9,
            "limits": {operation: {"attempts": 10, "seconds": 900} for operation in LOCAL_OPERATIONS
                       if operation != "dependency_network"}}


class Controller:
    def __init__(self, repository, candidate, graph, workspace, mode, grant, inputs):
        self.stages = stage_order(graph)
        self.repository, self.candidate, self.mode = repository, candidate, mode
        self.workspace = Path(workspace).resolve()
        require(not self.workspace.is_relative_to(repository.path), "release workspace must be outside source")
        require(mode in ("rehearsal", "release"), "unknown controller mode")
        self.execution_inputs = sha(canonical(inputs))
        grant_valid(grant, candidate)
        self.grant = grant
        self.store = Checkpoint(self.workspace / "checkpoint.json", self.stages, sha(canonical(graph)))

    def run(self, driver, *, after_stage=None, heartbeat=False):
        with self.store.locked():
            state = (self.store.load() if self.store.path.exists() else
                     self.store.initialize(self.candidate, self.mode, self.grant, self.execution_inputs))
            require((state["candidate"], state["mode"], state["inputs"], state["authorization"]) ==
                    (self.candidate, self.mode, self.execution_inputs, self.grant), "checkpoint belongs to another execution")
            if state["stage"] == "failure":
                return state
            monitor = worker_heartbeat(
                self.workspace / "heartbeat.json", self.candidate, state["execution"]
            ) if heartbeat and state["stage"] not in TERMINAL else nullcontext()
            with monitor:
                try:
                    for stage in self.stages:
                        if stage in state["completed"]:
                            self.read_stage(state, driver, stage, state["completed"][stage])
                    while state["stage"] not in TERMINAL:
                        stage = state["stage"]
                        relative = f"stages/{stage}.json"
                        path = self.workspace / relative
                        recovering = state["inflight"] == stage
                        if recovering and path.is_file():
                            self.read_stage(state, driver, stage, reference(self.workspace, relative))
                        else:
                            attempt = state["retries"].get(stage, 0) + int(recovering)
                            require(attempt <= 1, f"interrupted stage exhausted recovery budget: {stage}")
                            if recovering:
                                state["retries"][stage] = attempt
                            operation = STAGE_OPERATIONS[self.stages.index(stage)]
                            reservation = f"{stage}:{attempt}"
                            state["reservations"][reservation] = authorized(
                                self.grant, operation, BUDGET[stage], state["reservations"])
                            state["inflight"] = stage
                            self.store.save(state)
                            started = time.monotonic_ns()
                            result = driver.execute(stage, state)
                            require(time.monotonic_ns() - started <= BUDGET[stage] * 10**9,
                                    f"stage exceeded its reserved execution time: {stage}")
                            write_json(path, {"version": 1, "execution": state["execution"], "candidate": self.candidate,
                                              "stage": stage, "mode": self.mode, "result": result})
                            self.read_stage(state, driver, stage, reference(self.workspace, relative))
                        if after_stage is not None:
                            after_stage(stage)
                        state["completed"][stage] = state["evidence"][stage] = reference(self.workspace, relative)
                        state["outstanding"].pop(0)
                        state.update(stage=state["outstanding"][0] if state["outstanding"] else "success", inflight=None)
                        self.store.save(state)
                except (OSError, Rejected) as exc:
                    self.store.fail(state, {"stage": state["stage"], "kind": "infrastructure" if
                                           isinstance(exc, (OSError, Unavailable)) else "validation", "error": str(exc)},
                                    RECOVERY + " Open a successor execution with a corrected input or approach.")
            return state

    def read_stage(self, state, driver, stage, ref):
        require(ref["path"] == f"stages/{stage}.json", "scope evidence points to another stage")
        record = read_json(verified_file(self.workspace, ref))
        fields(record, "version execution candidate stage mode result", "stage receipt")
        require((record["version"], record["execution"], record["candidate"], record["stage"], record["mode"]) ==
                (1, state["execution"], self.candidate, stage, self.mode), "unrelated stage receipt")
        driver.verify(stage, record["result"])


class ReleaseInputs:
    def __init__(self, repository, candidate, workspace, grant, *, context=None):
        self.repository, self.candidate, self.grant = repository, candidate, grant
        self.workspace = Path(workspace)
        self.context = context
        self.release = context is not None
        if self.release:
            fields(context, "root trust manifest inventory review", "release input plan")
            self.input_root = Path(context["root"]).resolve()
            self.trust = Trust(read_json(context["trust"]))
            self.contract = Contract(repository.path / "release/atomic/contract-v1.json",
                                     trusted_pin=self.trust.contract_sha256)
        self.patch = self.workspace / "implementation.patch"

    def execute(self, stage, state):
        if stage == "qualification":
            self.repository.checkout(self.candidate)
            if self.release:
                expected_product(self.repository, self.candidate)
            return qualify(self.repository, self.candidate, self.workspace, self.grant,
                           tools=("git", "python3", "openssl") if self.release else ("git", "python3"),
                           min_free=(512 if self.release else 64) * 1024**2)
        if stage == "implementation":
            impl = self.repository.implementation(self.candidate)
            atomic_write(self.patch, self.repository.patch(impl["baseline"], self.candidate["commit"]))
            return impl
        if stage == "readiness":
            if self.release:
                return self.scopes("fault", "native", "host-dependencies", "migration-local", "android-dependencies")
            self.repository.git("fsck", "--no-reflogs", self.candidate["commit"])
            return {"git_fsck": 0, "source": self.candidate, "environment": environment()}
        if stage == "build":
            if self.release:
                return self.release_apk()[0]
            archive = self.repository.git("archive", "--format=tar", "--prefix=preferans-lab/",
                                          self.candidate["commit"])
            atomic_write(self.workspace / "rehearsal.tar", archive)
            return reference(self.workspace, "rehearsal.tar")
        if stage == "artifact":
            if self.release:
                result = self.scopes("signed-apk", "android", "android-migration", "android-migration-fault",
                                     artifact_bound=True)
                self.installed()
                return result
            return {"transport_sha256": file_sha(self.workspace / "rehearsal.tar")}
        if stage == "device":
            if self.release:
                return self.scopes("physical", artifact_bound=True)
            data = (self.workspace / "rehearsal.tar").read_bytes()
            atomic_write(self.workspace / "rehearsal-device" / "package.tar", data)
            return reference(self.workspace, "rehearsal-device/package.tar")
        if stage == "delivery":
            if self.release:
                acceptance, path = self.accepted()
                return {"acceptance": acceptance, "handoff": self.deliver(path, "preferans-lab.apk", acceptance["apk_sha256"])}
            source = self.workspace / "rehearsal.tar"
            return {"mode": "rehearsal", "handoff": self.deliver(source, "package.tar", file_sha(source))}
        raise Rejected(f"unknown stage: {stage}")

    def verify(self, stage, result):
        if stage == "qualification":
            self.repository.checkout(self.candidate)
            require(result["candidate"] == self.candidate and result["authorization"] == self.grant["reference"],
                    "qualification receipt differs from authorization")
        elif stage == "implementation":
            self.repository.verify_implementation(self.candidate, result, self.patch.read_bytes())
        elif stage == "readiness":
            if self.release:
                require(result == self.scopes("fault", "native", "host-dependencies", "migration-local", "android-dependencies"),
                        "readiness evidence changed")
            else:
                require(result["git_fsck"] == 0 and result["source"] == self.candidate, "invalid rehearsal verification")
                self.repository.git("fsck", "--no-reflogs", self.candidate["commit"])
        elif stage == "build":
            if self.release:
                require(result == self.release_apk()[0], "artifact intake receipt changed")
            else:
                verified_file(self.workspace, result)
                require(result["path"] == "rehearsal.tar" and result["sha256"] == sha(self.repository.git(
                    "archive", "--format=tar", "--prefix=preferans-lab/", self.candidate["commit"])),
                    "rehearsal transport archive differs from Git")
        elif stage == "artifact":
            if self.release:
                require(result == self.scopes("signed-apk", "android", "android-migration", "android-migration-fault",
                                              artifact_bound=True), "artifact test evidence changed")
                self.installed()
            else:
                require(result == {"transport_sha256": file_sha(self.workspace / "rehearsal.tar")},
                        "rehearsal artifact changed")
        elif stage == "device":
            if self.release:
                require(result == self.scopes("physical", artifact_bound=True), "physical-device evidence changed")
            else:
                verified_file(self.workspace, result)
                require(result["path"] == "rehearsal-device/package.tar"
                        and result["sha256"] == file_sha(self.workspace / "rehearsal.tar"), "rehearsal copy differs")
        elif stage == "delivery":
            if self.release:
                acceptance, source = self.accepted()
                require(result["acceptance"] == acceptance and result["handoff"]["path"] == "handoff/preferans-lab.apk",
                        "delivery receipt changed")
            else:
                require(result["mode"] == "rehearsal" and result["handoff"]["path"] == "handoff/package.tar",
                        "unexpected rehearsal delivery")
                source = self.workspace / "rehearsal.tar"
            destination = verified_file(self.workspace, result["handoff"])
            require(file_sha(destination) == file_sha(source), "delivery substitution detected")

    def release_apk(self):
        return verify_manifest(self.repository, self.candidate, self.input_root, read_json(self.context["manifest"]),
                               self.trust)

    def scopes(self, *scopes, artifact_bound=False):
        apk = self.release_apk()[0]["sha256"] if artifact_bound else None
        return {scope: self.contract.verified_scope(self.input_root, self.candidate, scope, self.trust,
                                                   apk_sha256=apk) for scope in scopes}

    def installed(self):
        record = read_json(self.input_root / "android" / "execution.json")
        files = [entry for entry in record["artifacts"] if entry["path"] == "installed.json"]
        require(len(files) == 1, "installed APK measurement missing")
        measured = read_json(verified_file(self.input_root / "android", files[0]))
        fields(measured, "candidate installed", "Android installation measurements")
        require(measured["candidate"] == self.candidate, "Android tested another source revision")
        verify_tested_apk(self.release_apk()[0], measured["installed"])

    def accepted(self):
        rows = self.contract.inventory(self.context["inventory"], self.repository, self.candidate)
        self.contract.verify_test_sources(self.repository, self.candidate, self.trust.test_sources)
        apk, path = self.release_apk()
        result = self.contract.accept(rows, self.input_root, self.candidate, self.trust,
                                      read_json(self.context["review"]), apk["sha256"])
        return result, path

    def deliver(self, path, name, expected):
        path = Path(path)
        require(file_sha(path) == expected, "source bytes differ from the authorized delivery artifact")
        destination = self.workspace / "handoff" / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        if not destination.exists():
            with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
                staged = Path(temp) / name
                atomic_write(staged, path.read_bytes())
                require(expected == file_sha(staged), "artifact changed during delivery")
                try:
                    os.link(staged, destination)
                except FileExistsError:
                    pass
                sync_dir(destination.parent)
        result = reference(self.workspace, f"handoff/{name}")
        require(result["sha256"] == expected, "existing delivery artifact differs from approved bytes")
        return result
