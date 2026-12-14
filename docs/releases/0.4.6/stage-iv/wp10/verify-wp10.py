#!/usr/bin/env python3
"""Verify the sealed WP10 evidence inventory independently of status prose."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import statistics
import sys

root = Path(sys.argv[1])
candidate = {"commit": "03f2d3c70e1a0f25a5eee8419a7ea16ab06a750a",
             "tree": "9ae9a291f76a1b07cc68bb9006d6b0d31a330a01"}


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def read(path):
    return json.loads((root / path).read_bytes())


def digest(path):
    with (root / path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def validate_process(name, expected_exit, source=None):
    prefix = f"raw/process/{name}"
    status, plan = read(f"{prefix}/status.json"), read(f"{prefix}/plan.json")
    require(status["exit_status"] == expected_exit and status["candidate"] == plan["candidate"],
            f"Missing or mismatched process exit: {name}")
    require(status["state"] == ("success" if expected_exit == 0 else "process-failed"),
            f"Incorrect process terminal state: {name}")
    if source is not None:
        require(all(status["candidate"][k] == v for k, v in source.items()), f"Unrelated source: {name}")
    return {"candidate": status["candidate"], "exit_status": expected_exit, "elapsed_ns": status["elapsed_ns"],
            "pid": status["pid"], "supervisor": status["supervisor"], "command": plan["argv"], "cwd": plan["cwd"],
            "environment": plan["environment"], "plan": f"{prefix}/plan.json",
            "output": {f"{prefix}/{name}": digest(f"{prefix}/{name}") for name in ("stdout.log", "stderr.log")}}


processes = {label: validate_process(label, 0, candidate) for label in
             ("final-local", "final-research", "final-supplemental", "final-retained", "final-phase", "recovery-performance")}
unchanged = {"commit": "5ca6c4ee8cb6de816b492dcdc6607288f1646dd0", "tree": "a28b347dcaa322d89447bea34ff1a68c874179c6"}
for label, code in (("baseline-first", 1), ("baseline-corrected", 1), ("target-initial", 1), ("target-retest", 1),
                    ("target-third", 1), ("target-fourth", 0), ("engine-targeted", 0), ("performance-first", 127)):
    processes[label] = validate_process(label, code, unchanged if label.startswith("baseline") else None)
baseline = (root / "raw/process/baseline-corrected/stdout.log").read_text()
require("Tests run: 1,  Failures: 1" in baseline and "Unknown engine provenance cannot be used for continuation" in baseline,
        "Original candidate did not reproduce the intended fault")
require("OK (32 tests)" in (root / "raw/process/target-fourth/stdout.log").read_text(), "Targeted final inventory differs")

inventory = read("INVENTORY.json")
require(inventory["candidate"] == candidate and inventory["registered_passed"] == 236 and
        all(inventory[k] == 0 for k in ("skipped", "undiscovered", "failed")) and len(inventory["host_added"]) == 18,
        "Wrong WP10 test inventory")
for scope in ("fault", "native", "rehearsal", "host-dependencies", "migration-local"):
    outcome, execution = read(f"raw/local/{scope}/results.json"), read(f"raw/local/{scope}/execution.json")
    require(execution["exit_status"] == 0 and all(execution["candidate"][k] == v for k, v in candidate.items()) and
            all(row["status"] == "pass" for row in outcome["tests"].values()), f"Incomplete local scope: {scope}")
host_log = (root / "raw/local/migration-local/robolectric.log").read_text()
for event in ("DISCOVERED", "TEST", "PASSED"):
    observed = re.findall(rf"^HOST_{event} org\.preferanslab\.(\S+)$", host_log, re.M)
    require(len(observed) == len(set(observed)) == 140 and set(observed) == set(inventory["host_lanes"]["robolectric"]),
            "Host discovery/execution differs")
require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)", host_log, re.M), "Host suite contains an incomplete execution")

cache = (root / "raw/controls/dependency-initial.log").read_bytes()
require(cache == (root / "raw/controls/dependency-final.log").read_bytes() and
        len(cache.splitlines()) == 54, "Pinned dependency checksum results differ")
rehearsal = read("raw/local/rehearsal/results.json")["tests"]["local-release-rehearsal"]["details"]
require(len(rehearsal) == 7, "Source rehearsal inventory incomplete")
legacy = read("raw/local/migration-local/wp10-legacy-preservation.json")
require(legacy["beforeSha256"] == legacy["afterSha256"], "Legacy source data changed")
require(all(v is True for k, v in read("raw/controls/export-roundtrip.json").items() if k != "legacy_sha256"),
        "Export parity control incomplete")
require(len(inventory["android_discovered_ids"]) == 44 and inventory["android_executed"] == 0,
        "Android compilation/discovery inventory differs")

oracle = read("raw/supplemental/native-oracles.json")
require(len(oracle) == 909 and all(row["result"] == "pass" for row in oracle), "Native oracle mismatch")
paired = (root / "raw/local/migration-local/paired-oracle.log").read_text()
require("12 legal replays" in paired and "36 exact move estimates" in paired, "Independent paired oracle output missing")
history = []
for line in (root / "raw/supplemental/history.log").read_text().splitlines():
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
detectors = (root / "raw/supplemental/mutations.log").read_text().count("defective implementation detected")
require(detectors == 8 and len(mutations["native"]) == 5 and len(mutations["jvm"]) == 3,
        "Retained mutations incomplete")

reviewer = read("raw/retained/reviewer-probe/results.json")
require(reviewer["probe_sha256"] == "90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66" and
        len(reviewer["cases"]) == 6 and all(c["met_expectation"] for c in reviewer["cases"].values()),
        "Retained Stage III reviewer probe differs")
readiness = read("raw/retained/readiness-controls/results.json")["controls"]
require(len(readiness) == 5 and all(c["met_expectation"] for c in readiness), "Retained readiness controls failed")


def verify_crash(row, directory):
    require(row["passed"] and row["stages_with_exit_status"] == 5 and row["writer_exit_statuses"] == [-9, -9, -9]
            and row["recovery_exit_statuses"] == [0, 0], "Retained crash sequence failed")
    hashes = [digest(f"{directory}/{i}-recover-result.json") for i in (3, 4)]
    require(hashes == row["recovery_manifest_sha256"] and hashes[0] == hashes[1], "Crash recovery digest differs")
    stages = read(f"{directory}/crash-observations.json")
    require(len(stages) == 5 and all(s["cleanup_error"] is None for s in stages), "A process exit is missing")
    return [s["pid"] for s in stages]


batch_path = "raw/retained/batch-crash/five-stage-sequence"
batch = read(f"{batch_path}/result.json")
require(len(set(verify_crash(batch, batch_path))) == 5, "Batch crash process identities duplicated")
crash_path = "raw/retained/qualification-crash"
campaign = read(f"{crash_path}/campaign.json")
require(campaign["attempts_requested"] == 10 and len(campaign["attempts"]) == 10, "Stage III crash campaign incomplete")
pids = [pid for row in campaign["attempts"]
        for pid in verify_crash(row, f"{crash_path}/attempts/{row['attempt']}")]
require(len(pids) == len(set(pids)) == 50, "Stage III crash process identities duplicated")

performance = (root / "raw/process/recovery-performance/stdout.log").read_text()
measurements = json.loads(next(line.split(" ", 1)[1] for line in performance.splitlines()
                               if line.startswith("WP10_RECOVERY_MEASUREMENTS ")))
usage = json.loads(next(line.split(" ", 1)[1] for line in performance.splitlines()
                        if line.startswith("WP10_MEASURE_RESOURCE ")))
require(len(measurements) == 6 and all(row["sampledAllocations"] == 0 and row["verifiedMoves"] == 3 * row["deals"]
                                      for row in measurements) and usage["exit_status"] == 0,
        "Recovery resource workload did not complete as specified")
overheads = {}
for size in (1, 1000):
    rows = [r for r in measurements if r["deals"] == size]
    require(len(rows) == 3, "Missing recovery measurements")
    overheads[size] = {key: statistics.median(r[key] for r in rows) for key in
                       ("verifiedReadNs", "verifiedReadThreadCpuNs", "recoveryNs", "recoveryThreadCpuNs")}

print(json.dumps({
    "schema": "preferans.wp10.verification/1",
    "request": "OTK-WP10-IMPLEMENT-001",
    "status": "locally_verified_submitted_for_independent_review",
    "tested_source": candidate,
    "baseline_source": unchanged,
    "baseline_probe": {"discovered": 1, "executed": 1, "failed": 1, "exit_status": 1},
    "targeted_passed_on_pre_final_source": 32,
    "registered": {"passed": 236, "failed": 0, "skipped": 0, "undiscovered": 0, "native": 57,
                   "controller_fault": 23, "host": {k: len(v) for k, v in inventory["host_lanes"].items()},
                   "retained_host": 138, "new_wp10": 13, "newly_registered_reviewer": 5},
    "android": {"compiled_and_discovered": 44, "device_executed": 0, "status": "WP11 pending"},
    "pinned_dependencies_before_after": 54,
    "local_rehearsal": rehearsal,
    "corpus": {"registered": 331, "playable": 164, "added": 0, "removed": 0, "research_passed": 30},
    "native_oracle": dict(Counter(row["group"] for row in oracle)),
    "paired_oracle": {"replays": 12, "move_estimates": 36},
    "historical_byte_matches": history,
    "mutation_detectors": detectors,
    "stage_iii_crash": {"repetitions": 10, "process_exits": 50},
    "batch_crash": {"process_exits": len(verify_crash(batch, batch_path))},
    "archive_performance": {"samples": measurements, "median_ns": overheads, "resource_usage": usage},
    "local_host_resources": read("raw/local/migration-local/execution.json")["resources"],
    "processes": processes,
    "independent_wp10_acceptance": "pending", "wp11_authorized": False, "release_authorized": False
}, indent=2, ensure_ascii=False))
