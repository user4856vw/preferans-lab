"""The superseded local POSIX protocol retained for its original regression controls only."""
from pathlib import Path
import re
import tempfile
import sys

from tools.release_engineering.checkpoint import reserve_operation
from tools.release_engineering.common import checked, digest, fields, lock, path_in, read_json, require, write_json
from tools.release_engineering.hosted_journal import SCOPES, SECONDS
from tools.release_engineering.operations import Claims, execution_key

LOCK_PROBE = """
import fcntl, sys
with open(sys.argv[1], 'a+b') as file:
    try:
        fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        sys.exit(0)
    sys.exit(1)
"""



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

    def save(self, lanes, *, check=None):
        write_json(self.path, {**self.identity, "lanes": lanes}, before_replace=check)

    def admit(self, verify_existing, *, check=None):
        with lock(self.path.with_suffix(".lock"), nonblocking=True):
            lanes = self.load()
            require(self.lane not in lanes and all(e["owner"] != self.owner for e in lanes.values()),
                    "hosted lane or run already reserved; use verified recovery")
            if self.lane != "primary":
                require(lanes.get("primary", {}).get("stage") == "passed", "controls require the completed primary claim")
            budget = reserve_operation(self.root / "budgets", self.grant, self.candidate, "remote_ci", SECONDS[self.lane],
                                       f"wp11/{self.candidate['commit']}/{self.lane}", before_replace=check)
            outcome, row = self.claims.acquire(self.candidate, self.scope, self.owner, max_attempts=1,
                                               validate_evidence=verify_existing, reuse_only=self.lane == "reuse", before_replace=check)
            expected = "reused" if self.lane == "reuse" else "acquired"
            require(outcome == expected, f"expected {expected} claim, observed {outcome}")
            if outcome == "reused":
                require(row["evidence"] == lanes["primary"]["evidence"], "primary and reused evidence differ")
            lanes[self.lane] = {"owner": self.owner, "stage": "reused" if outcome == "reused" else "admitted",
                                "evidence": row["evidence"], "seconds": SECONDS[self.lane]}
            self.save(lanes, check=check)
        return outcome, budget

    def running(self, *, check=None):
        self.transition("admitted", "executing", None, check=check)

    def complete(self, evidence, verify, *, check=None):
        self.claims.finish(self.candidate, self.scope, self.owner, 1, "passed", evidence,
                           verify=lambda value, _status, _handover: verify(value), before_replace=check)
        self.transition("executing", "passed", evidence, check=check)

    def transition(self, expected, state, evidence, *, check=None):
        with lock(self.path.with_suffix(".lock"), nonblocking=True):
            lanes = self.load()
            entry = lanes.get(self.lane, {})
            require(entry.get("owner") == self.owner and entry.get("stage") == expected,
                    "stale, duplicate or unadmitted hosted execution")
            entry.update(stage=state, evidence=evidence)
            self.save(lanes, check=check)


class ChildTestStorage(Campaign):
    """Runs the historic H02 child assertions against the frozen POSIX test protocol."""
    def __init__(self, context, candidate, grant, identity, check):
        from tools.release_engineering.common import file_sha
        super().__init__(Path(context["state"]), candidate, identity, file_sha(context["permit"]), grant)
        self.check = check

    def admit(self, verify):
        return super().admit(lambda value: verify(path_in(self.root, "results/" + value), value),
                             check=self.check)

    def running(self):
        super().running(check=self.check)

    def complete(self, location, evidence, _verify):
        from tools.release_engineering.common import file_sha, sync_dir
        destination = path_in(self.root, "results/" + evidence)
        destination.parent.mkdir(exist_ok=True)
        require(not destination.exists(), "CI result already published")
        self.check()
        location.rename(destination)
        sync_dir(destination.parent)
        sync_dir(location.parent)

        def verify(value):
            require(file_sha(destination / "execution.json") == value, "published execution hash differs")

        super().complete(evidence, verify, check=self.check)

    def failed(self):
        self.transition("executing", "failed", None)
