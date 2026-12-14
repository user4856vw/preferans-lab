#!/usr/bin/env python3
"""Check the retained crash campaign transcript without importing the driver."""

from datetime import datetime
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(sys.argv[1])
TEST = "org.preferanslab.CrashJournalVerification#actualCrashBoundaryThenFreshProcessRecovery"
MODES = ("committed-before-header", "record-temporary", "manifest-temporary", "recover", "recover")
EXPECTED_EXITS = (-9, -9, -9, 0, 0)
CANDIDATE = "47a2f85577385644b346af9e8d2efd05e677cea5"
CANDIDATE_TREE = "fe98544c6ca84758236faa4e66d3eb7ee78d041e"


def read(path):
    return json.loads(path.read_bytes())


def require(condition, detail):
    if not condition:
        raise SystemExit(detail)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_controls():
    directory = ROOT / "readiness-controls"
    expected = {
        "partial-marker": ("readiness_timeout_partial", -9, "partial"),
        "wrong-marker": ("readiness_timeout_wrong", -9, "wrong"),
        "premature-child-exit": ("premature_child_exit", 7, "absent"),
        "no-marker-timeout": ("readiness_timeout_absent", -9, "absent"),
    }
    controls = read(directory / "results.json")["controls"]
    require(len(controls) == 5 and {c["control"] for c in controls} ==
            {*expected, "original-existence-read-race"}, "Invalid readiness control inventory")
    for result in controls:
        name = result["control"]
        require(result["met_expectation"] is True, f"Failed readiness control {name}")
        row = read(directory / result["observation"])
        if name == "original-existence-read-race":
            before, after = row["before_release"], row["after_release"]
            require(row["original_assertion_failed"] and before["exists"] and
                    before["marker_hex"] == "" and before["child_exit_status"] is None and
                    after["marker_hex"] == MODES[2].encode().hex() and
                    after["child_exit_status"] == row["exit_status"] == 0 and
                    after["elapsed_ns"] > before["elapsed_ns"],
                    "Delayed-writer reproduction did not establish the old assertion race")
            continue
        reason, code, state = expected[name]
        terminal = row["readiness"]["observations"][-1]
        require(result["observed_reason"] == row["failure_reason"] == reason and
                row["readiness"]["outcome"] == reason and
                terminal["marker_state"] == state and
                row["intentional_kill_sent"] is False and
                row["exit_status"] == row["cleanup_exit_status"] == code,
                f"Incorrect rejection or cleanup in {name}")
        if code == -9:
            require(row["readiness"]["deadline_reached"] and row["cleanup_kill_sent"] and
                    terminal["child_exit_status"] is None,
                    f"Missing live-child timeout evidence in {name}")
        else:
            require(terminal["child_exit_status"] == code and
                    not row["readiness"]["deadline_reached"] and not row["cleanup_kill_sent"],
                    f"Missing premature-exit evidence in {name}")
    return len(controls)


def check_attempt(directory, expected):
    rows = read(directory / "crash-observations.json")
    require(len(rows) == len(MODES), f"Incomplete stage record: {directory.name}")
    require(read(directory / "result.json") == expected, f"Results disagree: {directory.name}")
    recovery_digests = []
    pids = []
    timestamps = []
    for index, (row, mode, code) in enumerate(zip(rows, MODES, EXPECTED_EXITS, strict=True)):
        label = f"{directory.name}/{index}-{mode}"
        require(row == read(directory / f"{index}-{mode}.json"), f"Stage transcript mismatch: {label}")
        require(row["mode"] == mode and row["pid"] > 0 and row["elapsed_ns"] > 0 and
                row["passed"] is True and row["failure_reason"] is None and
                row["prior_stages_passed"] and row["child_status_before_cleanup"] ==
                row["cleanup_exit_status"] == row["exit_status"] == code and
                row["cleanup_error"] is None and not row["cleanup_kill_sent"],
                f"Unexpected stage outcome: {label}")
        pids.append(row["pid"])
        timestamps.append(datetime.fromisoformat(row["started_utc"]))
        stdout = (directory / row["stdout"]).read_text()
        require((directory / row["stderr"]).is_file() and
                stdout.splitlines().count(f"HOST_DISCOVERED {TEST}") == 1 and
                stdout.splitlines().count(f"HOST_TEST {TEST}") == 1,
                f"Missing or duplicate test discovery or start: {label}")
        if index < 3:
            ready = row["readiness"]
            sample = ready["observations"][-1]
            content = mode.encode().hex()
            require(row["intentional_kill_sent"] and ready["outcome"] == "ready" and
                    not ready["deadline_reached"] and
                    row["marker_after_cleanup"]["marker_hex"] == ready["expected_marker_hex"] == content and
                    sample["marker_state"] == "complete" and sample["marker_hex"] == content and
                    sample["child_exit_before_read"] is None and sample["child_exit_status"] is None and
                    f"HOST_PASSED {TEST}" not in stdout,
                    f"Readiness or writer-kill proof missing: {label}")
        else:
            require(not row["intentional_kill_sent"] and row["readiness"] is None and
                    stdout.splitlines().count(f"HOST_PASSED {TEST}") == 1 and "OK (1 test)" in stdout,
                    f"Missing JUnit recovery success: {label}")
            manifest = directory / f"{index}-recover-result.json"
            require(row["manifest_artifact"] == manifest.name and row["manifest_sha256"] == digest(manifest),
                    f"Recovery digest mismatch: {label}")
            recovered = read(manifest)
            require(recovered["state"] == "interrupted" and
                    recovered["summary"]["completed"] == 1 and recovered["summary"]["comparisons"] == 3,
                    f"Unexpected recovered state: {label}")
            recovery_digests.append(row["manifest_sha256"])
    require(timestamps == sorted(set(timestamps)), f"Invalid stage order: {directory.name}")
    run_id = (directory / "fixtures/run-id").read_text()
    journal = directory / "fixtures/paired-experiments-v1" / run_id
    require(all(read(directory / f"{stage}-recover-result.json")["id"] == run_id for stage in (3, 4))
            and read(journal / "manifest.json") == read(directory / "4-recover-result.json")
            and read(journal / "deal-0.json")["deal"]["index"] == 0
            and not (journal / "deal-1.json").exists()
            and (journal / "deal-1.json.new").read_bytes() == b'{"b',
            f"Retained journal contents disagree with recovery: {directory.name}")
    require(expected["stages_planned"] == expected["stages_launched"] ==
            expected["stages_with_exit_status"] == len(MODES) and expected["passed"] and
            expected["writer_exit_statuses"] == list(EXPECTED_EXITS[:3]) and
            expected["recovery_exit_statuses"] == list(EXPECTED_EXITS[3:]) and
            expected["recovery_manifest_sha256"] == recovery_digests and
            expected["matching_recovery_digests"] and recovery_digests[0] == recovery_digests[1],
            f"Summary or digest pair is wrong: {directory.name}")
    return run_id, pids


def main():
    campaign_dir = ROOT / "crash-campaign"
    campaign = read(campaign_dir / "campaign.json")
    attempts = [f"attempt-{number:02}" for number in range(1, 11)]
    require(campaign["attempts_requested"] == 10 and campaign["stages_planned"] == 50 and
            [item["attempt"] for item in campaign["attempts"]] == attempts and
            sorted(path.name for path in (campaign_dir / "attempts").iterdir()) == attempts,
            "Incomplete, duplicated or unexpected attempt")
    require(campaign["compile_exit_status"] == read(campaign_dir / "compile.json")["exit_status"] == 0,
            "Fixture compilation failed")
    require(campaign["timeouts_seconds"] == {"readiness": 20, "process_exit": 20, "cleanup": 5},
            "Unexpected campaign timeouts")
    require((ROOT / "readiness-controls.exit").read_text().strip() == "0" and
            (ROOT / "crash-campaign.exit").read_text().strip() == "0",
            "A campaign command failed")
    for process in ("candidate-build", "crash-campaign"):
        base = ROOT / "process" / process
        plan = read(base / "plan.json")
        status = read(base / "status.json")
        require(status["state"] == "success" and status["exit_status"] == 0 and
                plan["candidate"] == status["candidate"] and
                plan["candidate"]["commit"] == CANDIDATE and
                plan["candidate"]["tree"] == CANDIDATE_TREE,
                f"Missing clean candidate process status: {process}")
    run_ids = set()
    stage_pids = set()
    for attempt in campaign["attempts"]:
        run_id, pids = check_attempt(campaign_dir / "attempts" / attempt["attempt"], attempt)
        run_ids.add(run_id)
        stage_pids.update(pids)
    require(len(run_ids) == 10 and len(stage_pids) == 50,
            "Duplicate fixture identity or process ID in the retained execution")
    print(json.dumps({
        "readiness_controls_verified": check_controls(),
        "sequences_verified": len(run_ids),
        "stage_exits_verified": len(stage_pids),
        "intentional_kill_exits": 30,
        "passing_recovery_exits": 20,
        "matching_recovery_digest_pairs": 10,
        "test_method": TEST,
    }, indent=2))


if __name__ == "__main__":
    main()
