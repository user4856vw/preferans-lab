"""Additional migration acceptance obligations. The original atomic contract remains intact."""
from pathlib import Path

from .artifact import APPLICATION_ID, CERTIFICATE, PREDECESSORS
from .common import digest, fields, file_sha, read_json, require
from .session_snapshot import position

MIGRATION_FILE = "release/atomic/migration/requirements-v1.json"
MIGRATION_PIN = "732b4a01cfcd7f142c3c6d9dab635bf5c7973dd8974f52575b2e79674af8dd01"
CASE_IDS = {f"MIG-{i:02}" for i in range(1, 11)}
FINDING_IDS = {f"MIG-AUD-{i:02}" for i in range(1, 7)}
CORRUPTIONS = ("malformed", "missing-field", "invalid-type", "inconsistent-history")
PHASES = dict(zip(sorted(CASE_IDS), ("unfinished-auction", "partial-discard", "ordinary-contract",
    "misere", "raspas", "completed-deal", "paused-autoplay", "corrupt-session", "deleted-session",
    "interrupted-recovery"), strict=True))


def requirements(path):
    require(file_sha(path) == MIGRATION_PIN, "supplemental migration acceptance requirements changed")
    document = read_json(path)
    fields(document, "version cases findings local_scope sources", "migration contract")
    require(document["version"] == 1 and document["cases"].keys() == CASE_IDS and
            document["findings"].keys() == FINDING_IDS and
            all(row["phase"] == PHASES[key] for key, row in document["cases"].items()),
            "mandatory migration inventory is incomplete")
    return document


def verify_matrix(matrix, candidate, apk_sha256, *, expected_predecessor=None):
    fields(matrix, "version candidate cases", "Android migration matrix")
    require(type(matrix["version"]) is int and matrix["version"] == 1 and matrix["candidate"] == candidate,
            "migration matrix is stale or unrelated")
    require(isinstance(matrix["cases"], dict) and matrix["cases"].keys() == CASE_IDS,
            "incomplete genuine Android migration matrix")
    for case, results in matrix["cases"].items():
        require(type(results) is list and len(results) == (4 if case == "MIG-08" else 1),
                f"{case} missing required disposable fixture runs")
        for index, row in enumerate(results):
            verify_case(case, row, apk_sha256, index, expected_predecessor=expected_predecessor)
    return matrix


def verify_case(case, row, apk_sha256, index, *, expected_predecessor=None):
    fields(row, "predecessor candidate_apk instrumentation_sha256 installed phase before_position after_position fixture_counts "
                "public_boundary pause before_sha256 expected_sha256 after_sha256 fault settlement", case)
    require(row["phase"] == PHASES[case] and row["public_boundary"] is True and
            all(digest(row[key]) for key in ("before_sha256", "expected_sha256", "after_sha256",
                                            "instrumentation_sha256")), f"{case} missing observed phase or hashes")
    old, new = row["predecessor"], row["candidate_apk"]
    apk_fields = "sha256 application_id version_code version_name certificate"
    fields(old, apk_fields, "predecessor APK")
    fields(new, apk_fields, "candidate APK")
    if expected_predecessor is None:
        code = 11 if case == "MIG-07" else 10
        checksum, version = PREDECESSORS[code]
        expected_predecessor = {"sha256": checksum, "application_id": APPLICATION_ID, "version_code": code,
                                "version_name": version, "certificate": CERTIFICATE}
    require(old == expected_predecessor and digest(apk_sha256) and new["sha256"] == apk_sha256
            and new["application_id"] == APPLICATION_ID and type(new["version_code"]) is int
            and new["version_code"] > expected_predecessor["version_code"] and new["certificate"] == CERTIFICATE,
            f"{case} APK identity does not match the candidate or signed predecessor")
    require(row["installed"] == {"application_id": APPLICATION_ID, "version_code": new["version_code"],
                                  "version_name": new["version_name"], "same_installation": True}
            and row["installed"]["same_installation"] is True, f"{case} installation changed")
    pause = row["pause"]
    fields(pause, "before after auto_history_before auto_history_after samples_before samples_after", "pause observation")
    require(all(type(pause[k]) is bool for k in ("before", "after", "auto_history_before", "auto_history_after"))
            and pause["samples_before"] == pause["samples_after"] == 8,
            f"{case} missing pause and solver budget observations")
    if case == "MIG-07":
        require(all(pause[k] is True for k in ("before", "after", "auto_history_before", "auto_history_after")),
                "stopped predecessor automatic play did not remain paused after upgrade")
    before, after = row["before_position"], row["after_position"]
    position(before)
    position(after)
    counts = row["fixture_counts"]
    fields(counts, "bids defence played selected", "fixture action counts")
    require(all(type(counts[k]) is int and 0 <= counts[k] <= limit
                for k, limit in (("bids", 60), ("defence", 2), ("played", 30), ("selected", 2))),
            f"{case} invalid public fixture measurements")
    if case == "MIG-01":
        phase_ok = before["phase"] == 0 and before["actor"] == 0 and counts["bids"] > 0 and counts["played"] == 0
    elif case == "MIG-02":
        phase_ok = before["phase"] == 1 and before["actor"] == 0 and counts["selected"] == 1 and counts["played"] == 0
    elif case == "MIG-06":
        phase_ok = before["done"] and not before["unplayed"] and sum(before["tricks"]) == 10 and counts["played"] == 30
    else:
        phase_ok = before["phase"] == 2 and not before["done"] and 3 <= counts["played"] < 30 and sum(before["tricks"]) >= 1
        if case == "MIG-04":
            phase_ok = phase_ok and before["bid"] == 15
        elif case == "MIG-05":
            phase_ok = phase_ok and before["raspas"]
        elif case != "MIG-07":
            phase_ok = phase_ok and 0 <= before["bid"] <= 25 and before["bid"] != 15 and not before["raspas"]
    require(phase_ok, f"{case} observed position differs from the required phase")
    if case == "MIG-09":
        require(row["expected_sha256"] != row["after_sha256"] and row["settlement"] is None and
                row["fault"] == {"confirmed": True, "rejected": True, "replacement_launch_did_not_pass": True},
                "genuine deletion did not block restoration")
        return
    require(row["expected_sha256"] == row["after_sha256"] and before == after,
            f"{case} restored position changed before continuation")
    settled = row["settlement"]
    fields(settled, "deals statistics tricks unplayed exactly_once", "post-upgrade settlement")
    require(settled["exactly_once"] is True and type(settled["deals"]) is int and settled["deals"] > 0
            and settled["statistics"] == settled["deals"] and type(settled["unplayed"]) is bool
            and settled["tricks"] == (0 if settled["unplayed"] else 10), f"{case} invalid exact settlement evidence")
    expected = None
    if case == "MIG-08":
        expected = {"variant": CORRUPTIONS[index], "confirmed": True, "rejected": True, "original_recovered": True}
    if case == "MIG-10":
        expected = {"confirmed": True, "terminated": True, "partial_write_recovered": True,
                    "statistics_repaired_once": True, "unfinished_public_boundary": True}
    require(row["fault"] == expected, f"{case} missing actual fault or recovery observations")
