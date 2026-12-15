"""Append-only Git transactions for the manually authorized WP11 campaign."""
from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import time

from .checkpoint import authorized, grant_valid
from .common import Rejected, atomic_write, canonical, digest, fields, file_sha, oid, read_json, require, sha, unique_object

SECONDS = {"primary": 340 * 60, "reuse": 10 * 60, "fault": 10 * 60}
SCOPES = {"primary": "android-migration", "reuse": "android-migration", "fault": "fault"}
MAX_EVENTS = 10
ZERO = "0" * 40
EVENT = re.compile(rb"100644 blob ([0-9a-f]{40})\tevent\.json\0")
GUARD = b"""#!/bin/sh
set -eu
test "$1" = origin
read -r local_ref new ref old
test "$new" = "$JOURNAL_NEW"
test "$old" = "$JOURNAL_OLD"
test "$ref" = "$JOURNAL_REF"
test "$(date +%s)" -lt "$JOURNAL_DEADLINE"
! read -r extra
"""


def decode(raw):
    try:
        value = json.loads(raw, object_pairs_hook=unique_object)
        require(canonical(value) == raw, "noncanonical journal or service response")
        return value
    except (ValueError, UnicodeError) as exc:
        raise Rejected("malformed journal or service response") from exc


def journal_location(spec, candidate):
    fields(spec, "url ref", "campaign journal")
    require(isinstance(spec["url"], str)
            and re.fullmatch(r"https://github\.com/[A-Za-z0-9-]+/[A-Za-z0-9_.-]+\.git", spec["url"])
            and not spec["url"].lower().endswith("/preferans-lab.git")
            and spec["ref"] == "refs/heads/wp11/" + candidate["commit"],
            "use a dedicated GitHub journal repository and the candidate-specific ref")


class GitJournal:
    """A client uses a disposable bare repository. No runner-local state is authoritative."""
    def __init__(self, directory, url, ref, askpass=None, askpass_sha=None):
        self.directory, self.ref = Path(directory), ref
        self.askpass, self.askpass_sha = askpass, askpass_sha
        self.directory.mkdir(mode=0o700)
        self.env = {key: os.environ[key] for key in (
            "PATH", "HOME", "TMPDIR", "HTTPS_PROXY", "HTTP_PROXY", "NO_PROXY",
            "https_proxy", "http_proxy", "no_proxy", "SSL_CERT_FILE", "SSL_CERT_DIR") if key in os.environ}
        self.env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL="/dev/null", GIT_TERMINAL_PROMPT="0",
                        GIT_AUTHOR_NAME="WP11 journal", GIT_COMMITTER_NAME="WP11 journal",
                        GIT_AUTHOR_EMAIL="journal@preferans-lab.invalid",
                        GIT_COMMITTER_EMAIL="journal@preferans-lab.invalid",
                        LC_ALL="C")
        if askpass:
            self.env["GIT_ASKPASS"] = str(askpass)
        self.protocol = "file" if isinstance(url, Path) else "https"
        self.git("init", "--bare", "--object-format=sha1", "--template=")
        self.git("check-ref-format", ref)
        self.git("remote", "add", "origin", str(url))
        self.hooks = self.directory / "transaction-hooks"
        self.hooks.mkdir()
        atomic_write(self.hooks / "pre-push", GUARD)
        (self.hooks / "pre-push").chmod(0o700)

    def git(self, *args, data=None, env=None, timeout=15):
        if self.askpass:
            require(file_sha(self.askpass) == self.askpass_sha, "journal authentication executable changed")
        try:
            result = subprocess.run(
                ["prlimit", "--fsize=2097152:2097152", "--", "git", "-c", "fetch.unpackLimit=1",
                 "-c", "http.followRedirects=false", "-c", "protocol.allow=never",
                 "-c", f"protocol.{self.protocol}.allow=always",
                 "-C", str(self.directory), *args], input=data, capture_output=True, check=False,
                env=self.env if env is None else env, timeout=timeout)
        except (OSError, subprocess.TimeoutExpired) as exc:
            raise Rejected(f"journal Git {args[0]} unavailable or timed out") from exc
        require(result.returncode == 0, f"journal Git {args[0]} failed ({result.returncode})")
        return result.stdout

    def history(self):
        response = self.git("ls-remote", "--refs", "origin", self.ref)
        if not response:
            return []
        parts = response.decode("ascii", errors="replace").strip().split("\t")
        require(len(parts) == 2 and oid(parts[0]) and parts[1] == self.ref, "invalid journal ref observation")
        head = parts[0]
        self.git("fetch", "--no-tags", "--no-write-fetch-head", f"--depth={MAX_EVENTS}", "origin", head)
        chain = []
        while head:
            require(len(chain) < MAX_EVENTS and oid(head), "campaign journal exceeds its history bound")
            raw = self.git("cat-file", "commit", head)
            parents = [row[7:].decode("ascii", errors="replace") for row in raw.split(b"\n\n", 1)[0].splitlines()
                       if row.startswith(b"parent ")]
            require(len(parents) <= 1, "journal history contains a merge")
            entry = EVENT.fullmatch(self.git("ls-tree", "-z", head))
            require(entry is not None, "journal commit must contain just one event")
            blob = entry[1].decode()
            require(int(self.git("cat-file", "-s", blob)) <= 65536, "oversized journal event")
            chain.append((head, parents[0] if parents else None, decode(self.git("cat-file", "blob", blob))))
            head = parents[0] if parents else None
        return list(reversed(chain))

    def prepare(self, old, envelope):
        data = canonical(envelope)
        require(len(data) <= 65536, "oversized journal event")
        blob = self.git("hash-object", "-w", "--stdin", data=data).decode().strip()
        tree = self.git("mktree", data=f"100644 blob {blob}\tevent.json\n".encode()).decode().strip()
        parent = ["-p", old] if old else []
        new = self.git("commit-tree", tree, *parent, "-m", "WP11 journal transaction [skip ci]").decode().strip()
        parents = self.git("cat-file", "commit", new).split(b"\n\n", 1)[0].splitlines()
        require([row for row in parents if row.startswith(b"parent ")] == [f"parent {x}".encode() for x in parent[1:]],
                "journal update must be an exact fast-forward")
        return new

    def publish(self, old, new, deadline):
        env = {**self.env, "JOURNAL_NEW": new, "JOURNAL_OLD": old or ZERO, "JOURNAL_REF": self.ref,
               "JOURNAL_DEADLINE": str(deadline)}
        self.git("-c", f"core.hooksPath={self.hooks}", "push", "--atomic", "--no-follow-tags", "--porcelain",
                 "origin", f"{new}:{self.ref}", env=env,
                 timeout=max(1, min(15, deadline - int(time.time()))))


@dataclass
class Ledger:
    lanes: dict = field(default_factory=dict)
    reservations: dict = field(default_factory=dict)
    commits: dict = field(default_factory=dict)
    head: str | None = None


class JournalCampaign:
    def __init__(self, backend, candidate, permit, permit_sha, grant, identity, deadline, trust, sign, guard):
        grant_valid(grant, candidate)
        self.backend, self.candidate, self.permit, self.grant = backend, candidate, permit, grant
        self.info, self.deadline, self.trust, self.sign, self.guard = identity, deadline, trust, sign, guard
        self.lane, self.scope = identity["lane"], identity["scope"]
        self.owner = f"{identity['run_id']}/1"
        self.binding = {"candidate": candidate, "permit_sha256": permit_sha,
                        "authorization_sha256": sha(canonical(grant))}
        self.seen = None

    @staticmethod
    def validate_identity(identity):
        fields(identity, "run_id run_attempt job_id lane scope", "journal provider identity")
        require(all(type(identity[k]) is int and 0 < identity[k] < 10**20 for k in ("run_id", "job_id"))
                and type(identity["run_attempt"]) is int and identity["run_attempt"] == 1
                and isinstance(identity["lane"], str) and identity["lane"] in SECONDS
                and identity["scope"] == SCOPES[identity["lane"]], "invalid journal provider identity")

    def receipt(self, completion, envelope, now):
        record = self.trust.verify(envelope, "ci-observer")
        fields(record, "version binding identity completion manifest_sha256 execution_sha256 observed_at concluded_at conclusion",
               "independent primary completion")
        require(type(record["version"]) is int and record["version"] == 1 and record["binding"] == self.binding
                and record["completion"] == completion["commit"]
                and record["identity"] == completion["identity"]
                and record["manifest_sha256"] == completion["manifest"]
                and record["execution_sha256"] == completion["evidence"] and record["conclusion"] == "success"
                and type(record["concluded_at"]) is int and type(record["observed_at"]) is int
                and completion["at"] <= record["concluded_at"] < completion["deadline"]
                and record["concluded_at"] <= record["observed_at"] <= now,
                "independent provider success does not match committed primary evidence")

    @staticmethod
    def observation(trust, binding, store, identity, deadline, now, envelope):
        record = trust.verify(envelope, "ci-observer")
        fields(record, "version binding identity store deadline observed_at journal_head journal_verified "
                       "private_readback_verified registered_charge_usd", "hosted journal observation")
        require(type(record["version"]) is int and record["version"] == 2 and record["binding"] == binding
                and record["identity"] == identity and record["store"] == store and record["deadline"] == deadline
                and type(record["observed_at"]) is int and 0 <= now - record["observed_at"] <= 120
                and (record["journal_head"] is None or oid(record["journal_head"]))
                and record["journal_verified"] is True and record["private_readback_verified"] is True
                and type(record["registered_charge_usd"]) is int and record["registered_charge_usd"] == 0,
                "missing, stale or mismatched independent journal and provider observation")
        return record["journal_head"]

    def witnessed_head(self, envelope, at):
        return self.observation(self.trust, self.binding, self.permit["store"], self.info, self.deadline, at, envelope)

    def operation_id(self, identity, action):
        return sha(canonical({**self.binding, "identity": identity, "action": action}))

    def replay(self, chain, floor):
        state = Ledger()
        previous_time = self.permit["opens"]
        for commit, parent, envelope in chain:
            event = self.trust.verify(envelope, "hosted-journal-writer")
            fields(event, "version binding old identity operation nonce action at deadline budget evidence manifest receipt observer",
                   "journal event")
            require(type(event["version"]) is int and event["version"] == 1 and event["binding"] == self.binding
                    and event["old"] == parent == state.head, "journal event has another campaign or parent")
            info, action = event["identity"], event["action"]
            self.validate_identity(info)
            lane = info["lane"]
            require(action in ("admit", "supply", "device", "sign", "complete", "fail", "reuse"),
                    "unknown journal transition")
            operation = event["operation"]
            require(operation == self.operation_id(info, action) and operation not in state.commits
                    and isinstance(event["nonce"], str) and re.fullmatch(r"[0-9a-f]{32}", event["nonce"]),
                    "duplicate or invalid journal operation")
            at, deadline = event["at"], event["deadline"]
            require(type(at) is int and type(deadline) is int and previous_time <= at < deadline
                    <= min(self.permit["expires"], self.grant["expires_ns"] // 10**9)
                    and deadline - at <= SECONDS[lane] and at <= int(time.time()), "invalid journal transition clock")
            observed_head = self.observation(self.trust, self.binding, self.permit["store"], info, deadline, at,
                                             event["observer"])
            require(observed_head is None or observed_head in state.commits.values(),
                    "event refers to a missing or conflicting independently witnessed head")
            entry = state.lanes.get(lane)
            require((action in ("admit", "reuse")) == (entry is None), "duplicate or unadmitted hosted lane")
            evidence, manifest = event["evidence"], event["manifest"]
            require((digest(evidence) and digest(manifest)) if action in ("complete", "reuse")
                    else evidence is None and manifest is None, "invalid journal evidence binding")

            if entry is None:
                require((action == "reuse") == (lane == "reuse")
                        and all(e["identity"]["run_id"] != info["run_id"] and e["identity"]["job_id"] != info["job_id"]
                                for e in state.lanes.values()), "duplicate provider run or job")
                primary = state.lanes.get("primary")
                if lane != "primary":
                    require(primary and primary["stage"] == "published", "controls require the committed primary")
                    self.receipt(primary, event["receipt"], at)
                    if lane == "reuse":
                        require((evidence, manifest) == (primary["evidence"], primary["manifest"]),
                                "reused evidence differs from primary")
                else:
                    require(event["receipt"] is None, "unexpected completion attestation")
                operation_kind, seconds = "remote_ci", SECONDS[lane]
                state.lanes[lane] = {"identity": info, "deadline": deadline,
                                     "stage": "reused" if lane == "reuse" else "executing",
                                     "evidence": evidence, "manifest": manifest, "commit": commit, "at": at,
                                     "supplied": False, "device": False, "signed": False}
            else:
                require(entry["identity"] == info and entry["deadline"] == deadline
                        and entry["stage"] == "executing" and event["receipt"] is None,
                        "invalid owner, deadline or terminal journal transition")
                operation_kind, seconds = None, None
                if action in ("supply", "device", "sign"):
                    require(lane == "primary", "only primary may reserve build operations")
                    if action == "supply":
                        require(not entry["supplied"], "Android supply already reserved")
                        operation_kind, seconds = "local_verify", min(deadline - at, 240)
                        entry["supplied"] = True
                    elif action == "device":
                        require(entry["supplied"] and not entry["device"] and deadline - at >= 5400,
                                "device verification requires timely supply and one reservation")
                        operation_kind, seconds = "device_verify", 5400
                        entry["device"] = True
                    else:
                        require(entry["device"] and not entry["signed"] and deadline - at >= 2400,
                                "signing requires the one timely device reservation")
                        operation_kind, seconds = "signing", 2400
                        entry["signed"] = True
                elif action == "complete":
                    require(lane != "primary" or entry["signed"], "primary cannot complete without one signed pair")
                    entry.update(stage="published", evidence=evidence, manifest=manifest, commit=commit, at=at)
                else:
                    entry.update(stage="failed", commit=commit, at=at)
            if operation_kind:
                charge = authorized(self.grant, operation_kind, seconds, state.reservations, at * 10**9)
                require(event["budget"] == charge, "journal budget does not match its validated transition")
                state.reservations[operation] = charge
            else:
                require(event["budget"] is None, "unexpected journal budget change")
            state.commits[operation] = commit
            state.head = commit
            previous_time = at
        for anchor in (self.seen, floor):
            require(anchor is None or anchor in state.commits.values(), "journal rollback, fork or unavailable witnessed head")
        return state

    def read(self, floor):
        state = self.replay(self.backend.history(), floor)
        self.seen = state.head
        return state

    def transaction(self, state, action, *, evidence=None, manifest=None, receipt=None):
        observer = self.guard()
        at = int(time.time())
        floor = self.witnessed_head(observer, at)
        require(at < self.deadline, "hosted journal deadline exhausted before transaction")
        operation = self.operation_id(self.info, action)
        require(operation not in state.commits, "operation already committed; recover without running it again")
        require((action in ("admit", "reuse")) == (self.lane not in state.lanes),
                "duplicate or unadmitted hosted lane")
        charge = None
        allocation = {"admit": ("remote_ci", SECONDS[self.lane]), "reuse": ("remote_ci", SECONDS[self.lane]),
                      "supply": ("local_verify", min(self.deadline - at, 240)), "device": ("device_verify", 5400),
                      "sign": ("signing", 2400)}
        if action in allocation:
            kind, seconds = allocation[action]
            charge = authorized(self.grant, kind, seconds, state.reservations, at * 10**9)
        event = {"version": 1, "binding": self.binding, "old": state.head, "identity": self.info,
                 "operation": operation, "nonce": secrets.token_hex(16), "action": action, "at": at, "deadline": self.deadline,
                 "budget": charge, "evidence": evidence, "manifest": manifest, "receipt": receipt, "observer": observer}
        envelope = self.sign(event)
        require(self.trust.verify(envelope, "hosted-journal-writer") == event, "journal signer substituted the event")
        new = self.backend.prepare(state.head, envelope)
        chain = self.backend.history()
        require((chain[-1][0] if chain else None) == state.head, "journal head moved before publication")
        self.replay([*chain, (new, state.head, envelope)], floor)
        prepublish = self.witnessed_head(self.guard(), int(time.time()))
        require(prepublish is None or prepublish in state.commits.values(),
                "independent observation moved beyond the journal parent")
        require(int(time.time()) < self.deadline, "hosted journal deadline exhausted before publication")
        push_error = None
        try:
            self.backend.publish(state.head, new, self.deadline)
        except Rejected as exc:
            # Never push again. The server may have committed before the acknowledgment was lost.
            push_error = exc
        try:
            committed = self.read(floor)
        except Rejected as exc:
            raise Rejected(f"journal acknowledgment unresolved for operation {operation}: {exc}") from exc
        require(committed.commits.get(operation) == new,
                f"journal operation {operation} not confirmed at its exact commit; no retry ({push_error or 'ref differs'})")
        try:
            latest_floor = self.witnessed_head(self.guard(), int(time.time()))
            if latest_floor is not None and latest_floor not in committed.commits.values():
                committed = self.read(latest_floor)
                require(committed.commits.get(operation) == new, "operation missing from witnessed journal history")
            require(int(time.time()) < self.deadline, "hosted journal deadline exhausted after acknowledgment")
        except Rejected as exc:
            raise Rejected(f"journal operation {operation} retained at {new} without timely acknowledgment: {exc}") from exc
        if charge is None:
            return new
        return {**self.binding, "reference": self.grant["reference"], "request": operation, **charge}


class HostedCampaign:
    """Hosted controller adapter. Completed metadata is reusable only with independent final observation."""
    def __init__(self, journal, evidence, root, context):
        self.journal, self.evidence = journal, evidence
        self.root, self.context = root, context
        self.info, self.scope, self.owner = journal.info, journal.scope, journal.owner
        self.grant = journal.grant

    def read_current(self):
        floor = self.journal.witnessed_head(self.journal.guard(), int(time.time()))
        return self.journal.read(floor)

    def admit(self, verify):
        journal = self.journal
        state = self.read_current()
        lane = journal.lane
        require(lane not in state.lanes, "hosted lane already reserved; automatic re-execution is forbidden")
        receipt, value, manifest = None, None, None
        if lane != "primary":
            primary = state.lanes.get("primary")
            require(primary and primary["stage"] == "published", "controls require a committed primary")
            receipt = read_json(self.context["primary_receipt"])
            journal.receipt(primary, receipt, int(time.time()))
            if lane == "reuse":
                value, manifest = primary["evidence"], primary["manifest"]
                self.evidence.revalidate(manifest, primary["identity"], value, self.root, verify)
        action = "reuse" if lane == "reuse" else "admit"
        budget = journal.transaction(state, action, evidence=value, manifest=manifest, receipt=receipt)
        return "reused" if lane == "reuse" else "acquired", budget

    def running(self):
        # Admission already owns the claim and remote execution reservation in one commit.
        return self.journal.guard()

    def reserve(self, operation, watch):
        watch()
        return self.journal.transaction(self.read_current(), operation)

    def complete(self, location, execution_sha, verify):
        entry = self.read_current().lanes.get(self.journal.lane, {})
        require(entry.get("stage") == "executing" and entry["identity"] == self.info,
                "private completion requires the live journal owner")
        manifest = self.evidence.store_result(location, self.info, execution_sha, self.root, verify)
        return self.journal.transaction(self.read_current(), "complete", evidence=execution_sha, manifest=manifest)

    def failed(self):
        state = self.read_current()
        entry = state.lanes.get(self.journal.lane, {})
        if entry.get("stage") == "executing":
            self.journal.transaction(state, "fail")
