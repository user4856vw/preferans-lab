"""Assemble and validate WP11 existing-services acceptance evidence from supervised runs."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

base, stage = map(Path, sys.argv[1:])
source = base / "final-source"
raw = stage / "raw"
baseline = "8e746113dc0e588ec79046976e794f455c37796d"
source_identifiers = (base / "source-identities.txt").read_text().splitlines()
candidate = {"commit": source_identifiers[0], "tree": source_identifiers[1]}
predecessor_report = "docs/releases/0.4.6/stage-iv/wp11/hosted-review-005/verification.json"


def git(*args):
    return subprocess.check_output(("git", "-C", str(source), *args))


def require(condition, diagnostic):
    if not condition:
        raise SystemExit(diagnostic)


def read(path):
    return json.loads(path.read_bytes())


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verified_ids(log, event):
    identities = re.findall(rf"^HOST_{event} org\.preferanslab\.(\S+)$", log, re.M)
    require(identities and len(identities) == len(set(identities)), f"Invalid or duplicate {event} identities")
    return set(identities)


def copy(path, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(path, target)



require(len(source_identifiers) == 3 and source_identifiers[2] == baseline
        and git("rev-parse", "HEAD", "HEAD^{tree}", "HEAD^").decode().splitlines() == source_identifiers,
        "Source identity or ancestry differs")
require(not git("status", "--porcelain", "--ignored"), "Verification checkout has untracked or modified content")
require(not git("diff", baseline, "HEAD", "--", ".github/workflows", "release/atomic", "app", "src", "vendor",
                "tests/host-verification", "tools/release_engineering/supervision.py"),
        "Frozen scope, app, supervision or workflows changed")
(stage / "IMPLEMENTATION.diff").write_bytes(git("diff", "--binary", baseline, "HEAD"))
prior = json.loads(git("show", f"{baseline}:{predecessor_report}"))
prior_path = predecessor_report.removesuffix("verification.json")
prior_target = git("show", f"{baseline}:{prior_path}raw/process/target/stderr.log").decode()

for file in ("source-identities.txt", "dependency-toolchain.log", "journal-first.log", "journal-retest.log",
             "retained-first.log", "precommit.log", "precommit-2.log", "dependencies-before.log",
             "dependencies-after.log", "source-test-pins.json", "baseline-test-pins.json", "remote-refs.log",
             "workflow-intake.log"):
    copy(base / file, raw / "intake" / file)
before = raw / "intake" / "dependencies-before.log"
after = raw / "intake" / "dependencies-after.log"
require(before.read_bytes() == after.read_bytes() and len(before.read_text().splitlines()) == 54
        and all(row.endswith(": OK") for row in before.read_text().splitlines()), "Host dependencies differ")
pins_before, pins_after = (read(raw / "intake" / f"{label}-test-pins.json") for label in ("baseline", "source"))
changed = sorted(k for k in pins_before.keys() & pins_after.keys() if pins_before[k] != pins_after[k])
added = sorted(pins_after.keys() - pins_before.keys())
require(len(pins_before) == 36 and len(pins_after) == 38 and not pins_before.keys() - pins_after.keys()
        and added == [f"tools/release_engineering/{file}" for file in ("hosted_journal.py", "private_evidence.py")]
        and changed == [f"tools/release_engineering/{file}" for file in ("hosted.py", "integrations.py")],
        "Unexpected test source pin delta")
(raw / "intake" / "test-pin-delta.json").write_text(json.dumps(
    {"prior_count": len(pins_before), "candidate_count": len(pins_after), "replacements": changed, "additions": added,
     "removed": [], "approval": "independent_review_pending"}, indent=2) + "\n")

processes = {}
for name in ("target", "local", "controls", "research"):
    proc = base / f"proc-{name}"
    prefix = raw / "process" / name
    status, plan = read(proc / "status.json"), read(proc / "plan.json")
    require(status["state"] == "success" and status["exit_status"] == 0 and status["candidate"] == plan["candidate"]
            and all(status["candidate"][k] == v for k, v in candidate.items()), f"{name} did not finish on its exact source")
    for file in ("status.json", "plan.json", "stdout.log", "stderr.log", "supervisor.log"):
        copy(proc / file, prefix / file)
    processes[name] = {**status, "argv": plan["argv"], "cwd": plan["cwd"], "environment": plan["environment"],
                       "timeout_seconds": plan["timeout"], "plan": f"raw/process/{name}/plan.json",
                       "stdout_sha256": digest(proc / "stdout.log"), "stderr_sha256": digest(proc / "stderr.log")}
extensions = {".md", ".json", ".jsonl", ".txt", ".tsv", ".csv", ".log", ".xml", ".stdout", ".stderr",
              ".exit", ".png", ".sha256", ".new", ".diff", ".command", ".patch"}
excluded = {"build-java", "build", "candidate-native", "baseline-build", "fixture-classes", "java-tmp",
            "probe-classes", "classes", "user", "inputs"}
generated = {}
for lane in ("local", "research"):
    directory = base / lane
    for path in sorted(directory.rglob("*")):
        if not path.is_file() or path.is_symlink():
            continue
        rel = path.relative_to(directory)
        if lane == "research" and len(rel.parts) > 1 and rel.parts[0] != "logs":
            continue
        if any(part in excluded or part.startswith("jvm-") for part in rel.parts):
            continue
        if lane == "local" and (path.suffix in {".gz", ".tar"} or path.name == "implementation.patch"):
            generated[str(rel)] = {"size": path.stat().st_size, "sha256": digest(path)}
            continue
        if path.suffix in extensions or path.name in {"ready", "run-id", "checkpoint.lock"}:
            copy(path, raw / lane / rel)
(raw / "local" / "generated-artifacts.json").write_text(json.dumps(generated, indent=2) + "\n")

scopes = {}
for name in ("fault", "native", "host-dependencies", "migration-local", "rehearsal"):
    local = raw / "local" / name
    execution = read(local / "execution.json")
    results = read(local / "results.json")["tests"]
    require(execution["exit_status"] == 0 and all(execution["candidate"][k] == v for k, v in candidate.items()) and
            results and all(row["status"] == "pass" for row in results.values()), f"Unverified scope {name}")
    for item in execution["artifacts"]:
        path = local / item["path"]
        actual = {"size": path.stat().st_size, "sha256": digest(path)} if path.is_file() else generated.get(f"{name}/{item['path']}")
        require(actual == {"size": item["size"], "sha256": item["sha256"]}, f"Scope artifact mismatch: {path.name}")
    scopes[name] = {"execution": f"raw/local/{name}/execution.json", "results": f"raw/local/{name}/results.json",
                    "ids": sorted(results), "elapsed_ns": execution["elapsed_ns"], "resources": execution["resources"]}

native_nodes = ET.parse(raw / "local" / "native" / "ctest.xml").findall(".//testcase")
native = sorted(node.attrib["name"] for node in native_nodes)
require(native == sorted(prior["registered"]["native"]) and len(native) == len(set(native)) == 57 and
        all(all(child.tag in {"properties", "system-out", "system-err"} for child in node) for node in native_nodes),
        "Native inventory changed or contains a non-pass")
controller = sorted(read(raw / "local" / "fault" / "results.json")["tests"])
require(controller == sorted(prior["registered"]["controller"]) and len(controller) == 23, "Controller inventory changed")
host = read(raw / "local" / "migration-local" / "test-inventory.json")
require(host.keys() == prior["registered"]["host"].keys() and all(
    sorted(rows) == sorted(prior["registered"]["host"][lane]) and len(rows) == len(set(rows))
    for lane, rows in host.items()) and sum(map(len, host.values())) == 166, "Host inventory changed")
for lane, count in (("robolectric", 150), ("jvm", 8)):
    log = (raw / "local" / "migration-local" / f"{lane}.log").read_text()
    require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)", log, re.M), f"Incomplete {lane} tests")
    for event in ("DISCOVERED", "TEST", "PASSED"):
        observed = verified_ids(log, event)
        require(len(observed) == count and observed == set(host[lane]), f"{lane} {event} differs")


def successful_units(log):
    require(log.rstrip().endswith("OK"), "Unit test process did not pass")
    rows = [f"{group}#{test}" for test, group in re.findall(r"^(test_\w+)\s+\(([^)]+)\) \.\.\. ok$", log, re.M)]
    count = re.search(r"^Ran (\d+) tests? in [\d.]+s$", log, re.M)
    require(count and int(count[1]) == len(rows) == len(set(rows)), "Incomplete or duplicate unit test IDs")
    return sorted(rows)


unit_ids = successful_units((raw / "process/controls/stderr.log").read_text())
require(sorted(x.split("#")[1] for x in unit_ids) == sorted(prior["wp11_offline_controls"]) and len(unit_ids) == 4,
        "WP11 controls differ")
target = successful_units((raw / "process/target/stderr.log").read_text())
retained = [row for row in target if not row.startswith("test_wp11_existing_services.")]
added_controls = [row for row in target if row.startswith("test_wp11_existing_services.")]
require(retained == successful_units(prior_target) and len(retained) == 36 and len(added_controls) == 25,
        "Original or new hosted control inventory differs")
require((raw / "process/target/stdout.log").read_text().count("server barrier admitted two Git clients") == 4
        and "worker exited 63 before-update" in (raw / "process/target/stdout.log").read_text()
        and "worker exited 63 after-update" in (raw / "process/target/stdout.log").read_text(),
        "Server-side race or crash evidence missing")
android = sorted((raw / "local" / "migration-local" / "discovery.txt").read_text().splitlines())
require(android == prior["android"]["compiled_and_discovered"] and len(android) == len(set(android)) == 52,
        "An Android method was added, removed or not discovered")
rehearsal = read(raw / "local" / "rehearsal" / "results.json")["tests"]["local-release-rehearsal"]["details"]
require(len(rehearsal) == 7, "Seven-stage rehearsal is incomplete")
research = read(raw / "research" / "results.json")["cases"]
research_ids = sorted(row["id"] for row in research if not row["id"].endswith(("-build", "-configure", "-compile")))
require(len(research) == 59 and all(row["exit_status"] == 0 for row in research) and
        research_ids == sorted(prior["retained"]["research_ids"]) and len(research_ids) == 30, "Research inventory changed")
for row in research:
    for name, sha256 in row["artifacts"].items():
        require(sha256 == digest(raw / "research" / name), f"Research artifact differs: {name}")
preserved = json.loads(git("show", f"91aab1b605b221c92c242e310761491528819fe8:"
    "docs/releases/0.4.6/stage-iv/wp10/corrections/final/INVENTORY.json"))
require(len(set(preserved["registered_corpus_ids"])) == 331 and len(set(preserved["playable_catalogue_ids"])) == 164,
        "Corpus baseline is invalid")
for relative, expected in preserved["corpus_file_sha256"].items():
    require(digest(source / relative) == expected, f"Corpus source changed: {relative}")

pairs = (raw / "local" / "migration-local" / "paired-oracle.log").read_text()
require("12 legal replays" in pairs and "36 exact move estimates" in pairs, "Paired oracle evidence incomplete")
(stage / "verification.json").write_text(json.dumps({
    "schema": "preferans.wp11.existing-services-verification/1",
    "request_id": "OTK-WP11-EXISTING-SERVICES-IMPLEMENT-007",
    "owner_authorization_comment": 7750342887,
    "baseline_evidence": baseline, "tested_source": candidate, "implementation_sha256": digest(stage / "IMPLEMENTATION.diff"),
    "registered": {"passed": 246, "failed": 0, "skipped": 0, "undiscovered": 0,
                   "native": native, "controller": controller, "host": host},
    "wp11_offline_controls": unit_ids, "retained_hosted_controls": retained,
    "new_existing_services_controls": added_controls,
    "cumulative_checks": {"prior_passed": 286, "new_passed": len(added_controls), "total_passed": 286 + len(added_controls),
                          "failed": 0, "skipped": 0, "undiscovered": 0},
    "observed_faults": {
        "concurrent_compare_and_swap_server_barriers": 4,
        "crashed_writer_exit": 63,
        "uncompiled_precommit_attempts": ["raw/intake/precommit.log"],
        "failed_development_attempts": ["raw/intake/journal-first.log"],
        "corrected_development_attempts": ["raw/intake/journal-retest.log", "raw/intake/precommit-2.log"]
    },
    "android": {"compiled_and_discovered": android, "device_executed": 0, "apk_assembled": 0},
    "retained": {"research_ids": research_ids, "registered_corpus": 331, "playable": 164,
                 "historical_parity": "not_reexecuted_before_priority_change", "paired_replays": 12, "paired_estimates": 36},
    "host_dependencies_verified": 54, "rehearsal_stages": len(rehearsal), "processes": processes, "local_scopes": scopes,
    "authorization": {"hosted_dispatches": 0, "live_private_uploads": 0, "signing_operations": 0,
                      "apk_builds": 0, "additional_expenditure_usd": 0, "release_authorized": False},
    "independent_acceptance": "pending", "state": "paused_by_owner_at_offline_checkpoint",
    "owner_priority_comment": 7750477486, "prior_h01_h02_review": "closed_in_reviewed_offline_scope_only",
    "live_integrations": "blocked"
}, indent=2) + "\n")
print(f"Sealed inventory for {candidate['commit']}: 286 prior and {len(added_controls)} new local tests")
