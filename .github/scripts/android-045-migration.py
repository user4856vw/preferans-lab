#!/usr/bin/env python3
"""Collect genuine migration observations in the authorized 0.4.5 Android build job."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path.cwd()))

from tools.release_engineering.common import Rejected, Unavailable, require, write_json
from tools.release_engineering.evidence import Repository, environment
from tools.release_engineering.integrations import run_android_case
from tools.release_engineering.migration_contract import verify_matrix
from tools.release_engineering.session_snapshot import equal, validate
from tools.saved_session import MigrationMatrix, RUNNER, TEST_PACKAGE, expected_phase

SNAPSHOT = "preferans-clean-045"
APK = Path("app/build/outputs/apk/debug/app-debug.apk")
INSTRUMENTATION = Path("app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk")
OUTPUT = Path("test-evidence/migration")
FILES = ("shared_prefs/table.xml", "shared_prefs/cardplay_stats_v1.xml")


def digest(value):
    return hashlib.sha256(value).hexdigest()


def upgrade_044(matrix):
    case = "MIG-06"
    old, installation = matrix.fresh(case, predecessor="0.4.4")
    observed = matrix.instrument(case, "prepare044UpgradeData", old)
    before, stats = matrix.device.session(), matrix.device.stats()
    validate(before, 1)
    expected_phase(case, before, observed)
    require(before["number"] == 1 and len(stats) == len(before["rounds"]) == 1,
            "0.4.4 must contain a real completed competitive deal and settlement")
    files = {path: matrix.device.private_bytes(path) for path in FILES}
    require(b'practice_auction/auto/raspas/games' in files[FILES[1]], "missing genuine predecessor training record")
    matrix.upgrade(installation)
    for path, content in files.items():
        require(matrix.device.private_bytes(path) == content, f"upgrade changed {path}")
    _, restored, current = matrix.equal_restore(case, before, observed)
    require(equal(matrix.device.stats(), stats), "0.4.4 statistics differ after restoration")
    for path, content in files.items():
        require(matrix.device.private_bytes(path) == content, f"app restoration changed {path}")
    archive = matrix.instrument(case, "verifyArchived044Deal", matrix.new)
    require(archive["archiveOperations"] is True and archive["competitiveSnapshotUnchanged"] is True
            and equal(matrix.device.session(), restored) and equal(matrix.device.stats(), stats),
            "archive replay changed the migrated pool or statistics")
    settlement = matrix.finish(case, restored, stats)
    require(matrix.device.private_bytes(FILES[1]) == files[FILES[1]],
            "competitive continuation changed the migrated training records")
    from tools.release_engineering.session_snapshot import fingerprint
    proof = {
        "previous": old, "candidate": matrix.candidate, "apk": matrix.new,
        "instrumentation_sha256": matrix.instrument_hash, "same_installation": True,
        "real_settings_and_training_sha256": {path: digest(content) for path, content in files.items()},
        "competitive_before": fingerprint(before, observed["position"], matrix.nonce),
        "competitive_after": fingerprint(restored, current["position"], matrix.nonce),
        "phase": current["position"],
        "archive": archive,
        "settlement": settlement,
        "limitations": ["The signed 0.4.4 predecessor has no completed-deal archive UI. "
                        "A migrated real deal is saved, reopened, renamed, replayed and deleted on 0.4.5."],
    }
    write_json(OUTPUT / "upgrade-from-044.json", proof)


def regressions(matrix):
    evidence = Path("test-evidence/android-ui")
    evidence.mkdir(parents=True, exist_ok=True)
    device = matrix.device
    device.install(matrix.apk, upgrade=device.installed())
    device.install(matrix.instrumentation, upgrade=device.installed(TEST_PACKAGE), test_only=True)
    device.package(matrix.new)
    device.shell("settings", "put", "secure", "immersive_mode_confirmations", "confirmed")
    groups = {}
    measured = []
    failures = {}

    def run(group, selection, names):
        started = time.monotonic()
        print(f"{group}: adb -s {device.serial} shell am instrument -w -r -e class {selection} {RUNNER}", flush=True)
        try:
            groups[group] = run_android_case(device, RUNNER, selection, group, names, matrix.new, evidence, measured)
        except (Rejected, Unavailable, OSError, subprocess.TimeoutExpired) as exc:
            failures[group] = str(exc)
        write_json(evidence / "status.json", {"seconds_last": time.monotonic() - started, "failed": failures,
                   "passed": groups, "installed": measured, "exit_status": int(bool(failures))})

    for group in ("DeviceResourceTest", "TableSmokeTest", "EngineDiagnosticsTest", "MascotTest"):
        full = "org.preferanslab." + group
        source = Path(f"app/src/androidTest/java/org/preferanslab/{group}.java").read_text()
        names = {f"{full}#{method}" for method in re.findall(r"@Test\s+public\s+void\s+(\w+)", source)}
        require(names, f"missing existing Android regression inventory for {group}")
        run(group, full, names)
        if group == "TableSmokeTest":
            device.shell("settings", "put", "system", "user_rotation", "0")
            device.shell("settings", "put", "system", "accelerometer_rotation", "1")
    large = {f"org.preferanslab.TableSmokeTest#{method}" for method in
             ("homeMenuTextFits", "tableHeaderLiveBothModes", "completedReviewReadOnlyAndUnplayedPolicy")}
    original = device.shell("settings", "get", "system", "font_scale").strip()
    try:
        device.shell("settings", "put", "system", "font_scale", "1.3")
        run("large-text", ",".join(sorted(large)), large)
    finally:
        if original == "null":
            device.shell("settings", "delete", "system", "font_scale")
        else:
            require(re.fullmatch(r"\d+(?:\.\d+)?", original), "invalid emulator font scale setting")
            device.shell("settings", "put", "system", "font_scale", original)
    require(not failures and len(measured) == 5, "Android UI regressions failed: " + repr(failures))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--regression", action="store_true")
    args = parser.parse_args()
    repository = Repository(Path.cwd())
    candidate = repository.candidate(os.environ["GITHUB_SHA"])
    require(repository.git("rev-parse", "HEAD").decode().strip() == candidate["commit"], "CI checkout drifted")
    require(os.environ["GITHUB_REPOSITORY"] == "user4856vw/preferans-lab"
            and os.environ["GITHUB_EVENT_NAME"] == "workflow_dispatch"
            and os.environ["GITHUB_REF"] == "refs/heads/engineering/0.4.5-consolidated",
            "this release job requires the authorized repository and manual candidate ref")
    serial = os.environ.get("ANDROID_SERIAL")
    if not serial:
        inventory = subprocess.check_output(["adb", "devices"], text=True).splitlines()
        emulator = [line.split()[0] for line in inventory if line.startswith("emulator-") and line.endswith("\tdevice")]
        require(len(emulator) == 1, "expected one disposable emulator")
        serial = emulator[0]
    matrix = MigrationMatrix.observe_hosted_build(repository, candidate, {
        "serial": serial, "clean_emulator_snapshot": SNAPSHOT, "isolated_fixture": True,
        "instrumentation_apk": INSTRUMENTATION,
        "baseline_apk": "ui-proof/upgrade-baseline/app-debug.apk",
        "pause_predecessor_apk": "ui-proof/upgrade-044/app-debug.apk",
    }, OUTPUT, APK)
    if args.regression:
        return regressions(matrix)
    device = matrix.device
    identity = {"adb": device.adb("version").strip(),
                **{name: device.shell("getprop", name).strip() for name in
                   ("ro.build.fingerprint", "ro.build.version.sdk", "ro.product.cpu.abilist")},
                "display": device.shell("wm", "size").strip(), "density": device.shell("wm", "density").strip()}
    OUTPUT.mkdir(parents=True, exist_ok=True)
    write_json(OUTPUT / "execution.json", {
        "candidate": candidate, "artifact": matrix.new, "environment": environment(),
        "device": identity, "run_id": os.environ["GITHUB_RUN_ID"], "snapshot": SNAPSHOT,
        "scope": "hosted-build-observations", "independent_attestation": False,
    })
    require(not device.installed() and not device.installed("org.preferanslab.test"), "runner image is not clean")
    require("OK" in device.adb("emu", "avd", "snapshot", "save", SNAPSHOT, timeout=90).splitlines(),
            "cannot reserve the clean emulator state")
    started = time.monotonic()
    failures = {}
    try:
        try:
            verify_matrix(matrix.run(), candidate, matrix.new["sha256"])
        except (Rejected, Unavailable, OSError, subprocess.TimeoutExpired) as exc:
            failures["MIG-01..MIG-10"] = str(exc)
        try:
            upgrade_044(matrix)
        except (Rejected, Unavailable, OSError, subprocess.TimeoutExpired) as exc:
            failures["0.4.4-in-place"] = str(exc)
    finally:
        require("OK" in device.adb("emu", "avd", "snapshot", "load", SNAPSHOT, timeout=90).splitlines(),
                "post-migration clean reset failed")
        device.adb("wait-for-device", timeout=60)
        require(not device.installed(), "migration fixtures persisted past the disposable snapshot reset")
        write_json(OUTPUT / "status.json", {"seconds": time.monotonic() - started, "failed": failures,
                   "exit_status": int(bool(failures))})
    require(not failures, "Android upgrade observations failed: " + repr(failures))


if __name__ == "__main__":
    try:
        main()
    except (Rejected, Unavailable, OSError, subprocess.TimeoutExpired) as error:
        sys.exit(f"genuine Android verification rejected: {error}")
