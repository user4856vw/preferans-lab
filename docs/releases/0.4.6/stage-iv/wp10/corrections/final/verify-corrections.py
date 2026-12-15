#!/usr/bin/env python3
"""Check sealed WP10 corrective results against the expected inventories."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

root, original = map(Path, sys.argv[1:])
candidate = {"commit": "44ffadc1e81047adb1861de376a842869851b926",
             "tree": "b0e555cc92feec4912de29b6a10f554ce96be93c"}
baseline = {"commit": "03f2d3c70e1a0f25a5eee8419a7ea16ab06a750a",
            "tree": "9ae9a291f76a1b07cc68bb9006d6b0d31a330a01"}
probe_hash = "ca5a3c904733307f2438b5fbbd2491907025199efde6de9c2cd4927b6a2f37cb"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def read(path):
    return json.loads((root / path).read_bytes())


def log(path):
    return (root / path).read_text()


def digest(path):
    with (root / path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def host_events(output, event):
    identities = re.findall(rf"^HOST_{event} org\.preferanslab\.(\S+)$", output, re.M)
    require(len(identities) == len(set(identities)), f"Duplicate host events: {event}")
    return set(identities)


def validate_process(name, expected_exit, source=candidate):
    prefix = f"raw/process/{name}"
    status, plan = read(f"{prefix}/status.json"), read(f"{prefix}/plan.json")
    require(status["exit_status"] == expected_exit and status["candidate"] == plan["candidate"],
            f"Missing or mismatched process exit: {name}")
    require(status["state"] == ("success" if expected_exit == 0 else "process-failed"),
            f"Incorrect process terminal state: {name}")
    require(all(status["candidate"][k] == v for k, v in source.items()), f"Unrelated source: {name}")
    return {"candidate": status["candidate"], "exit_status": expected_exit, "elapsed_ns": status["elapsed_ns"],
            "pid": status["pid"], "supervisor": status["supervisor"], "command": plan["argv"], "cwd": plan["cwd"],
            "environment": plan["environment"], "timeout_seconds": plan["timeout"], "plan": f"{prefix}/plan.json",
            "output": {f"{prefix}/{name}": digest(f"{prefix}/{name}") for name in ("stdout.log", "stderr.log")}}


processes = {label: validate_process(label, 0) for label in (
    "final-local", "final-research", "final-supplemental", "final-retained", "final-phase",
    "target-corrected", "retirement-corrected",
)}
for label, source in (
    ("target-initial", {"commit": "9f50e3b62a12105e99ffe91deb740bac385a6385",
                        "tree": "d47a611b8180dd8b8c23d84edd5f6b8688db696b"}),
    ("target-second", {"commit": "f52d76c14d857dc9910c56f42d2b833cee9cfd94",
                       "tree": "224a4723172ab9ca3a99728365a491026cd19389"}),
    ("original-on-corrected", candidate),
    ("retirement-first", candidate),
):
    processes[label] = validate_process(label, 1, source)

prior = json.loads((original / "verification.json").read_bytes())
require(prior["source"] == baseline and prior["baseline"]["status"]["exit_status"] == 1 and
        prior["retained"]["status"]["exit_status"] == 0 and len(prior["retained"]["events"]["PASSED"]) == 21,
        "Original baseline or control execution differs")
probe = original / "inputs/OtkWp10InterimBaselineProbe.java"
require(hashlib.sha256(probe.read_bytes()).hexdigest() == prior["probe_source_sha256"] == probe_hash,
        "Original probe changed bytes")
orig_out = (original / "proc-baseline/stdout.log").read_text()
require(hashlib.sha256(orig_out.encode()).hexdigest() == prior["baseline"]["stdout_sha256"],
        "Original failure output changed bytes")
corrected_out = log("raw/process/original-on-corrected/stdout.log")
discovered = host_events(orig_out, "DISCOVERED")
require(len(discovered) == 5 and probe_hash in corrected_out and
        all(host_events(output, event) == discovered for output in (orig_out, corrected_out)
            for event in ("DISCOVERED", "TEST")), "The immutable five cases did not execute on both sources")
r01_methods = {identity for identity in discovered if "#r01" in identity}
r02_methods = discovered - r01_methods
new_conflict = "OtkWp10InterimBaselineProbe#r02ConflictingFreshDuplicateRejectsWholeTransaction"
require(len(r01_methods) == 2 and len(r02_methods) == 3 and new_conflict in r02_methods and
        host_events(orig_out, "FAILED") == r01_methods | {new_conflict} and
        host_events(orig_out, "PASSED") == r02_methods - {new_conflict} and
        host_events(corrected_out, "FAILED") == r01_methods and host_events(corrected_out, "PASSED") == r02_methods and
        "Tests run: 5,  Failures: 2" in corrected_out and
        all(not host_events(output, event) for output in (orig_out, corrected_out) for event in ("ABORTED", "SKIPPED")),
        "Original probe outcomes do not match the authorized interpretation")
conflict = read("raw/original-on-corrected/results/R02-conflict.json")
require(prior["observations"]["R02-conflict"]["unrelatedEntryWritten"] and conflict["indexUnchanged"] and
        not conflict["returnedSuccess"] and not conflict["unrelatedEntryWritten"], "Batch atomicity not established")
require(read("raw/local/migration-local/wp10-correct-R02-orders.json") ==
        {"conflictingOrdersRejected": 2, "noPartialIndexWrites": True, "identicalDuplicateAndUnrelatedAccepted": True},
        "Reversed conflict or idempotency control failed")
require(read("raw/local/migration-local/wp10-correct-R01-unconfirmed.json") ==
        {"firstWriteDurable": True, "acknowledgementLost": True, "oldValuesRestoredInCacheAndOnDisk": True},
        "Unconfirmed-write recovery control failed")

inventory = read("INVENTORY.json")
require(inventory["candidate"] == candidate and inventory["registered_passed"] == 246 and
        all(inventory[k] == 0 for k in ("skipped", "undiscovered", "failed")) and
        len(inventory["host_added"]) == 10 and not inventory["host_removed"], "Wrong registered inventory")
targeted = log("raw/process/target-corrected/stdout.log")
targeted_ids = host_events(targeted, "PASSED")
require(len(targeted_ids) == 16 and set(inventory["host_added"]) <= targeted_ids and
        all(host_events(targeted, event) == targeted_ids for event in ("DISCOVERED", "TEST")),
        "Targeted final inventory differs")
generated = {row["path"]: row for row in read("raw/local/generated-artifacts.json")}
for scope in ("fault", "native", "rehearsal", "host-dependencies", "migration-local"):
    outcome, execution = read(f"raw/local/{scope}/results.json"), read(f"raw/local/{scope}/execution.json")
    require(execution["exit_status"] == 0 and all(execution["candidate"][k] == v for k, v in candidate.items()) and
            outcome["tests"] and all(row["status"] == "pass" for row in outcome["tests"].values()),
            f"Incomplete local scope: {scope}")
    for artifact in execution["artifacts"]:
        relative = f"{scope}/{artifact['path']}"
        path = root / "raw/local" / relative
        if path.is_file():
            observed = {"sha256": digest(f"raw/local/{relative}"), "bytes": path.stat().st_size}
        else:
            observed = generated.get(relative, {})
        require(observed.get("sha256") == artifact["sha256"] and observed.get("bytes") == artifact["size"],
                f"Artifact does not match the execution record: {relative}")
host_log = log("raw/local/migration-local/robolectric.log")
for event in ("DISCOVERED", "TEST", "PASSED"):
    observed = host_events(host_log, event)
    require(len(observed) == 150 and observed == set(inventory["host_lanes"]["robolectric"]),
            "Host discovery/execution differs")
require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)", host_log, re.M), "Incomplete host execution")
reviewer_methods = sorted(row for row in host_events(host_log, "PASSED") if row.startswith("OtkStageFourArchiveProbe#"))
require(len(reviewer_methods) == 5, "Retained archive probes incomplete")
native_cases = ET.parse(root / "raw/local/native/ctest.xml").findall(".//testcase")
require(len(native_cases) == 57 and {row.attrib["name"] for row in native_cases} == set(inventory["native_ids"]) and
        all(all(child.tag in {"properties", "system-out", "system-err"} for child in row) for row in native_cases),
        "Native case execution differs")
require(len(inventory["controller_fault_ids"]) == 23 and
        set(read("raw/local/fault/results.json")["tests"]) == set(inventory["controller_fault_ids"]),
        "Controller inventory differs")
require(not log("raw/controls/final-clean-start.txt") and not log("raw/controls/final-clean-observed.txt"),
        "Final source worktree is dirty")
cache = log("raw/controls/dependencies-initial.log")
require(cache == log("raw/controls/dependencies-final.log") and len(cache.splitlines()) == 54 and
        all(row.endswith(": OK") for row in cache.splitlines()) and
        digest("pinned-dependencies.sha256") == "18868b0a1d6ac3925c94bb1631274aad7a5d6a72c6217472669fa6f1f2d74204",
        "Pinned cache checksum results differ")
rehearsal = read("raw/local/rehearsal/results.json")["tests"]["local-release-rehearsal"]["details"]
require(len(rehearsal) == 7, "Source rehearsal inventory incomplete")
require(len(inventory["android_discovered_ids"]) == 44 and inventory["android_executed"] == 0 and
        sorted(log("raw/local/migration-local/discovery.txt").splitlines()) == inventory["android_discovered_ids"],
        "Android compilation/discovery inventory differs")

research = read("raw/research/results.json")["cases"]
research_ids = {row["id"] for row in research if not row["id"].endswith(("-build", "-configure", "-compile"))}
require(len(research) == 59 and all(row["exit_status"] == 0 for row in research) and
        len(research_ids) == 30 and research_ids == set(inventory["research_executed_ids"]), "Research inventory differs")
for row in research:
    for name, recorded in row["artifacts"].items():
        require(digest(f"raw/research/{name}") == recorded, f"Research output digest differs: {name}")
require(len(set(inventory["registered_corpus_ids"])) == 331 and len(set(inventory["playable_catalogue_ids"])) == 164 and
        all(not inventory[key] for key in ("corpus_added", "corpus_removed", "playable_added", "playable_removed")),
        "Corpus changed")
oracle = read("raw/supplemental/native-oracles.json")
require(len(oracle) == 909 and all(row["result"] == "pass" for row in oracle), "Native oracle mismatch")
paired = log("raw/local/migration-local/paired-oracle.log")
require("12 legal replays" in paired and "36 exact move estimates" in paired, "Paired oracle output missing")
history = []
for line in log("raw/supplemental/history.log").splitlines():
    if not line.startswith("{"):
        continue
    rec = json.loads(line)
    if "fixture" in rec:
        continue
    require(rec["baseline"]["exit"] == rec["candidate"]["exit"] == 0 and
            rec["baseline"]["stdout"] == rec["candidate"]["stdout"], "Historical byte comparison failed")
    history.append(rec["sha256"])
require(len(history) == 12, "Historical comparison inventory differs")
mutations = read("raw/supplemental/mutations/summary.json")
detectors = log("raw/supplemental/mutations.log").count("defective implementation detected")
require(detectors == 8 and len(mutations["native"]) == 5 and len(mutations["jvm"]) == 3, "Retained mutations incomplete")
require("6534 inputs" in log("raw/process/final-phase/stdout.log") and
        len(read("raw/phase/discriminating.json")["native_utility_signs"]) == 6534 and
        len(log("raw/phase/component-stops.jsonl").splitlines()) == 6, "Native role/contract controls incomplete")

reviewer = read("raw/retained/reviewer-probe/results.json")
require(reviewer["probe_sha256"] == "90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66" and
        len(reviewer["cases"]) == 6 and all(c["met_expectation"] for c in reviewer["cases"].values()),
        "Retained Stage III reviewer probe differs")
readiness = read("raw/retained/readiness-controls/results.json")["controls"]
require(len(readiness) == 5 and all(c["met_expectation"] for c in readiness), "Retained readiness controls failed")


def verify_retained_crash(row, directory):
    require(row["passed"] and row["stages_with_exit_status"] == 5 and row["writer_exit_statuses"] == [-9, -9, -9]
            and row["recovery_exit_statuses"] == [0, 0], "Retained crash sequence failed")
    hashes = [digest(f"{directory}/{i}-recover-result.json") for i in (3, 4)]
    require(hashes == row["recovery_manifest_sha256"] and hashes[0] == hashes[1], "Crash recovery digest differs")
    stages = read(f"{directory}/crash-observations.json")
    require(len(stages) == 5 and all(s["cleanup_error"] is None for s in stages), "A process exit is missing")
    return [s["pid"] for s in stages]


batch_path = "raw/retained/batch-crash/five-stage-sequence"
batch_pids = verify_retained_crash(read(f"{batch_path}/result.json"), batch_path)
crash_path = "raw/retained/qualification-crash"
campaign = read(f"{crash_path}/campaign.json")
require(campaign["attempts_requested"] == 10 and len(campaign["attempts"]) == 10, "Retained campaign incomplete")
retained_pids = [*batch_pids]
for row in campaign["attempts"]:
    retained_pids.extend(verify_retained_crash(row, f"{crash_path}/attempts/{row['attempt']}"))
require(len(retained_pids) == len(set(retained_pids)) == 55, "Retained process identities missing or duplicated")

files = {row["action"]: row for row in read("raw/controls/retirement-file-comparison.json")}
retirement = {}
retirement_pids = []
sequences = read("raw/retirement-crash/results.json")
require(len(sequences) == len(files) == 2 and {row["action"] for row in sequences} == {"close", "reset"},
        "Both retirement operations are required")
for row in sequences:
    action = row["action"]
    directory = f"raw/retirement-crash/{action}"
    stages = row["stages"]
    require(row["passed"] and [stage["mode"] for stage in stages] == ["before", "after", "recover", "recover"] and
            [stage["exit_status"] for stage in stages] == [-9, -9, 0, 0] and
            all(stage["passed"] and not stage["cleanup_error"] and not stage["cleanup_kill_sent"] for stage in stages),
            f"Retirement sequence failed: {action}")
    require(all(stage["intentional_kill_sent"] and stage["readiness"]["outcome"] == "ready" for stage in stages[:2]) and
            all(not stage["intentional_kill_sent"] for stage in stages[2:]), f"Incorrect kill boundary: {action}")
    require(stages[0]["preference_sha256"]["competitive_rounds_v1.xml"] ==
            stages[1]["preference_sha256"]["competitive_rounds_v1.xml"] and
            stages[0]["preference_sha256"]["competitive_session.xml"] !=
            stages[1]["preference_sha256"]["competitive_session.xml"], f"Wrong persisted stores at the boundary: {action}")
    hashes = [digest(f"{directory}/{i}-recover-result.json") for i in (2, 3)]
    result = read(f"{directory}/2-recover-result.json")
    require(hashes == row["recovery_sha256"] and hashes[0] == hashes[1] and
            (result["activeLegacy"], result["retiredLegacy"], result["identified"]) == (0, 1, 1),
            f"Recovery was not idempotent: {action}")
    parsed = files[action]
    require(parsed["before"] == {"activeUnclassified": 1, "retiredUnclassified": 0, "identified": 1} and
            parsed["after"] == {"activeUnclassified": 0, "retiredUnclassified": 1, "identified": 1} and
            parsed["literalLegacyRowsPreserved"] and parsed["sourceSnapshotBound"] and
            parsed["receiptSha256"] == result["receiptSha256"] and
            parsed["snapshotState"] == ("closed" if action == "close" else "active"),
            f"Persisted row invariants differ: {action}")
    host_fixture = read(f"raw/local/migration-local/wp10-correct-R01-{action}.json")
    fault = read(f"raw/local/migration-local/wp10-correct-R01-{action}-fault.json")
    require(fault and all(value is True for value in fault.values()), f"Write-failure rollback evidence missing: {action}")
    first = read(f"raw/retirement-first/{action}/result.json")["stages"][0]
    require(first["failure_reason"] == "readiness_timeout_absent" and
            first["cleanup_kill_sent"] and not first["intentional_kill_sent"], "Initial timeout was misclassified")
    pids = [stage["pid"] for stage in stages]
    retirement_pids.extend(pids)
    retirement[action] = {"pids": pids, "statuses": [-9, -9, 0, 0], "recovery_sha256": hashes[0],
                          "wall_ns": sum(stage["elapsed_ns"] for stage in stages),
                          "host_confirmation_wall_ns": host_fixture["hostConfirmationWallNs"],
                          "host_receipt_bytes": host_fixture["receiptBytes"], "persisted_rows": parsed}
require(len(retirement_pids) == len(set(retirement_pids)) == 8, "Retirement process identities duplicated")

print(json.dumps({
    "schema": "preferans.wp10.corrective-verification/1",
    "request": "OTK-WP10-CORRECT-002",
    "status": "locally_verified_submitted_for_independent_wp10_review",
    "tested_source": candidate,
    "baseline_source": baseline,
    "baseline_evidence": "58c026adc6bb70dee14e0798121ec250bf5cbf24",
    "original_probe": {"source_sha256": probe_hash, "baseline_passed": 2, "baseline_failed": 3,
                       "corrected_r02_passed": 3, "corrected_r01_current_only_assertions_failed": 2},
    "targeted_passed": len(targeted_ids),
    "registered": {"passed": 246, "failed": 0, "skipped": 0, "undiscovered": 0, "retained": 236,
                   "native": 57, "controller_fault": 23, "host": {k: len(v) for k, v in inventory["host_lanes"].items()},
                   "new_host": 10, "retained_immutable_archive_probes": reviewer_methods},
    "android": {"compiled_and_discovered": 44, "device_executed": 0, "status": "WP11 pending"},
    "pinned_dependencies_before_after": 54,
    "local_rehearsal": rehearsal,
    "corpus": {"registered": 331, "playable": 164, "added": 0, "removed": 0, "research_passed": 30},
    "native_oracle": dict(Counter(row["group"] for row in oracle)),
    "paired_oracle": {"replays": 12, "move_estimates": 36},
    "historical_byte_matches": history,
    "mutation_detectors": detectors,
    "stage_iii_crash": {"repetitions": 10, "process_exits": 50},
    "batch_crash": {"process_exits": len(batch_pids)},
    "retirement_crash": {"intentional_sigkills": 4, "fresh_recovery_exits": 4, "operations": retirement},
    "local_resources": {key: {"elapsed_ns": rec["elapsed_ns"], **rec["resources"]}
                        for key in ("native", "migration-local", "rehearsal")
                        for rec in (read(f"raw/local/{key}/execution.json"),)},
    "processes": processes,
    "independent_wp10_acceptance": "pending", "wp11_authorized": False, "release_authorized": False,
}, indent=2, ensure_ascii=False))
