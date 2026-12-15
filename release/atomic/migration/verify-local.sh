#!/usr/bin/env bash
# The migration host scope includes the complete archived host regression harness.
set -euo pipefail
out="${ATOMIC_EVIDENCE_DIR:?Use release_guard.py record migration-local}"
export PYTHONDONTWRITEBYTECODE=1
python3 -m unittest discover -s tests -p test_migration_snapshot.py -v 2>&1 | tee "$out/comparator.log"
python3 -m unittest discover -s tests -p test_migration_supervision.py -v 2>&1 | tee "$out/supervision.log"
bash release/atomic/verify-host.sh "$out"
python3 - "$out" <<'PY'
import json
import os
from pathlib import Path
import re
import subprocess
import sys

out = Path(sys.argv[1])
baseline = "fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76"
def discovered(source):
    return set(re.findall(r"@Test\s+public\s+void\s+(\w+)", source))
expected = set()
previous = set()
stage_one = {
    "StageOneSettingsTest": {"sharedSettingsOnBothTablesAndOrientations", "cancelDoesNotTouchPreferencesOrCheckpoint"},
    "StageOneSafControlledTest": {
        "providerWritesPersistedGrantAndReplaysImportedDeal", "collisionsAndAmbiguousResponsesPreserveForeignBytes",
        "unsupportedDescriptorsAndRevokedGrantsFailSafely", "interruptAppAtPublicationBoundary", "recoverStagingAfterProcessRestart",
    },
    "StageOneSafPlatformTest": {"downloadsPickerRoundTripsAcrossRotation"},
}
stage_two = {
    "StageTwoTrainingTest": {"visibleControlsAndCursorSurviveRotation", "closedDraftRestoresPausedWithoutChangingCompetitiveRecords"},
}
stage_four = {
    "StageFourDeviceTest": {"adaptRealSettlementsForLegacyRetirementFault", "terminateAtRetirementCommitBoundary",
        "recoverRetirementInFreshProcess", "rejectConflictingBatchOnDevice",
        "localizedStatisticsRemainReachableAfterRotation", "recoverPublishedResearchDealAndBlockIncompatibleContinuation"},
    "MigrationSessionTest": {"prepare045UpgradeData", "verify045ArchiveAfterUpgrade"},
}
original_migration = {"preparePosition", "prepare044UpgradeData", "verifyArchived044Deal",
    "observeRestoredPosition", "continueAndSettle", "observeMissingSessionLaunch", "rejectsDamagedPersistence"}
staged = stage_one | stage_two | stage_four
checked = set()
for path in Path("app/src/androidTest/java/org/preferanslab").glob("*Test.java"):
    tests = discovered(path.read_text())
    expected.update(f"org.preferanslab.{path.stem}#{i}" for i in tests)
    if path.stem in staged:
        retained = original_migration if path.stem == "MigrationSessionTest" else set()
        assert tests == retained | staged[path.stem], f"Incomplete staged Android suite: {path}"
        checked.add(path.stem)
    else:
        old = subprocess.check_output(["git", "show", f"{baseline}:{path}"], text=True)
        prior = discovered(old)
        assert tests == prior, f"Existing tests changed in {path}"
        previous.update(f"org.preferanslab.{path.stem}#{i}" for i in prior)
plan = (out / "discovery.txt").read_text().splitlines()
assert len(plan) == len(set(plan)), "Duplicate instrumentation identifiers"
assert set(plan) == expected, f"Compiled discovery mismatch: missing {sorted(expected - set(plan))}, extra {sorted(set(plan) - expected)}"
assert {line.split()[0] for line in (out / "fixture-seed-search.log").read_text().splitlines()} == {
    f"MIG-{i:02}" for i in range(1,11)}
assert "testInstrumentationRunner 'org.preferanslab.ApkProofRunner'" in Path("app/build.gradle").read_text()
assert checked == set(staged)
assert len(previous) == 27 and len(plan) == len(previous) + len(original_migration) + sum(map(len, staged.values()))
groups = json.loads((out / "test-inventory.json").read_text())
host = sorted(test for group in groups.values() for test in group)
old_host = json.loads((Path("release/atomic/migration/evidence/migration-local/test-inventory.json")).read_text())
assert len({test for group in old_host.values() for test in group}) == 26
assert {test for group in old_host.values() for test in group} <= set(host)
for suite in ("ArchiveBoundaryVerification", "AutoAcknowledgementVerification"):
    assert any(test.startswith(suite + "#") for test in host), f"Registered host suite failed to run: {suite}"
def names(log):
    return re.findall(r"^(test_\w+)\s+\([^)]+\) \.\.\. ok$", (out / log).read_text(), re.M)
checks = {"migration-comparator": names("comparator.log"), "migration-host": host,
          "migration-instrumentation-discovery": sorted(plan), "migration-supervision-local": names("supervision.log")}
assert len(checks["migration-comparator"]) == 7 and len(checks["migration-supervision-local"]) == 5
Path(os.environ["ATOMIC_REPORT_PATH"]).write_text(json.dumps({"version":1,"tests":{
     key: {"status": "pass", "details": items} for key, items in checks.items()}},sort_keys=True)+"\n")
PY
