"""Offline controls for the revised candidate caller, pinned inputs and public evidence."""
import argparse
import ast
from hashlib import sha256
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

import yaml
from tools.release_engineering.common import Rejected

PARSER = argparse.ArgumentParser(add_help=False)
PARSER.add_argument("--product", type=Path, required=True)
ARGS, OTHER = PARSER.parse_known_args()
ROOT = Path.cwd()
PRODUCT = ARGS.product.resolve()
SCRIPTS = ROOT / ".github/scripts"
LOCK = ROOT / ".github/wp11-device-supply-009"
SOURCE = "4d4036ef51357056db4e7593023c5c500cd38cb5"
PREVIOUS = "5dc9d296904293e3469aceb10b67bd1385c1ce88"


def imported(name):
    spec = importlib.util.spec_from_file_location(name, SCRIPTS / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


evidence = imported("wp11-device-evidence-009")
supply = imported("wp11-device-supply-009")


class CandidateSupplyControls(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.temp = Path(temp.name)

    def test_exact_source_and_real_supply_hashes(self):
        source = supply.load_inputs(LOCK / "supply.json", PRODUCT, LOCK / "verification-metadata.xml",
                                    SCRIPTS / "wp11-device-dependencies.init.gradle")
        self.assertEqual(source["product"]["commit"], SOURCE)
        self.assertEqual(len(source["archives"]), 11)
        self.assertEqual(sum(row["size"] for row in source["archives"]), 3466705933)
        self.assertEqual(len(supply.maven_inputs(LOCK / "maven-inputs.tsv")), 457)
        self.assertEqual(supply.file_sha(LOCK / "verification-metadata.xml"), source["gradle_metadata_sha256"])

    def test_altered_supply_archive_url_and_build_inputs_are_rejected(self):
        original = self.temp / "supply.json"
        s = json.loads((LOCK / "supply.json").read_text())
        inputs = self.temp / "maven-inputs.tsv"
        inputs.write_bytes((LOCK / "maven-inputs.tsv").read_bytes())
        for changed in ("archive-url", "source-file"):
            data = json.loads(json.dumps(s))
            if changed == "archive-url":
                data["archives"][0]["url"] = "https://unapproved.example/download.bin"
            else:
                data["build_inputs"]["CMakeLists.txt"] = "d" * 64
            original.write_text(json.dumps(data))
            with self.subTest(changed=changed), self.assertRaises(Rejected):
                supply.load_inputs(original, PRODUCT, LOCK / "verification-metadata.xml",
                                   SCRIPTS / "wp11-device-dependencies.init.gradle")

    def test_real_zip_extraction_denies_path_escape(self):
        archive = self.temp / "good.zip"
        root = self.temp / "root"
        root.mkdir()
        with ZipFile(archive, "w") as bundle:
            bundle.writestr("pkg/tool", b"known test bytes")
        supply.unpack_zip(archive, root)
        self.assertEqual((root / "pkg/tool").read_bytes(), b"known test bytes")
        archive = self.temp / "bad.zip"
        with ZipFile(archive, "w") as bundle:
            bundle.writestr("../outside", b"not a real credential or tool")
        with self.assertRaisesRegex(ValueError, "archive member"):
            supply.unpack_zip(archive, root)
        self.assertFalse((self.temp / "outside").exists())

    def test_pinned_maven_mirror_rejects_substitution_and_unknown_file(self):
        index = self.temp / "input.tsv"
        fixture = b"small benign Maven fixture"
        value = sha256(fixture).hexdigest()
        index.write_text(f"org.example\tdemo\t1\tdemo-1.jar\t{value}\t{len(fixture)}\t"
                         "https://maven-central.storage-download.googleapis.com/maven2/org/example/demo/1/demo-1.jar\n")
        metadata = self.temp / "verification-metadata.xml"
        metadata.write_text(f"""<verification-metadata xmlns="https://schema.gradle.org/dependency-verification"><configuration><verify-metadata>true</verify-metadata>
<verify-signatures>false</verify-signatures></configuration><components><component group="org.example"
name="demo" version="1"><artifact name="demo-1.jar"><sha256 value="{value}"/></artifact></component></components>
</verification-metadata>""")
        items = supply.maven_inputs(index)
        supply.materialize_maven(self.temp, items, fetch=lambda row, path: path.write_bytes(fixture))
        self.assertEqual(len(supply.verify_maven(self.temp, metadata, supply.file_sha(metadata), items)), 1)
        location = self.temp / "maven/org/example/demo/1"
        extra = location / "unapproved.jar"
        extra.write_bytes(fixture)
        with self.assertRaisesRegex(ValueError, "extra or unsealed"):
            supply.verify_maven(self.temp, metadata, supply.file_sha(metadata), items)
        extra.unlink()
        (location / "demo-1.jar").write_bytes(fixture + b" substitution")
        with self.assertRaisesRegex(ValueError, "unverified Android dependency"):
            supply.verify_maven(self.temp, metadata, supply.file_sha(metadata), items)

    def test_reviewed_workflow_preserves_scope_and_only_uploads_allowlisted_files(self):
        file = ROOT / ".github/workflows/android-ui.yml"
        current = yaml.load(file.read_text(), Loader=yaml.BaseLoader)
        old = yaml.load(subprocess.check_output(["git", "show", PREVIOUS + ":.github/workflows/android-ui.yml"]),
                        Loader=yaml.BaseLoader)
        self.assertEqual(current["on"], old["on"])
        for name in ("emulator", "wp11-hosted"):
            self.assertEqual(current["jobs"][name], old["jobs"][name])
        job = current["jobs"]["wp11-device-candidate"]
        self.assertEqual(job["if"], old["jobs"]["wp11-device-candidate"]["if"])
        self.assertEqual(job["timeout-minutes"], "265")
        self.assertEqual(job["permissions"], {"contents": "read", "actions": "read"})
        self.assertNotIn("WP11_DEVICE_SETUP_URL", file.read_text())
        stages = [step["name"] for step in job["steps"] if any(
            "secrets." in value for value in step.get("env", {}).values())]
        self.assertEqual(stages, ["Build one app and test pair with the permanent identity"])
        uploads = [item for item in job["steps"] if item.get("uses", "").startswith("actions/upload-artifact@")]
        self.assertEqual(len(uploads), 2)
        self.assertTrue(all(item["with"]["retention-days"] == "1" for item in uploads))
        self.assertEqual({item.split("/")[-1] for item in uploads[0]["with"]["path"].splitlines()},
                         {"device-observations.json", "SHA256SUMS"})
        self.assertEqual({item.split("/")[-1] for item in uploads[1]["with"]["path"].splitlines()},
                         {"app.apk", "instrumentation.apk", "manifest.json", "SHA256SUMS", "HANDOFF.txt"})
        self.assertTrue(all("*" not in item["with"]["path"] for item in uploads))

    def test_unsigned_prepare_and_signed_build_have_separate_entry_conditions(self):
        path = SCRIPTS / "wp11-device-008.sh"
        subprocess.run(["bash", "-n", str(path)], check=True)
        for script in re.findall(r"python3 - <<'PY'\n(.*?)^PY$", path.read_text(), re.S | re.M):
            ast.parse(script)
        source = path.read_text()
        self.assertIn('supply_step recheck > "$evidence/supply-pre-signing.log"', source)
        self.assertIn('gradle --offline --no-daemon --dry-run', source)
        self.assertIn('gradle --offline --no-daemon --dependency-verification strict', source)
        self.assertIn('supply_step admit > "$evidence/supply-gate.log"', source)
        completed = subprocess.run(["bash", str(path), "qualify"], timeout=5, capture_output=True,
                                   env={"PATH": os.environ["PATH"], "RUNNER_TEMP": str(self.temp),
                                        "GITHUB_WORKSPACE": str(self.temp), "GITHUB_REPOSITORY": "another/repo"})
        self.assertNotEqual(completed.returncode, 0)
        self.assertEqual(list(self.temp.iterdir()), [])

    def test_missing_repeated_invocation_blocks_even_after_all_52_methods(self):
        expected = set(evidence.read_json(PRODUCT / evidence.INVENTORY)["compiled_and_discovered"])
        migration, device, saf = evidence.method_inventory(expected)
        self.assertEqual((len(migration), len(device), len(saf)), (76, 26, 6))
        self.assertEqual(sum(key.startswith("migration/") for key in migration), 70)
        art = "a" * 64
        tst = "b" * 64
        private = self.temp / "evidence"
        private.mkdir()
        all_markers = []
        for name in migration:
            all_markers.append(private / (name + ".json"))
        for name in device:
            all_markers.append(private / name / "status.json")
        for name in saf:
            all_markers.append(private / (name + ".json"))
        for marker in all_markers:
            marker.parent.mkdir(parents=True, exist_ok=True)
            marker.write_text("private synthetic example excluded from any public report")
        (private / "migration/migration-matrix.json").write_text("fixture")
        for stage, phase in (("qualification", "native-assets"), ("build", "pair-identity")):
            (private / (stage + ".json")).write_text(json.dumps(
                {"phase": phase, "state": "passed", "exit_status": 0}))
        (self.temp / "pair").mkdir()
        (self.temp / "pair/manifest.json").write_text("synthetic marker")
        with patch.object(evidence, "approved_pair", return_value={"app":{"sha256":art},"instrumentation":{"sha256":tst}}), \
             patch.object(evidence, "redact_migration", return_value={"state":"passed"}), \
             patch.object(evidence, "redact_device", side_effect=lambda _, name, tests, state, args, app, ins: {"state":state}), \
             patch.object(evidence, "redact_saf", return_value={"state":"passed"}), \
             patch.object(evidence, "check_stage", return_value={"state":"success","exit_status":0}), \
             patch.object(evidence, "public_supply", return_value={"state":"verified"}), \
             patch.object(evidence, "public_fixture_matrix", return_value={"state":"passed"}):
            good = evidence.safe_report(self.temp, PRODUCT)
            self.assertEqual((good["verified_method_count"],good["verified_invocation_count"]), (52,108))
            self.assertTrue(good["review_ready"])
            (private / "qualification.json").write_text(json.dumps(
                {"phase": "publisher-inputs", "state": "failed", "exit_status": 1}))
            self.assertFalse(evidence.safe_report(self.temp, PRODUCT)["review_ready"])
            (private / "qualification.json").write_text(json.dumps(
                {"phase": "native-assets", "state": "passed", "exit_status": 0}))
            duplicate_method = next(name for name in migration if name.startswith("migration/") and name.endswith("observeRestoredPosition"))
            (private / (duplicate_method + ".json")).unlink()
            gap = evidence.safe_report(self.temp, PRODUCT)
            self.assertEqual(gap["verified_method_count"], 52)
            self.assertEqual(gap["verified_invocation_count"], 107)
            self.assertEqual(gap["missing_invocations"], [duplicate_method])
            self.assertFalse(gap["review_ready"])

    def test_unrelated_secret_or_log_text_cannot_enter_public_diagnostics(self):
        private = self.temp / "evidence"
        private.mkdir()
        marker = "SYNTHETIC_TEST_SECRET_NOT_FOR_EXPORT"
        (private / "build.log").write_text(marker)
        (private / "permanent.p12").write_text(marker)
        (private / "some_session.snapshot").write_text(marker)
        command = ["python3", str(SCRIPTS / "wp11-device-evidence-009.py"), "--state", str(self.temp)]
        environment = {**os.environ, "PYTHONPATH":str(PRODUCT), "PYTHONDONTWRITEBYTECODE":"1"}
        self.assertEqual(subprocess.run(command, cwd=PRODUCT, env=environment, capture_output=True).returncode, 0)
        public = self.temp / "public-evidence"
        self.assertEqual({f.name for f in public.iterdir()}, {"device-observations.json", "SHA256SUMS"})
        rendered = (public / "device-observations.json").read_text()
        self.assertNotIn(marker, rendered)
        self.assertEqual(json.loads(rendered)["verified_method_count"], 0)
        self.assertFalse(json.loads(rendered)["review_ready"])


if __name__ == "__main__":
    unittest.main(verbosity=2, argv=[__file__, *OTHER])
