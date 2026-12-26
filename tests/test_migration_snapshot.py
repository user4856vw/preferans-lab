"""Comparator schema and ordered replay regressions. These are local unit fixtures."""
from copy import deepcopy
from pathlib import Path
import re
import subprocess
import unittest
from unittest.mock import Mock

from tools.release_engineering.artifact import package_metadata
from tools.release_engineering.common import Rejected
from tools.release_engineering.integrations import installed_sha
from tools.release_engineering.session_snapshot import (
    SessionLost, V1_FIELDS, V2_FIELDS, V2_POLICY_FIELDS, expected_upgrade, parse, restore_check,
)


PREDECESSORS = ("3fe2880babf683851040d97530d87fca238b361f", "45a13e59ef95f81bd454591793e625fed57e1f34")
SOURCE = "app/src/main/java/org/preferanslab/TableActivity.java"


def snapshot():
    return {
        "version": 1, "modernBotPolicy": True, "profile": 0, "streak": 0,
        "initialMountain": [0, 0, 0], "seed": 100, "analysis": 200, "leader": 1,
        "number": 2, "declared": 1, "discard": 3, "selected": 0, "open": False,
        "revealUnplayed": False, "recorded": False, "hint": True, "autoUsed": True,
        "adviceLog": [{"kind": "card-estimates", "phase": 2, "seat": 0, "auctionPrefix": [1, -1, -1],
                        "defencePrefix": [0, 1], "playPrefix": [4, 17], "selected": 0,
                        "confirmedDiscard": 3, "declared": 1, "samples": 8, "openMisere": False,
                        "payload": {"recommendation": 18, "worlds": 8, "exact": False,
                                    "estimates": [{"card": 18, "mean": 1.5, "zero": 2, "votes": 3}]}}],
        "adviceLogTruncated": False, "auction": [1, -1, -1], "defence": [0, 1], "path": [4, 17, 18],
        "pool": [2, 0, 0], "mountain": [0, 0, 0], "whists": [[0] * 3 for _ in range(3)],
        "rounds": [{"number": 1, "contract": "6 NT", "settlement": {
            "pool": [2, 0, 0], "mountain": [0, 0, 0], "whists": [[0] * 3 for _ in range(3)]}}],
    }


def changed(value):
    if type(value) is bool:
        return not value
    if isinstance(value, int):
        return value + 1
    if isinstance(value, list):
        return [*value, 1]
    raise AssertionError("unhandled mutation fixture")


class MigrationSnapshotTest(unittest.TestCase):
    def test_every_mandatory_field_changed_and_removed(self):
        for version in (1, 2):
            before = snapshot() if version == 1 else expected_upgrade(snapshot())
            expected = expected_upgrade(before, version)
            self.assertEqual(restore_check(before, expected, source_version=version), expected)
            for key, value in expected.items():
                with self.subTest(version=version, field=key, fault="change"):
                    damaged = {**expected, key: changed(value)}
                    with self.assertRaises(SessionLost):
                        restore_check(before, damaged, source_version=version)
                with self.subTest(version=version, field=key, fault="deletion"):
                    damaged = {k: v for k, v in expected.items() if k != key}
                    with self.assertRaises(SessionLost):
                        restore_check(before, damaged, source_version=version)
            for key in before:
                with self.subTest(source_version=version, changed=key):
                    with self.assertRaises(SessionLost):
                        restore_check({**before, key: changed(before[key])}, expected, source_version=version)
                with self.subTest(source_version=version, missing=key):
                    with self.assertRaises(SessionLost):
                        restore_check({k: v for k, v in before.items() if k != key}, expected,
                                      source_version=version)

    def test_strict_serialization_version_and_numeric_types(self):
        for raw in ('{"version":2,"version":2}', '{"version":NaN}', '{"version":2} trailing', "{"):
            with self.subTest(raw=raw), self.assertRaises(SessionLost):
                parse(raw)
        before = snapshot()
        self.assertEqual(parse('{"version":2}'), {"version": 2})
        for key, value in (("version", 3), ("seed", True), ("autoUsed", 1), ("selected", 1.0)):
            with self.subTest(key=key), self.assertRaises(SessionLost):
                restore_check(before, {**expected_upgrade(before), key: value})

    def test_exact_histories_and_derived_actor_tricks(self):
        before = snapshot()
        observed = {"phase": 2, "actor": 1, "tricks": [1, 0, 0], "bid": 1,
                    "mode": 1, "raspas": False, "done": False, "unplayed": False}
        expected = expected_upgrade(before)
        self.assertEqual(restore_check(before, dict(reversed(list(expected.items()))), before_position=observed,
                                       after_position=deepcopy(observed)), expected)
        for key, value in (("path", [4, 17, 18, 19]), ("path", [17, 4, 18]), ("auction", [1, -1, -1, 2]),
                           ("defence", [1, 0]), ("discard", 12), ("number", 3),
                           ("pool", [2, 1, 0]), ("hint", False), ("paused", False), ("autoUsed", False)):
            with self.subTest(field=key), self.assertRaises(SessionLost):
                restore_check(before, {**expected, key: value}, before_position=observed, after_position=observed)
        for key, value in (("actor", 2), ("tricks", [0, 1, 0]), ("tricks", [True, 0, 0])):
            with self.subTest(derived=key), self.assertRaises(SessionLost):
                restore_check(before, expected, before_position=observed, after_position={**observed, key: value})
        modified = deepcopy(expected)
        modified["adviceLog"][0]["payload"]["exact"] = 0
        with self.assertRaises(SessionLost):
            restore_check(before, modified)

    def test_versioned_pause_transition(self):
        before = snapshot()
        expected = expected_upgrade(before)
        self.assertTrue(expected["paused"])
        self.assertTrue(expected["autoUsed"])
        self.assertFalse(expected_upgrade({**before, "autoUsed": False})["paused"])
        self.assertEqual(restore_check(expected, expected, source_version=2), expected)
        with self.assertRaises(SessionLost):
            restore_check(before, before)

    def test_schema_matches_both_production_writers(self):
        sources = [(1, subprocess.check_output(["git", "show", f"{revision}:{SOURCE}"], text=True), V1_FIELDS)
                   for revision in PREDECESSORS] + [(2, Path(SOURCE).read_text(), V2_POLICY_FIELDS)]
        for version, source, expected in sources:
            writer = source.split("JSONObject snapshot()", 1)[1].split("void saveSession()", 1)[0]
            self.assertEqual(set(re.findall(r'\.put\("(\w+)"', writer)), expected)
            if version == 1:
                self.assertIn('j.put("version",1)', writer)
            else:
                self.assertIn('j.put("version",SessionSnapshot.VERSION)', writer)
                self.assertRegex(Path(SOURCE.replace("TableActivity", "SessionSnapshot")).read_text(),
                                 r"static final int VERSION = 2;")

    def test_opponent_policy_revision_is_immutable_and_evidence_is_typed(self):
        old = expected_upgrade(snapshot())
        revised = {**old, "opponentPolicyVersion": 2}
        self.assertEqual(restore_check(revised, revised, source_version=2), revised)
        for before, after in ((old, revised), (revised, old),
                              (revised, {**revised, "opponentPolicyVersion": 1}),
                              (revised, {**revised, "modernBotPolicy": False}),
                              (revised, {**revised, "opponentPolicyVersion": "2"})):
            with self.assertRaises(SessionLost):
                restore_check(before, after, source_version=2)
        row = {"mode": 1, "discard": 12, "histogram": [0]*8+[32,0,0]}
        result = {"worlds": 32, "uniqueWorlds": 32, "policy": "pickup-success-then-level-v2",
                  "legalDiscards": 66, "recommendedDiscard": 12, "recommendedBid": 13,
                  "successes": 32, "candidateKeys": 1, "ddRequests": 32, "rows": [row]}
        event = {**deepcopy(old["adviceLog"][0]), "kind": "auto-discard", "samples": 32,
                 "payload": {"recommendedDiscard": 12, "recommendedBid": 13, "worlds": 32,
                             "successes": 32, "result": result}}
        revised["adviceLog"] = [event]
        self.assertEqual(restore_check(revised, revised, source_version=2), revised)
        for key, value in (("uniqueWorlds", 31), ("worlds", 8), ("successes", 33), ("policy", "wrong")):
            invalid = deepcopy(revised)
            invalid["adviceLog"][0]["payload"]["result"][key] = value
            with self.assertRaises(SessionLost):
                restore_check(invalid, invalid, source_version=2)
        invalid = deepcopy(revised)
        invalid["adviceLog"][0]["payload"]["result"]["rows"][0]["histogram"][8] = 31
        with self.assertRaises(SessionLost):
            restore_check(invalid, invalid, source_version=2)

    def test_instrumentation_metadata_permits_absent_release_version(self):
        test = "package: name='org.preferanslab.test' versionCode='' versionName=''"
        app = "package: name='org.preferanslab' versionCode='12' versionName='0.4.5'"
        self.assertEqual(package_metadata(test, instrumentation=True),
                         {"application_id": "org.preferanslab.test", "version_code": None, "version_name": ""})
        self.assertEqual(package_metadata(app),
                         {"application_id": "org.preferanslab", "version_code": 12, "version_name": "0.4.5"})
        with self.assertRaises(Rejected):
            package_metadata(test)
        with self.assertRaises(Rejected):
            package_metadata(app, instrumentation=True)

    def test_installed_apk_hash_handles_android_randomized_install_paths(self):
        device = Mock()
        path = "/data/app/~~R6X1_a-=/_/org.preferanslab.test-22+3==/base.apk"
        fingerprint = "9" * 64
        device.shell.side_effect = [f"package:{path}\n", f"{fingerprint}  {path}\n"]
        self.assertEqual(installed_sha(device, "org.preferanslab.test"), fingerprint)
        device.shell.assert_called_with("sha256sum", path)
        for unsafe in (["package:/data/a.apk; unwanted"], ["package:/data/a.apk\npackage:/data/b.apk"],
                       ["package:/data/a.apk", ""]):
            device.shell.side_effect = unsafe
            with self.assertRaises(Rejected):
                installed_sha(device)
