#!/usr/bin/env python3
"""Check exact WP10 test identities and preserved accepted corpus sets."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

source, local, research = map(Path, sys.argv[1:])
prior = "7383607ef34966f0ca443397994eb20c5511c460"
prefix = "docs/releases/0.4.6/stage-iv/archive-corrections/final"
added = {
    "OtkStageFourArchiveProbe": (
        "impossiblePartialTrickCountRejectedBeforePublication",
        "logicallyFalseCommittedOutcomeRejectedOnRecovery",
        "orphanPublishedPartialOutsideCheckpointRejected",
        "checkpointCannotRollBackRecordedResourceTime",
        "publicationCannotRollBackReservedResourceTime",
    ),
    "StageTenCompatibilityVerification": (
        "unidentifiedInterruptedJournalIsInspectableWithoutMutationOrResume",
        "sameEngineCanRecoverAndContinueWithExactIndexedDeal",
        "incompatibleBuildCannotMutateEvenAfterVerifiedReplay",
        "unfinishedInitializationIsInvisibleAndNeverSubstitutesAnotherRun",
    ),
    "StageTenDataVerification": (
        "mixedCountersAndUnknownLegacyRemainDisjointAcrossRepeatedReads",
        "committedLedgerBridgesInterruptedIndexingAndLegacyBytesSurviveReads",
        "abortedIndexRepairLeavesEveryPreviouslyCommittedRecordIntact",
        "verifiedExportUsesExactUtf8AndPreservesCollisionAndInterruptedFiles",
        "batchPartialExportsNeverContainUnfinishedHandsOrInventedEvaluationCounts",
        "openingAndImportingPairedReplayNeverReplacesTheTrainingDraft",
    ),
    "StageTenLayoutVerification": (
        "bilingualFormsFitCompactPortraitWideLandscapeAndTabletAtLargeFont",
        "experimentFormSurvivesRecreationWithoutLaunchingAWorker",
        "englishHomeRoutesToTheUnifiedStatisticsAndSettings",
    ),
}


def git(*args):
    return subprocess.check_output(["git", "-C", str(source), *args])


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def unique(items):
    require(len(items) == len(set(items)), "Duplicate test/corpus identity")
    return set(items)


def read(path):
    return json.loads(path.read_bytes())


def previous(name):
    return json.loads(git("show", f"{prior}:{prefix}/{name}"))


def collect_events(text, event):
    return unique(re.findall(rf"^HOST_{event} org\.preferanslab\.(\S+)$", text, re.M))


expected_added = {f"{cls}#{method}" for cls, methods in added.items() for method in methods}
previous_host = previous("raw/local/migration-local/test-inventory.json")
current_host = read(local / "migration-local/test-inventory.json")
require(previous_host.keys() == current_host.keys(), "Host execution lane changed")
for lane, identities in previous_host.items():
    expected = unique(identities) | (expected_added if lane == "robolectric" else set())
    require(unique(current_host[lane]) == expected, f"Changed test inventory in {lane}")
hostlog = (local / "migration-local/robolectric.log").read_text()
require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)", hostlog, re.M), "Incomplete host run")
for event in ("DISCOVERED", "TEST", "PASSED"):
    require(collect_events(hostlog, event) == set(current_host["robolectric"]), f"Host {event} mismatch")

inventory = previous("INVENTORY.json")
native_rows = ET.parse(local / "native/ctest.xml").findall(".//testcase")
native = unique([node.attrib["name"] for node in native_rows])
require(native == set(inventory["native_ids"]), "Native inventory changed")
require(all(all(child.tag in {"properties", "system-out", "system-err"} for child in node)
            for node in native_rows), "Skipped or failed native case")
faults = read(local / "fault/results.json")["tests"]
require(set(faults) == set(inventory["controller_fault_ids"]) and
        all(row["status"] == "pass" for row in faults.values()), "Fault check mismatch")
android = unique((local / "migration-local/discovery.txt").read_text().splitlines())
require(android == set(inventory["android_discovered_ids"]), "Android discovery changed")

corpus_names = ("docs/releases/0.4.6/stage-ii/corrections/corpus/index.json",
                "app/src/main/assets/training-library.json")
hashes = {}
for path in corpus_names:
    current = (source / path).read_bytes()
    require(current == git("show", f"{prior}:{path}"), f"Corpus bytes changed: {path}")
    hashes[path] = hashlib.sha256(current).hexdigest()
registered = unique([row["id"] for row in read(source / corpus_names[0])["cases"]])
playable = unique([row["id"] for row in read(source / corpus_names[1]) if "hands" in row or "auction" in row])
require(registered == set(inventory["registered_corpus_ids"]) and len(registered) == 331, "Registered corpus differs")
require(playable == set(inventory["playable_catalogue_ids"]) and len(playable) == 164, "Playable corpus differs")
require(set(inventory["source_only_exercises"]) <= registered - playable, "Source exercise reclassified")
require({"AK-BEAUTY-006", "AK-CALC-009"} <= playable, "Recovered playable cases absent")
rows = read(research / "results.json")["cases"]
executed = unique([r["id"] for r in rows if not r["id"].endswith(("-build", "-configure", "-compile"))])
require(len(rows) == 59 and all(r["exit_status"] == 0 for r in rows) and
        executed == set(inventory["research_executed_ids"]), "Research execution inventory changed")
require(git("hash-object", "tests/host-verification/OtkStageFourArchiveProbe.java").decode().strip()
        == "a10b38a5f254f87fa4d5800f8ed8ee9127819b63", "Reviewer probe changed bytes")
expect_unchanged = [path for path in git("ls-tree", "-r", "--name-only", prior, "tests", "app/src/test",
                                       "app/src/androidTest").decode().splitlines()
                    if path not in {"tests/host-verification/run-host.sh", "tests/host-verification/compile-java.sh"}]
require(not git("diff", "--name-only", prior, "HEAD", "--", *expect_unchanged),
        "Previously registered test sources or fixtures changed")

print(json.dumps({
    "candidate": dict(zip(("commit", "tree"), git("rev-parse", "HEAD", "HEAD^{tree}").decode().splitlines())),
    "prior_evidence": prior, "registered_passed": len(native) + len(faults) + sum(map(len, current_host.values())),
    "host_lanes": current_host, "host_added": sorted(expected_added), "host_removed": [],
    "native_ids": sorted(native), "controller_fault_ids": sorted(faults), "skipped": 0, "undiscovered": 0, "failed": 0,
    "android_discovered_ids": sorted(android), "android_executed": 0,
    "registered_corpus_ids": sorted(registered), "playable_catalogue_ids": sorted(playable),
    "corpus_added": [], "corpus_removed": [], "playable_added": [], "playable_removed": [],
    "corpus_file_sha256": hashes, "source_only_exercises": inventory["source_only_exercises"],
    "research_executed_ids": sorted(executed), "research_total_steps": len(rows),
}, indent=2, ensure_ascii=False))
