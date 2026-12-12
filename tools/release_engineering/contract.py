"""Frozen scope completeness and the independent, fail-closed acceptance gate."""
from pathlib import Path

from .common import canonical, digest, fields, file_sha, read_json, reference, require, sha, verified_file
from .evidence import verify_execution
from .migration_contract import MIGRATION_FILE, requirements, verify_matrix


PIN = "6e494b2372daea923a687af256c9057324e9bab568b3443db4822831eab807f0"
REQUIRED_IDS = {f"REL-{i:02}" for i in range(1, 13)} | {f"FI-{i:02}" for i in range(1, 17)}


class Contract:
    def __init__(self, path, *, trusted_pin=PIN):
        require(digest(trusted_pin) and file_sha(path) == PIN == trusted_pin,
                "acceptance contract differs from the authorized version")
        document = read_json(path)
        fields(document, "version requirements commands additional_checks", "normative acceptance contract")
        require(type(document["version"]) is int and document["version"] == 1, "unsupported acceptance version")
        self.items = self.index(document["requirements"])
        self.migration = requirements(Path(path).parents[2] / MIGRATION_FILE)
        self.commands = document["commands"]
        self.commands["migration-local"] = self.migration["local_scope"]["command"]
        self.scopes = {scope: set() for scope in self.commands}
        for item in self.items.values():
            fields(item, "id description implementation checks", "normative requirement")
            for scope, check in item["checks"].items():
                self.scopes[scope].update(check["tests"])
        for scope, ids in document["additional_checks"].items():
            self.scopes[scope].update(ids)
        self.scopes["migration-local"].update(self.migration["local_scope"]["ids"])
        require(all(self.scopes.values()), "contract defines an empty verification scope")

    @staticmethod
    def index(rows):
        require(isinstance(rows, list) and all(isinstance(row, dict) and isinstance(row.get("id"), str)
                for row in rows), "invalid acceptance inventory")
        requirements = {row["id"]: row for row in rows}
        require(len(rows) == len(REQUIRED_IDS) and set(requirements) == REQUIRED_IDS,
                "acceptance inventory must contain exactly REL-01..REL-12 and FI-01..FI-16")
        return requirements

    def inventory(self, path, repository=None, candidate=None):
        data = read_json(path)
        fields(data, "version requirements", "acceptance inventory")
        require(type(data["version"]) is int and data["version"] == 1, "unsupported inventory version")
        rows = self.index(data["requirements"])
        for key, row in rows.items():
            fields(row, "id description implementation checks state evidence limitations", f"inventory {key}")
            require({name: row[name] for name in self.items[key]} == self.items[key],
                    f"mandatory scope, description, references or tests changed for {key}")
            require(row["state"] in ("outstanding", "executed", "independently-verified")
                    and isinstance(row["limitations"], list) and isinstance(row["evidence"], list)
                    and all(isinstance(value, str) and value for value in row["limitations"]),
                    f"invalid acceptance state or references for {key}")
            if row["state"] == "independently-verified":
                require(not row["limitations"], f"unresolved limitations for {key}")
            if repository is not None:
                refs = [*row["implementation"], *(x["reference"] for x in row["checks"].values())]
                for path in set(refs):
                    require(repository.git("cat-file", "-t", f"{candidate['commit']}:{path}") == b"blob\n",
                            f"missing versioned implementation or test reference: {path}")
        return rows

    def test_source_pins(self, repository, candidate):
        sources = {check["reference"] for item in self.items.values() for check in item["checks"].values()}
        sources.update(command[1] for command in self.commands.values())
        sources.update(("release/atomic/graph-v1.json", MIGRATION_FILE, *self.migration["sources"]))
        library = repository.git("ls-tree", "-r", "--name-only", candidate["commit"], "--", "tools/release_engineering")
        sources.update(library.decode().splitlines())
        return {name: sha(repository.git("show", f"{candidate['commit']}:{name}")) for name in sorted(sources)}

    def verify_test_sources(self, repository, candidate, policy_pins):
        require(policy_pins == self.test_source_pins(repository, candidate),
                "mandatory test implementation differs from the independently pinned sources")

    def verified_scope(self, evidence_root, candidate, scope, trust, *, apk_sha256=None):
        root = Path(evidence_root) / scope
        execution = read_json(root / "execution.json")
        envelope = read_json(root / "attestation.json")
        signed = trust.verify(envelope, "producer:" + scope)
        fields(signed, "version candidate scope execution_sha256 contract_sha256 apk_sha256", "scope attestation")
        require(signed == {"version": 1, "candidate": candidate, "scope": scope, "contract_sha256": PIN,
                           "execution_sha256": file_sha(root / "execution.json"), "apk_sha256": apk_sha256},
                f"scope attestation differs from evidence or artifact: {scope}")
        verify_execution(root, execution, candidate, scope, self.commands[scope], self.scopes[scope])
        artifacts = {entry["path"]: entry for entry in execution["artifacts"]}
        if scope == "android-migration":
            require("migration-matrix.json" in artifacts, "genuine migration matrix evidence is missing")
            verify_matrix(read_json(verified_file(root, artifacts["migration-matrix.json"])), candidate, apk_sha256)
        if scope == "android-migration-fault":
            require("linked-matrix.json" in artifacts, "genuine deleted-session case is missing its matrix")
            original = self.verified_scope(evidence_root, candidate, "android-migration", trust, apk_sha256=apk_sha256)
            require(read_json(verified_file(root, artifacts["linked-matrix.json"])) == original,
                    "deleted-session evidence is unrelated to the independently verified matrix")
        return reference(evidence_root, f"{scope}/attestation.json")

    def accept(self, inventory, evidence_root, candidate, trust, review, apk_sha256):
        require(trust.contract_sha256 == PIN and digest(apk_sha256), "wrong independent trust pin or APK identity")
        require(all(item["state"] == "independently-verified" for item in inventory.values()),
                "acceptance blocked by outstanding or unreviewed mandatory requirements")
        android_scopes = {"signed-apk", "android", "android-migration", "android-migration-fault", "physical"}
        proven = {scope: self.verified_scope(evidence_root, candidate, scope, trust,
                                            apk_sha256=apk_sha256 if scope in android_scopes else None)
                  for scope in sorted(self.scopes)}
        for key, row in inventory.items():
            expected = [proven[scope] for scope in sorted(row["checks"])]
            require(row["evidence"] == expected, f"missing or substituted inventory evidence for {key}")
        statement = trust.verify(review, "independent-reviewer")
        require(statement == {"version": 1, "decision": "accept", "candidate": candidate,
                              "contract_sha256": PIN, "apk_sha256": apk_sha256,
                              "inventory_sha256": sha(canonical(inventory)),
                              "scopes": proven}, "independent review does not cover the complete evidence")
        return {"decision": "accepted", "candidate": candidate, "apk_sha256": apk_sha256,
                "contract_sha256": PIN, "reviewer": review["key_id"]}
