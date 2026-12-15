#!/usr/bin/env python3
"""Exercise the real competitive UI across an in-place Android package upgrade."""
import argparse
from copy import deepcopy
import json
import secrets
import subprocess
from pathlib import Path
import re
import sys
import time
from xml.etree import ElementTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.release_engineering.artifact import (
    APPLICATION_ID, CERTIFICATE, apk_identity, expected_product, pair, verify_identity, verify_manifest,
)
from tools.release_engineering.checkpoint import authorized
from tools.release_engineering.common import (
    Rejected, Unavailable, checked, read_json, require, write_json,
)
from tools.release_engineering.evidence import Repository, Trust
from tools.release_engineering.integrations import installed_sha

from tools.release_engineering.migration_contract import CORRUPTIONS, PHASES as SCENARIOS
from tools.release_engineering.session_snapshot import (
    SessionLost, equal, expected_upgrade, fingerprint, parse, restore_check, validate,
)

SESSION = "shared_prefs/competitive_session.xml"
STATS = "shared_prefs/competitive_rounds_v1.xml"
OBSERVATION = "files/release-migration-observation.json"
TEST_CLASS = "org.preferanslab.MigrationSessionTest"
TEST_PACKAGE = "org.preferanslab.test"
RUNNER = TEST_PACKAGE + "/org.preferanslab.ApkProofRunner"


class FixtureLaunchFailure(Rejected):
    """A shared fixture setup failed before any migration operation."""



def wait_for(predicate, seconds, description):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        result = predicate()
        if result is not None and result is not False:
            return result
        time.sleep(0.25)
    raise Rejected(f"timed out waiting for {description}")


class Android:
    def __init__(self, serial):
        self.serial = serial
        require(isinstance(serial, str) and re.fullmatch(r"[a-zA-Z0-9._:-]+", serial), "a dedicated adb serial is required")
        self.prefix = ["adb", "-s", serial]
        if self.adb("get-state").strip() != "device":
            raise Unavailable("the explicitly reserved Android device is unavailable")

    def adb(self, *args, timeout=30):
        return checked([*self.prefix, *args], timeout=timeout).decode(errors="replace").replace("\r", "")

    def shell(self, *args, timeout=30):
        return self.adb("shell", *args, timeout=timeout)

    def installed(self, package=APPLICATION_ID):
        listing = self.shell("pm", "list", "packages", package).splitlines()
        return f"package:{package}" in listing

    def install(self, apk, *, upgrade=False, test_only=False):
        command = ["install"]
        if upgrade:
            command.append("-r")
        if test_only:
            command.append("-t")
        result = self.adb(*command, str(Path(apk).resolve()), timeout=90).strip().splitlines()
        require(result and result[-1] == "Success", "adb did not install APK")

    def stop(self):
        self.shell("am", "force-stop", APPLICATION_ID)

    def package(self, identity):
        result = self.shell("dumpsys", "package", APPLICATION_ID)
        require(re.search(rf"\bversionCode={identity['version_code']}\b", result)
                and re.search(rf"^\s*versionName={re.escape(identity['version_name'])}$", result, re.M),
                "installed package version differs from tested APK")
        uid = re.search(r"\b(?:userId|appId)=(\d+)\b", result)
        first = re.search(r"\bfirstInstallTime=([^\n]+)", result)
        require(uid and first, "missing installed application UID or creation time")
        return uid[1], first[1]

    def exists(self, name):
        return self.shell(f"run-as {APPLICATION_ID} test -f {name} && printf present || true") == "present"

    def private_bytes(self, name):
        return checked([*self.prefix, "exec-out", "run-as", APPLICATION_ID, "cat", name])

    def write_fixture(self, name, data):
        require(name in {SESSION, SESSION + ".bak"}, "fault injection may write only the disposable session")
        result = subprocess.run([*self.prefix, "shell", "-T",
                                 f"run-as {APPLICATION_ID} sh -c 'cat > {name}'"],
                                input=data, capture_output=True, timeout=30, check=False)
        require(result.returncode == 0 and self.private_bytes(name) == data, "fixture injection did not persist")

    def preferences(self, name):
        if not self.exists(name):
            return {}
        try:
            return {element.get("name"): parse(element.text)
                    for element in ElementTree.fromstring(self.private_bytes(name))
                    if element.tag == "string" and element.text}
        except ElementTree.ParseError:
            raise Rejected("test-owned preference container could not be decoded") from None

    def session(self):
        return self.preferences(SESSION).get("state")

    def stats(self):
        return self.preferences(STATS)

    def remove_fixture_session(self):
        self.shell("run-as", APPLICATION_ID, "rm", "-f", SESSION, SESSION + ".bak")
        require(self.session() is None, "fault injection did not remove the genuine saved session")


def verify_settlement(before, settled, previous_stats, stats):
    validate(settled, 2)
    require(settled["recorded"] and settled["number"] == before["number"] and
            settled["seed"] == before["seed"] and settled["analysis"] == before["analysis"] and
            settled["path"][:len(before["path"])] == before["path"] and
            settled["auction"][:len(before["auction"])] == before["auction"] and
            settled["defence"][:len(before["defence"])] == before["defence"],
            "intentional continuation did not preserve the committed game prefix")
    require(equal(settled["rounds"][:-1], before["rounds"]) and len(settled["rounds"]) == len(before["rounds"]) + 1,
            "settlement ledger was lost, changed or duplicated")
    row = settled["rounds"][-1]
    require((row["unplayed"] and not settled["path"] and not before["path"]) or
            (not row["unplayed"] and len(settled["path"]) == 30 and sum(row["tricks"]) == 10),
            "invalid continuation or played trick count")
    key = f"{row['profile']}:{row['id']}"
    require(key not in previous_stats and equal(stats, {**previous_stats, key: row}),
            "settlement statistics were lost or duplicated")
    # Full snapshot validation already ties all cumulative arrays to each chronological settlement.
    return {"deals": len(settled["rounds"]), "statistics": len(stats), "tricks": sum(row["tricks"]),
            "unplayed": row["unplayed"], "exactly_once": True}


class MigrationMatrix:
    predecessor_snapshot_version = 1

    def __init__(self, repository, candidate, context, output, trust):
        manifest = read_json(context["manifest"])
        actual, apk = verify_manifest(repository, candidate, context["root"], manifest, trust)
        require(actual["sha256"] == context["apk_sha256"], "migration candidate APK differs from scope binding")
        instrument = apk_identity(context["instrumentation_apk"], instrumentation=True)
        signed = trust.verify(read_json(context["instrumentation_manifest"]), "builder")
        require(signed == {"version": 1, "candidate": candidate, "instrumentation": instrument},
                "instrumentation APK lacks exact candidate provenance")
        self.configure(repository, candidate, context, output, apk, actual, instrument)

    @classmethod
    def observe_hosted_build(cls, repository, candidate, context, output, apk):
        """Only for the build job testing its own bytes. Does not issue a trusted receipt."""
        instance = cls.__new__(cls)
        instance.configure(repository, candidate, context, output, apk, apk_identity(apk),
                           apk_identity(context["instrumentation_apk"], instrumentation=True))
        return instance

    def configure(self, repository, candidate, context, output, apk, actual, instrument):
        self.candidate, self.context, self.output = candidate, context, output
        self.apk, self.new = apk, verify_identity(actual, expected_product(repository, candidate))
        require(context["isolated_fixture"] is True, "an independently reserved disposable emulator is required")
        self.device = Android(context["serial"])
        require(re.fullmatch(r"emulator-\d+", self.device.serial)
                and self.device.shell("getprop", "ro.kernel.qemu").strip() == "1",
                "migration faults require a disposable Android emulator")
        self.snapshot = context["clean_emulator_snapshot"]
        require(re.fullmatch(r"[a-zA-Z0-9._-]+", self.snapshot), "invalid clean fixture snapshot")
        self.instrumentation = Path(context["instrumentation_apk"])
        verify_identity(instrument, {"application_id": TEST_PACKAGE, "certificate": CERTIFICATE})
        self.instrument_hash = instrument["sha256"]
        self.old = {"0.4.3": Path(context["baseline_apk"]), "0.4.4": Path(context["pause_predecessor_apk"])}
        self.predecessors = {name: apk_identity(path) for name, path in self.old.items()}
        for name, code in (("0.4.3", 10), ("0.4.4", 11)):
            pair(self.predecessors[name], self.new, expected_product(repository, candidate), predecessor_code=code)
        self.nonce = secrets.token_bytes(32)
        self.observations = 0
        self.initial_clean_fixture = False

    def require_clean_fixture(self):
        require(not self.device.installed() and not self.device.installed(TEST_PACKAGE),
                "clean fixture already contains test packages")

    def capture_clean_fixture(self):
        self.require_clean_fixture()
        response = self.device.adb("emu", "avd", "snapshot", "save", self.snapshot, timeout=90)
        require("OK" in response.splitlines(), "cannot reserve the clean emulator state")
        # The first fixture is already running on the state just saved.
        self.initial_clean_fixture = True

    def reset_fixture(self):
        response = self.device.adb("emu", "avd", "snapshot", "load", self.snapshot, timeout=90)
        require("OK" in response.splitlines(), "isolated emulator snapshot reset did not succeed")
        try:
            self.device.adb("wait-for-device", timeout=35)
        except Unavailable as exc:
            if not isinstance(exc.__cause__, subprocess.TimeoutExpired):
                raise
            print(f"Reconnect disposable emulator after snapshot reload: {exc}", flush=True)
            self.device.adb("reconnect", timeout=15)
            self.device.adb("wait-for-device", timeout=70)
        self.require_clean_fixture()

    def fresh(self, case, *, predecessor=None):
        device = self.device
        if self.initial_clean_fixture:
            self.initial_clean_fixture = False
            self.require_clean_fixture()
        else:
            self.reset_fixture()
        name = predecessor or ("0.4.4" if case == "MIG-07" else "0.4.3")
        prior = self.predecessors[name]
        device.install(self.old[name])
        identity = device.package(prior)
        device.install(self.instrumentation, test_only=True)
        require(installed_sha(device, TEST_PACKAGE) == self.instrument_hash, "wrong measurement instrumentation installed")
        device.shell("settings", "put", "secure", "immersive_mode_confirmations", "confirmed")
        return prior, identity

    def instrument(self, case, method, apk):
        from tools.release_engineering.integrations import parse_instrumentation

        device = self.device
        name = f"{TEST_CLASS}#{method}"
        argv = ["am", "instrument", "-w", "-r", "-e", "class", name, "-e", "migration_case", case, RUNNER]
        print(f"{case} adb -s {device.serial} shell {' '.join(argv)}", flush=True)
        device.adb("logcat", "-c")
        device.shell("run-as", APPLICATION_ID, "rm", "-f", OBSERVATION)
        self.observations += 1
        evidence = self.output / "instrumentation"
        evidence.mkdir(parents=True, exist_ok=True)
        prefix = evidence / f"{self.observations:03}-{case}-{method}"
        started = time.monotonic()
        try:
            result = subprocess.run([*device.prefix, "shell", *argv], capture_output=True, timeout=275, check=False)
        except subprocess.TimeoutExpired as exc:
            prefix.with_suffix(".stdout").write_bytes(exc.stdout or b"")
            prefix.with_suffix(".stderr").write_bytes(exc.stderr or b"")
            write_json(prefix.with_suffix(".json"), {"argv": [*device.prefix, "shell", *argv],
                       "seconds": time.monotonic() - started, "timed_out": True, "exit_status": None})
            raise
        prefix.with_suffix(".stdout").write_bytes(result.stdout)
        prefix.with_suffix(".stderr").write_bytes(result.stderr)
        write_json(prefix.with_suffix(".json"), {"argv": [*device.prefix, "shell", *argv],
                   "seconds": time.monotonic() - started, "timed_out": False, "exit_status": result.returncode})
        require(result.returncode == 0, f"{case} instrumentation transport exited {result.returncode}")
        stream = result.stdout.decode(errors="replace").replace("\r", "")
        try:
            parse_instrumentation(stream, {name})
        except Rejected as exc:
            try:
                diagnostic = device.adb("logcat", "-d", "-s", "ActivityTaskManager:I", "AndroidRuntime:E",
                                        "PreferansApkProof:I", "*:S")
                prefix.with_suffix(".launch.log").write_text(diagnostic)
            except (Rejected, Unavailable, OSError, subprocess.TimeoutExpired) as error:
                prefix.with_suffix(".launch.log").write_text(str(error) + "\n")
            failure = next((line.split("java.lang.AssertionError: ", 1)[1]
                            for line in stream.splitlines()
                            if line.startswith("INSTRUMENTATION_STATUS: stack=java.lang.AssertionError: ")), "")
            if failure.startswith(("Migration could not focus the Home window", "Unexpected launch activity",
                                   "Repeated external launcher ANR during migration", "Requested table did not resume")):
                raise FixtureLaunchFailure(failure) from exc
            raise
        hashes = re.findall(r"^installed-sha256=([a-f0-9]{64})$",
                            device.adb("logcat", "-d", "-v", "raw", "-s", "PreferansApkProof:I", "*:S"), re.M)
        require(hashes == [apk["sha256"]] and installed_sha(device) == apk["sha256"],
                "instrumentation tested different installed bytes")
        observed = parse(device.private_bytes(OBSERVATION))
        require(observed.get("publicBoundary") is True, "instrumentation did not verify the public boundary")
        return observed

    def upgrade(self, prior_installation):
        device = self.device
        raw = device.private_bytes(SESSION)
        device.install(self.apk, upgrade=True)
        require(device.package(self.new) == prior_installation, "package UID or first install time changed")
        require(device.private_bytes(SESSION) == raw, "APK replacement itself changed original session bytes")

    def before(self, case):
        prior, identity = self.fresh(case)
        observed = self.instrument(case, "preparePosition", prior)
        saved, stats = self.device.session(), self.device.stats()
        validate(saved, self.predecessor_snapshot_version)
        require(saved["number"] == 1 and len(stats) == len(saved["rounds"]), "test fixture is not a genuine isolated pool")
        expected_phase(case, saved, observed)
        self.upgrade(identity)
        return prior, identity, saved, observed, stats

    def equal_restore(self, case, before, prior, *, version=None):
        seen = self.instrument(case, "observeRestoredPosition", self.new)
        after = self.device.session()
        source_version = self.predecessor_snapshot_version if version is None else version
        expected = restore_check(before, after, source_version=source_version, before_position=prior["position"],
                                 after_position=seen["position"])
        require(seen["paused"] is expected["paused"] and seen["autoUsed"] is expected["autoUsed"]
                and seen["samples"] == prior["samples"], "live pause, automation or solver budget changed")
        return expected, after, seen

    def finish(self, case, original, stats):
        outcome = self.instrument(case, "continueAndSettle", self.new)
        settled, recorded = self.device.session(), self.device.stats()
        require(outcome["position"]["done"] is True, "instrumentation did not reach actual terminal state")
        if original["recorded"]:
            # The next deal legitimately has a new seed and fresh path, but must carry all old scoring.
            require(settled["number"] == original["number"] + 1 and settled["leader"] == (original["leader"] + 1) % 3
                    and settled["seed"] != original["seed"], "completed session did not advance to the next deal")
            original = {**original, "number": settled["number"], "seed": settled["seed"], "analysis": settled["analysis"],
                        "path": [], "auction": [], "defence": []}
        result = verify_settlement(original, settled, stats, recorded)
        for _ in range(2):
            self.force_stop()
            self.equal_restore(case, settled, outcome, version=2)
            require(equal(self.device.stats(), recorded), "repeated activity launch duplicated statistics")
        return result

    def force_stop(self):
        # A new command entering Home gives an actual process to stop after the committed snapshot.
        self.device.shell("am", "start", "-W", "-n", APPLICATION_ID + "/.HomeActivity")
        pids = wait_for(lambda: self.device.shell(f"pidof {APPLICATION_ID} || true").strip() or None,
                        10, "live target PID")
        require(all(p.isdigit() for p in pids.split()), "invalid target process identity")
        self.device.stop()
        wait_for(lambda: not self.device.shell(f"pidof {APPLICATION_ID} || true").strip(), 10,
                 "termination of target process")
        return True

    def negative_corruption(self, case, variant, before, prior, stats):
        device = self.device
        original_xml = device.private_bytes(SESSION)
        fault = deepcopy(before)
        if variant == "malformed":
            payload = '{"version":1,"auction":['
        else:
            if variant == "missing-field":
                del fault["autoUsed"]
            elif variant == "invalid-type":
                fault["seed"] = True
            else:
                fault["path"].append(fault["path"][0])
            payload = json.dumps(fault)
        root = ElementTree.fromstring(original_xml)
        field = root.find("./string[@name='state']")
        require(field is not None, "original field to corrupt was absent")
        field.text = payload
        damaged_xml = ElementTree.tostring(root, encoding="utf-8", xml_declaration=True)
        require(damaged_xml != original_xml, "injection did not alter on-device data")
        device.write_fixture(SESSION, damaged_xml)
        rejected = self.instrument(case, "rejectsDamagedPersistence", self.new)
        require(rejected["corruptionRejected"] is True and device.private_bytes(SESSION) == damaged_xml
                and equal(device.stats(), stats), "corruption was overwritten, accepted or changed statistics")
        device.write_fixture(SESSION, original_xml)
        expected, after, seen = self.equal_restore(case, before, prior)
        return expected, after, seen, {"variant": variant, "confirmed": True, "rejected": True, "original_recovered": True}

    def single(self, case, variant=None):
        prior, installation, before, observed, stats = self.before(case)
        device = self.device
        failure = None
        if case == "MIG-08":
            expected, after, seen, failure = self.negative_corruption(case, variant, before, observed, stats)
        elif case == "MIG-09":
            require(device.exists(SESSION), "test must delete an existing production session")
            device.remove_fixture_session()
            require(not device.exists(SESSION), "deleted production session still exists")
            seen = self.instrument(case, "observeMissingSessionLaunch", self.new)
            after = device.session()
            try:
                restore_check(before, after, source_version=self.predecessor_snapshot_version,
                              before_position=observed["position"], after_position=seen["position"])
            except SessionLost:
                failure = {"confirmed": True, "rejected": True, "replacement_launch_did_not_pass": True}
            else:
                raise Rejected("genuine session loss was accepted")
            require(equal(device.stats(), stats), "loss handling changed competitive statistics")
            expected = expected_upgrade(before, self.predecessor_snapshot_version)
        elif case == "MIG-10":
            original = device.private_bytes(SESSION)
            terminated = self.force_stop()
            require(device.private_bytes(SESSION) == original, "committed bytes were lost when the process stopped")
            device.write_fixture(SESSION + ".bak", original)
            device.write_fixture(SESSION, b"<?xml version='1.0'?><map><string>")
            require(device.private_bytes(SESSION) != original and device.private_bytes(SESSION + ".bak") == original,
                    "partial-write and committed backup fault was not established")
            expected, after, seen = self.equal_restore(case, before, observed)
            require(not device.exists(SESSION + ".bak"), "backup recovery left an ambiguous preference state")
            failure = {"confirmed": True, "terminated": terminated, "partial_write_recovered": True,
                       "unfinished_public_boundary": seen["publicBoundary"]}
        else:
            expected, after, seen = self.equal_restore(case, before, observed)
        require(equal(device.stats(), stats), "restoring committed data changed competitive statistics")
        proof = {"predecessor": prior, "candidate_apk": self.new, "instrumentation_sha256": self.instrument_hash,
                 "installed": {"application_id": APPLICATION_ID, "version_code": self.new["version_code"],
                               "version_name": self.new["version_name"], "same_installation": device.package(self.new) == installation},
                 "phase": SCENARIOS[case], "before_position": observed["position"], "after_position": seen["position"],
                 "fixture_counts": {"bids": len(before["auction"]), "defence": len(before["defence"]),
                                    "played": len(before["path"]), "selected": before["selected"].bit_count()},
                 "public_boundary": True, "pause": {"before": observed["paused"], "after": seen["paused"],
                   "auto_history_before": observed["autoUsed"], "auto_history_after": seen["autoUsed"],
                   "samples_before": observed["samples"], "samples_after": seen["samples"]}, "before_sha256": fingerprint(before, observed["position"], self.nonce),
                 "expected_sha256": fingerprint(expected, observed["position"], self.nonce),
                 "after_sha256": fingerprint(after, seen["position"], self.nonce),
                 "fault": failure}
        label = f"{case}-{variant}" if variant else case
        write_json(self.output / "position-observations" / f"{label}.json", proof)
        proof["settlement"] = None if case == "MIG-09" else self.finish(case, after, stats)
        if case == "MIG-10":
            self.repair_interrupted_statistics(case)
            proof["fault"]["statistics_repaired_once"] = True
        return proof

    def repair_interrupted_statistics(self, case):
        device = self.device
        committed = device.session()
        before = self.instrument(case, "observeRestoredPosition", self.new)
        stats = device.stats()
        require(committed["recorded"] and len(stats) == 1 and device.exists(STATS),
                "committed score and index are required before testing interruption")
        self.force_stop()
        raw = device.private_bytes(SESSION)
        device.shell("run-as", APPLICATION_ID, "rm", "-f", STATS, STATS + ".bak")
        require(not device.exists(STATS) and device.private_bytes(SESSION) == raw,
                "derived-index interruption did not leave the committed score intact")
        for _ in range(2):
            self.equal_restore(case, committed, before, version=2)
            require(equal(device.stats(), stats), "recovery did not rebuild the committed statistics exactly once")

    def run(self):
        report = {"version": 1, "candidate": self.candidate, "cases": {}}
        failures = {}
        launch_failures = 0
        for case in SCENARIOS:
            print(f"Starting genuine Android fixture {case}", flush=True)
            for variant in CORRUPTIONS if case == "MIG-08" else (None,):
                try:
                    work = self.single(case, variant)
                except (Rejected, Unavailable, OSError, subprocess.TimeoutExpired) as exc:
                    failures[case if variant is None else f"{case}:{variant}"] = str(exc)
                    print(f"{case} fixture failed: {exc}", flush=True)
                    write_json(self.output / "failed-fixtures.json", failures)
                    launch_failures = launch_failures + 1 if isinstance(exc, FixtureLaunchFailure) else 0
                    require(launch_failures < 2, "Two consecutive fixture launch failures. See the retained launch diagnostics.")
                    continue
                launch_failures = 0
                report["cases"].setdefault(case, []).append(work)
                write_json(self.output / "migration-matrix.json", report)
                print(f"Completed local Android observations for {case}", flush=True)
        require(not failures, "Android migration failed: " + ", ".join(failures))
        return report


def expected_phase(case, saved, seen):
    phase = seen["position"]
    played = len(saved["path"])
    if case == "MIG-01":
        correct = phase["phase"] == 0 and saved["auction"] and phase["actor"] == 0
    elif case == "MIG-02":
        correct = phase["phase"] == 1 and saved["selected"].bit_count() == 1 and saved["discard"] == 0
    elif case == "MIG-06":
        correct = phase["done"] and saved["recorded"] and played == 30
    elif case == "MIG-04":
        correct = phase["phase"] == 2 and phase["bid"] == 15 and 3 <= played < 30 and not phase["done"]
    elif case == "MIG-05":
        correct = phase["phase"] == 2 and phase["raspas"] and 3 <= played < 30 and not phase["done"]
    elif case == "MIG-07":
        correct = (phase["phase"] == 2 and not phase["done"] and 3 <= played < 30
                   and seen["paused"] is True and saved["autoUsed"] is True)
    else:
        correct = (phase["phase"] == 2 and not phase["done"] and 3 <= played < 30
                   and 0 <= phase["bid"] <= 25 and phase["bid"] != 15 and not phase["raspas"])
    require(correct and seen["samples"] == 8, f"production fixture did not reach {case}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inject-session-loss", action="store_true",
                        help="verify the retained MIG-09 loss observation from the single matrix run")
    args = parser.parse_args()
    from tools.release_engineering.cli import authorized_release, evidence_dir, scope_context, write_results
    from tools.release_engineering.contract import Contract
    from tools.release_engineering.migration_contract import verify_matrix

    context = scope_context()
    repository = Repository(Path.cwd())
    candidate = repository.candidate(repository.git("rev-parse", "HEAD").decode().strip())
    trust = Trust(read_json(context["trust"]))
    grant = authorized_release(candidate, context["authorization"], context["trust"])
    if args.inject_session_loss:
        authorized(grant, "local_verify", 1, {})
        root = Path(context["matrix_evidence_root"])
        contract = Contract(Path("release/atomic/contract-v1.json"))
        ref = contract.verified_scope(root, candidate, "android-migration", trust, apk_sha256=context["apk_sha256"])
        write_json(evidence_dir() / "linked-matrix.json", ref)
        test = "genuine-saved-session-rejects-loss"
        detail = "MIG-09 removed the actual predecessor session and the candidate verification rejected the loss"
    else:
        authorized(grant, "device_verify", 1, {})
        output = evidence_dir()
        matrix = MigrationMatrix(repository, candidate, context, output, trust).run()
        verify_matrix(matrix, candidate, context["apk_sha256"])
        test = "genuine-saved-session"
        detail = "all MIG-01 through MIG-10 validated against the installed predecessor and candidate bytes"
    write_results({test: {"status": "pass", "details": [detail]}})


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, TypeError, Rejected, subprocess.TimeoutExpired) as exc:
        sys.exit(f"saved-session verification rejected: {exc}")
