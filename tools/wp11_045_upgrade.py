"""Observe an authorized upgrade from the delivered 0.4.5 APK on a reserved emulator.

The original REL/FI migration scope retains its pinned 0.4.3/0.4.4 predecessors.
These observations supplement that scope and carry no independent acceptance receipt.
"""
import argparse
from pathlib import Path
import re
import subprocess
import sys

from tools.release_engineering.artifact import APPLICATION_ID, CERTIFICATE, apk_identity, expected_product, verify_identity
from tools.release_engineering.checkpoint import authorized
from tools.release_engineering.cli import authorized_release
from tools.release_engineering.common import Rejected, Unavailable, read_json, require, write_json
from tools.release_engineering.evidence import Repository, Trust, environment
from tools.release_engineering.integrations import installed_sha
from tools.release_engineering.migration_contract import CORRUPTIONS, requirements, MIGRATION_FILE
from tools.release_engineering.session_snapshot import validate
from tools.saved_session import MigrationMatrix, SESSION, OBSERVATION, SCENARIOS, expected_phase

DELIVERED_045 = {
    "sha256": "ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca",
    "application_id": APPLICATION_ID, "version_name": "0.4.5", "version_code": 12, "certificate": CERTIFICATE,
}
ARCHIVE = "shared_prefs/completed_deal_archive_v1.xml"
TRAINING = "shared_prefs/cardplay_stats_v1.xml"
SETTINGS = "shared_prefs/table.xml"
PERSISTENT_DIRECTORIES = ("shared_prefs", "files")
DEVICE_DEADLINE = 5400


def verify_upgrade_inputs(previous, candidate_product):
    verify_identity(previous, DELIVERED_045)
    require(candidate_product["application_id"] == APPLICATION_ID and candidate_product["certificate"] == CERTIFICATE and
            candidate_product["version_name"] == "0.4.6" and candidate_product["version_code"] > DELIVERED_045["version_code"],
            "WP11 requires 0.4.6, the established signer and a versionCode higher than the delivered 0.4.5")


def persistent_files(device):
    files = {}
    for directory in PERSISTENT_DIRECTORIES:
        # Inspect disposable test-owned app data and retain only path and digest.
        names = device.shell(f"run-as {APPLICATION_ID} sh -c 'if [ -d {directory} ]; then find {directory} -type f; fi'")
        for name in sorted(names.splitlines()):
            require(re.fullmatch(rf"{directory}/[A-Za-z0-9./_-]+", name) and ".." not in name.split("/")
                    and name not in files, "unexpected file in disposable app data inventory")
            if name == OBSERVATION:
                continue
            output = device.shell("run-as", APPLICATION_ID, "sha256sum", name).strip()
            match = re.fullmatch(r"([a-f0-9]{64})\s+" + re.escape(name), output)
            require(match, "app-private file hash was unavailable")
            files[name] = match[1]
    return files


def same_retained_files(before, after):
    missing = sorted(name for name, value in before.items() if name != SESSION and after.get(name) != value)
    require(not missing, "data changed during restoration: " + ", ".join(missing))


class DeliveredPredecessorMatrix(MigrationMatrix):
    predecessor_snapshot_version = 2

    def __init__(self, repository, candidate, context, output, trust):
        previous = Path(context["delivered_045_apk"])
        identity = apk_identity(previous)
        verify_upgrade_inputs(identity, expected_product(repository, candidate))
        super().__init__(repository, candidate, context, output, trust)
        self.old["0.4.5"] = previous
        self.predecessors["0.4.5"] = identity
        self.retention_count = 0
        self.retention = None

    def before(self, case):
        prior, installation = self.fresh(case, predecessor="0.4.5")
        prepare = "prepare045UpgradeData" if case == "MIG-06" else "preparePosition"
        observed = self.instrument(case, prepare, prior)
        saved, stats = self.device.session(), self.device.stats()
        validate(saved, self.predecessor_snapshot_version)
        expected_phase(case, saved, observed)
        require(saved["number"] == 1 and len(stats) == len(saved["rounds"]),
                "expected a real, isolated production pool")
        before = persistent_files(self.device)
        require(SESSION in before and SETTINGS in before, "the predecessor did not persist its pool and settings")
        if case == "MIG-06":
            require({ARCHIVE, TRAINING} <= before.keys(), "missing genuine predecessor training or completed archive")
        self.upgrade(installation)
        require(installed_sha(self.device) == self.new["sha256"], "installed replacement has the wrong bytes")
        after_replacement = persistent_files(self.device)
        require(after_replacement == before, "in-place APK replacement changed persistent files")
        view = None
        if case == "MIG-06":
            view = self.instrument(case, "verify045ArchiveAfterUpgrade", self.new)
            require(view.get("predecessorArchiveReopened") is True and view.get("competitiveSnapshotUnchanged") is True,
                    "the prior archive did not reopen as isolated training")
        self.retention_count += 1
        path = self.output / "retained-data" / f"{self.retention_count:02}-{case}.json"
        record = {"case": case, "before": before, "after_replacement": after_replacement,
                  "after_restore": None, "archive_reopen": view, "same_uid_and_first_install_time": True}
        write_json(path, record)
        self.retention = path, record
        return prior, installation, saved, observed, stats

    def equal_restore(self, case, before, prior, *, version=None):
        logical = super().equal_restore(case, before, prior, version=version)
        if self.retention is not None:
            path, record = self.retention
            require(record["case"] == case, "restoration does not match the recorded upgrade")
            record["after_restore"] = persistent_files(self.device)
            write_json(path, record)
            same_retained_files(record["before"], record["after_restore"])
            self.retention = None
        return logical


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--context", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        context = read_json(args.context)
        repository = Repository(Path.cwd())
        candidate = repository.candidate(repository.git("rev-parse", "HEAD").decode().strip())
        repository.checkout(candidate)
        output = args.output.resolve()
        require(not output.is_relative_to(Path.cwd()), "device evidence belongs outside the source checkout")
        grant = authorized_release(candidate, context["authorization"], context["trust"])
        authorized(grant, "device_verify", DEVICE_DEADLINE, {})
        requirements(Path(MIGRATION_FILE))
        matrix = DeliveredPredecessorMatrix(repository, candidate, context, output, Trust(read_json(context["trust"])))
        output.mkdir(parents=True, exist_ok=False)
        write_json(output / "inputs.json", {"candidate": candidate, "predecessor": DELIVERED_045,
                   "candidate_apk": matrix.new, "instrumentation_sha256": matrix.instrument_hash,
                   "device_serial": matrix.device.serial, "snapshot": matrix.snapshot, "environment": environment(),
                   "device": {prop: matrix.device.shell("getprop", prop).strip() for prop in
                              ("ro.build.fingerprint", "ro.build.version.sdk", "ro.product.cpu.abilist")},
                   "independent_attestation": False})
        matrix.capture_clean_fixture()
        observed = matrix.run()
        cases = observed["cases"]
        require(set(cases) == set(SCENARIOS) and all(len(rows) == (len(CORRUPTIONS) if key == "MIG-08" else 1)
                                                 for key, rows in cases.items()), "incomplete signed 0.4.5 upgrade matrix")
        write_json(output / "local-observations.json", {"candidate": candidate, "cases": sorted(cases),
                   "fixtures": matrix.retention_count, "instrumentation_invocations": matrix.observations,
                   "independent_attestation": False, "exit_status": 0})
    except (Rejected, Unavailable, OSError, subprocess.SubprocessError, KeyError) as error:
        print(str(error), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
