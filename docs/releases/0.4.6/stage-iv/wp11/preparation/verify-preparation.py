#!/usr/bin/env python3
"""Check exact WP11-A source, retained test identities and offline evidence."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

root, source = map(Path, sys.argv[1:])
BASE = "91aab1b605b221c92c242e310761491528819fe8"
SPEC = "c4914adc129b7557c0fe7560dffd2a5c4e7ae522"
SOURCE = {"commit": "db96bb2a084e715afbe1a263c5b78fd7e8993c95",
          "tree": "de8b5075ad33b622888d0a1ee076baaa5e0d2a7d"}
PREVIOUS = "docs/releases/0.4.6/stage-iv/wp10/corrections/final"
ADDED_DEVICE = {
    "MigrationSessionTest#prepare045UpgradeData",
    "MigrationSessionTest#verify045ArchiveAfterUpgrade",
    "StageFourDeviceTest#adaptRealSettlementsForLegacyRetirementFault",
    "StageFourDeviceTest#terminateAtRetirementCommitBoundary",
    "StageFourDeviceTest#recoverRetirementInFreshProcess",
    "StageFourDeviceTest#rejectConflictingBatchOnDevice",
    "StageFourDeviceTest#localizedStatisticsRemainReachableAfterRotation",
    "StageFourDeviceTest#recoverPublishedResearchDealAndBlockIncompatibleContinuation",
}


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def git(*args):
    return subprocess.check_output(("git", "-C", str(source), *args))


def read(path):
    return json.loads((root / path).read_bytes())


def digest(path):
    with (root / path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def inventory(items):
    result = set(items)
    require(len(items) == len(result) and bool(result), "Empty or duplicate verification inventory")
    return result


def source_match(candidate):
    return all(candidate[key] == value for key, value in SOURCE.items())


require(git("rev-parse", "HEAD", "HEAD^{tree}").decode().splitlines() == list(SOURCE.values()) and
        not git("status", "--porcelain", "--ignored"), "The verified source must be the exact clean worktree")
git("merge-base", "--is-ancestor", BASE, SOURCE["commit"])
git("merge-base", "--is-ancestor", SPEC, SOURCE["commit"])
require(not git("diff", "--name-only", BASE, "HEAD", "--", "app/src/main", "app/build.gradle", "src", "vendor", ".github",
                "release/atomic/contract-v1.json", "release/atomic/acceptance-v1.json",
                "release/atomic/migration/requirements-v1.json", "tests/host-verification/dependencies.sha256"),
        "Production, workflow or frozen contracts changed in the preparation source")
require(git("show", f"{SPEC}:docs/releases/0.4.6-engineering-specification.md") ==
        (source / "docs/releases/0.4.6-engineering-specification.md").read_bytes(), "Specification bytes changed")
old = json.loads(git("show", f"{BASE}:{PREVIOUS}/INVENTORY.json"))
require(git("hash-object", "tests/host-verification/OtkStageFourArchiveProbe.java").decode().strip() ==
        "a10b38a5f254f87fa4d5800f8ed8ee9127819b63", "Immutable reviewer probe changed")

processes = {}
for name, exit_code, exact in (
    ("local", 0, True), ("research", 0, True), ("parity", 0, True), ("units", 0, True),
    ("atomic-denied", 1, True), ("device-denied", 1, True),
    ("initial-local", 1, False), ("initial-parity", 1, False),
):
    stem = f"raw/process/{name}"
    status, plan = read(f"{stem}/status.json"), read(f"{stem}/plan.json")
    require(status["exit_status"] == exit_code and status["candidate"] == plan["candidate"] and
            status["state"] == ("success" if exit_code == 0 else "process-failed") and
            (source_match(status["candidate"]) if exact else status["candidate"]["commit"] ==
             "f9efe94bf1eb259a5ff6de43a39c8e0dc4df7e85"), f"Invalid execution record: {name}")
    processes[name] = {**status, "plan": f"{stem}/plan.json", "argv": plan["argv"], "environment": plan["environment"],
                       "timeout_seconds": plan["timeout"], "cwd": plan["cwd"],
                       "stdout_sha256": digest(f"{stem}/stdout.log"), "stderr_sha256": digest(f"{stem}/stderr.log")}
require("StageFourDeviceTest.java" in (root / "raw/initial/local-discovery-error.log").read_text(),
        "Original discovery failure was not preserved")
require("invalid or unavailable JSON" in (root / "raw/process/atomic-denied/stderr.log").read_text() and
        (root / "raw/process/device-denied/stderr.log").read_text().strip() == "'authorization'",
        "Missing external acceptance or device grant did not fail closed")

scopes = {}
generated = {row["path"]: row for row in read("raw/local/generated-artifacts.json")}
for scope in ("fault", "native", "host-dependencies", "migration-local", "rehearsal"):
    stem = f"raw/local/{scope}"
    execution = read(f"{stem}/execution.json")
    outcome = read(f"{stem}/results.json")["tests"]
    require(source_match(execution["candidate"]) and execution["exit_status"] == 0 and outcome and
            all(row["status"] == "pass" for row in outcome.values()), f"Incomplete local scope: {scope}")
    for artifact in execution["artifacts"]:
        entry = f"{scope}/{artifact['path']}"
        local_file = root / "raw/local" / entry
        observed = {"sha256": digest("raw/local/" + entry), "bytes": local_file.stat().st_size} if local_file.is_file() else generated.get(entry, {})
        require(observed.get("sha256") == artifact["sha256"] and observed.get("bytes") == artifact["size"],
                f"Artifact does not match the execution record: {entry}")
    scopes[scope] = {"execution": f"{stem}/execution.json", "results": f"{stem}/results.json",
                     "resources": execution["resources"], "elapsed_ns": execution["elapsed_ns"], "ids": sorted(outcome)}

controller = inventory(list(read("raw/local/fault/results.json")["tests"]))
require(controller == set(old["controller_fault_ids"]) and len(controller) == 23, "Controller inventory changed")
nodes = ET.parse(root / "raw/local/native/ctest.xml").findall(".//testcase")
native = inventory([node.attrib["name"] for node in nodes])
require(native == set(old["native_ids"]) and len(native) == 57 and
        all(all(child.tag in {"properties", "system-out", "system-err"} for child in node) for node in nodes),
        "Native inventory changed or includes an unsuccessful execution")
host = read("raw/local/migration-local/test-inventory.json")
require(host.keys() == old["host_lanes"].keys() and all(inventory(rows) == set(old["host_lanes"][lane])
        for lane, rows in host.items()) and sum(map(len, host.values())) == 166, "Host inventory changed")
for lane, count in (("robolectric", 150), ("jvm", 8)):
    result = (root / f"raw/local/migration-local/{lane}.log").read_text()
    for event in ("DISCOVERED", "TEST", "PASSED"):
        ids = inventory(re.findall(rf"^HOST_{event} org\.preferanslab\.(\S+)$", result, re.M))
        require(ids == set(host[lane]) and len(ids) == count, f"Unverified {lane} test result")
    require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)", result, re.M), f"Incomplete {lane} execution")

device = inventory((root / "raw/local/migration-local/discovery.txt").read_text().splitlines())
baseline_device = set(old["android_discovered_ids"])
added = {"org.preferanslab." + identity for identity in ADDED_DEVICE}
require(len(baseline_device) == 44 and len(device) == 52 and device == baseline_device | added,
        "Android suite lost a previous method or added an unreviewed case")
android = {"retained": sorted(baseline_device), "added": sorted(added), "compiled_and_discovered": sorted(device),
           "executed": [], "skipped": [], "status": "NOT RUN", "scope": "Java and reflection discovery on the host"}
require(read("ANDROID-INVENTORY.json") == android, "Checked device schedule inventory differs")

unit_log = (root / "raw/process/units/stderr.log").read_text()
units = inventory(re.findall(r"^(test_\w+)\s+\([^)]+\) \.\.\. ok$", unit_log, re.M))
require(len(units) == 4 and "Ran 4 tests" in unit_log and unit_log.rstrip().endswith("OK"), "Offline WP11 controls missing")
deps = (root / "raw/intake/dependencies-before.log").read_bytes()
require(deps == (root / "raw/intake/dependencies-after.log").read_bytes() and
        len(deps.splitlines()) == 54 and all(row.endswith(b": OK") for row in deps.splitlines()),
        "Pinned cache results differ")
rehearsal = read("raw/local/rehearsal/results.json")["tests"]["local-release-rehearsal"]["details"]
require(len(rehearsal) == 7, "Seven-stage rehearsal is incomplete")

research = read("raw/research/results.json")["cases"]
research_ids = inventory([row["id"] for row in research if not row["id"].endswith(("-build", "-configure", "-compile"))])
require(len(research) == 59 and all(row["exit_status"] == 0 for row in research) and
        research_ids == set(old["research_executed_ids"]) and len(research_ids) == 30, "Research inventory changed")
for path, expected in old["corpus_file_sha256"].items():
    require(hashlib.sha256((source / path).read_bytes()).hexdigest() == expected, f"Corpus bytes differ: {path}")
require(len(inventory(old["registered_corpus_ids"])) == 331 and len(inventory(old["playable_catalogue_ids"])) == 164 and
        all(item not in old["playable_catalogue_ids"] for item in old["source_only_exercises"]), "Corpus counts or source-only status changed")

parity = []
for line in (root / "raw/parity/history.log").read_text().splitlines():
    if line.startswith("{"):
        row = json.loads(line)
        if "fixture" not in row:
            require(row["baseline"]["exit"] == row["candidate"]["exit"] == 0 and
                    row["baseline"]["stdout"] == row["candidate"]["stdout"], "Historical parity difference")
            parity.append(row["sha256"])
require(len(parity) == 12, "Historical parity fixture count differs")
oracle = read("raw/parity/native-oracles.json")
require(len(oracle) == 909 and all(row["result"] == "pass" for row in oracle), "Native oracle case failed")
pairs = (root / "raw/local/migration-local/paired-oracle.log").read_text()
require("12 legal replays" in pairs and "36 exact move estimates" in pairs, "Paired oracle evidence incomplete")
mutations = read("raw/parity/mutations/summary.json")
detectors = (root / "raw/parity/mutations.log").read_text().count("defective implementation detected")
require(detectors == 8 and len(mutations["native"]) == 5 and len(mutations["jvm"]) == 3, "Missing mutation detector")

predecessor = read("raw/intake/predecessor-verified.json")
require(predecessor["identity"] == {
    "sha256": "ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca",
    "application_id": "org.preferanslab", "version_code": 12, "version_name": "0.4.5",
    "certificate": "AC5CF8ECDF5E6078E1C3628739F2268A59D447298235E9C410200FA32BC0DBE0",
}, "Signed predecessor proof differs")
artifact = next(item for item in read("raw/intake/predecessor-github-artifacts.json") if item["id"] == 16678323715)
require(artifact["workflow_run"]["head_sha"] == predecessor["source"]["commit"] and not artifact["expired"] and
        artifact["digest"] == "sha256:ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0",
        "Historical predecessor retrieval identity differs")
seals = read("raw/intake/historical-seals.json")
require(len(seals) == 9 and sum(row["files_verified"] for row in seals) == 5692, "Historical evidence seal count differs")
for row in seals:
    actual = hashlib.sha256(git("show", f"{row['commit']}:{row['path']}/SHA256SUMS")).hexdigest()
    require(actual == row["seal_sha256"], "Historical seal binding differs")

print(json.dumps({
    "schema": "preferans.wp11.preparation-verification/1",
    "request": "OTK-WP10-ACCEPT-003",
    "wp10_accepted_source": "44ffadc1e81047adb1861de376a842869851b926",
    "wp10_accepted_evidence": BASE,
    "status": "preparation_locally_verified",
    "source": SOURCE, "specification_commit": SPEC,
    "registered": {"passed": len(native) + len(controller) + sum(map(len, host.values())),
                   "failed": 0, "skipped": 0, "undiscovered": 0, "native": sorted(native),
                   "controller": sorted(controller), "host": host},
    "wp11_offline_units": sorted(units), "android": android, "signed_predecessor": predecessor,
    "local_scopes": scopes, "dependencies_verified": 54, "rehearsal_stages": rehearsal,
    "retained": {"research_ids": sorted(research_ids), "registered_corpus": 331, "playable": 164,
                 "source_only": old["source_only_exercises"], "historical_parity_digests": parity,
                 "native_oracles": dict(Counter(row["group"] for row in oracle)),
                 "paired_replays": 12, "paired_estimates": 36, "mutation_detectors": 8, "historical_seals": seals},
    "processes": processes, "independent_full_host_execution": "NOT RUN",
    "signed_candidate_verified": False, "device_execution_authorized": False,
    "hosted_ci_authorized": False, "release_authorized": False,
}, indent=2, ensure_ascii=False))
