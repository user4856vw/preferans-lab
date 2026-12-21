"""Proposed candidate-only observations. Run solely on an authorized disposable emulator."""
import argparse
from datetime import datetime, timezone
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import time
import sys

from tools.release_engineering.artifact import APPLICATION_ID, apk_identity, verify_identity
from tools.release_engineering.common import Rejected, read_json, require, sha, write_json
from tools.release_engineering.evidence import Repository, environment
from tools.release_engineering.integrations import installed_sha, parse_instrumentation
from tools.release_engineering.migration_contract import verify_case, verify_matrix
from tools.release_engineering.delivered_migration import expected_observations, verify_retention
from tools.run_stage_one_saf import CASES, run as run_saf
from tools.saved_session import OBSERVATION, RUNNER, SESSION, STATS, TEST_PACKAGE
from tools.wp11_045_upgrade import DELIVERED_045, DeliveredPredecessorMatrix, verify_upgrade_inputs
import tools.wp11_045_upgrade as delivered_upgrade

_original_persistent_files = delivered_upgrade.persistent_files


def retained_user_files(device):
    # AndroidX ProfileVerifier cache reflects package update/compilation state,
    # not user data. Preserve every other inventory entry and its digest.
    inventory = dict(_original_persistent_files(device))
    if 'files/profileInstalled' in inventory:
        print('Ignoring AndroidX ProfileVerifier cache: files/profileInstalled', flush=True)
        del inventory['files/profileInstalled']
    return inventory


# Both upgrade/restore snapshots use this inventory; the unchanged evidence
# verifier still checks exact replacement equality and all retained user data.
delivered_upgrade.persistent_files = retained_user_files

SOURCE = "1d0909f9a2c73527a2cf33719bdc32d8d257330f"
TREE = "4ba4a5f906eac90241fc7098b74242360c42f522"
TWO_DEALS = "wp11-008-two-settlements"
MIGRATION_CLASS = f"{APPLICATION_ID}.MigrationSessionTest"
WP10_CLASS = f"{APPLICATION_ID}.StageFourDeviceTest"
FONT_OBSERVATIONS = "cache/wp11-font-scale.txt"
PROBES = {
    "probe-home": f"{APPLICATION_ID}.TableSmokeTest#homeMenuTextFits",
    "probe-revoke": f"{APPLICATION_ID}.StageOneSafControlledTest#unsupportedDescriptorsAndRevokedGrantsFailSafely",
    "probe-auto": f"{APPLICATION_ID}.TableSmokeTest#competitiveAutoDogfood",
    "probe-ui": f"{APPLICATION_ID}.TableSmokeTest#onDemandPanels",
    "probe-saf": f"{APPLICATION_ID}.StageOneSafControlledTest#providerWritesPersistedGrantAndReplaysImportedDeal",
}


# Fixed, reviewed toolbar inventory. Only these test-owned snapshots may be
# exported; the caller checks their presence even if one capture channel failed.
TOOLBAR_TRANSITIONS = {
    "onDemandPanels": {
        "panels-hint-preview": "HINT", "panels-score": "SCORE", "panels-pin": "HINT",
        "panels-unpin": "UNPIN", "panels-statistics": "STATISTICS", "panels-training": "TRAINING",
        "panels-settings": "SETTINGS", "panels-game-return": "GAME_RETURN",
    },
    "trainingAuctionAndAllPass": {
        "training-mode-help": "HINT", "training-bid-hint": "HINT", "training-raspas-pin": "HINT",
    },
    "tableHeaderLiveBothModes": {"header-training": "TRAINING"},
    "competitiveAuctionAndSettlement": {"settled-score": "SCORE"},
    "actualDealFromTalonThroughSettlement": {"deal-computed-hint": "HINT"},
    "pickupAdviceDiscardAndDeclaration": {"pickup-hint": "HINT"},
    "completedReviewReadOnlyAndUnplayedPolicy": {"review-settings": "SETTINGS", "review-share": "SHARE"},
    "manualForcedMoveExecution": {"forced-game-choice": "GAME_CHOICE"},
}
TOOLBAR_SITES = {site for cases in TOOLBAR_TRANSITIONS.values() for site in cases}
TOOLBAR_FAILURE_FILES = {f"toolbar-{site}-failed.{extension}"
                         for site in TOOLBAR_SITES for extension in ("png", "xml")}


def expected_toolbar_transitions(selection):
    expected = {}
    prefix = APPLICATION_ID + ".TableSmokeTest#"
    for method in selection.split(","):
        if method.startswith(prefix):
            expected.update(TOOLBAR_TRANSITIONS.get(method[len(prefix):], {}))
    return expected


def require_toolbar_transitions(selection, log):
    expected = expected_toolbar_transitions(selection)
    found = re.findall(r"^toolbar ([a-z0-9-]+) verified expected=([A-Z_]+) elapsedMs=(\d+)\r?$", log, re.M)
    failed = re.findall(r"^toolbar ([a-z0-9-]+) failed phase=", log, re.M)
    require(not failed and len(found) == len(expected)
            and {site: destination for site, destination, _ in found} == expected,
            "toolbar transition receipts missing, duplicated, incorrect or failed")
    return {site: {"destination": destination, "elapsed_ms": int(elapsed)}
            for site, destination, elapsed in found}


def collect_diagnostics(device, destination):
    """Never allow a capture error to replace the original test exception."""
    try:
        _collect_diagnostics(device, destination)
    except Exception as exc:
        print("Diagnostic capture failed:", destination.name, type(exc).__name__, flush=True)


def _collect_diagnostics(device, destination):
    """Retrieve only test-owned observations from the disposable emulator."""
    destination.mkdir(parents=True, exist_ok=True)
    missing = []
    expected_toolbar_captures = set()
    try:
        log = device.adb("logcat", "-d", "-v", "threadtime", "-s",
                         "PreferansDiag:I", "PreferansLab:E", "AndroidRuntime:E", "*:S", timeout=15)
        (destination / "transitions.log").write_text(log[:524288])
        if "PreferansDiag" not in log:
            missing.append("no diagnostic transition marker")
        failed_sites = set(re.findall(r"\btoolbar ([a-z0-9-]+) failed phase=", log)) & TOOLBAR_SITES
        expected_toolbar_captures = {f"toolbar-{site}-failed.{extension}"
                                     for site in failed_sites for extension in ("png", "xml")}
    except Exception as exc:
        missing.append("logcat: " + type(exc).__name__)
    cache = "cache/wp11-diagnostics"
    try:
        names = device.shell(f"run-as {APPLICATION_ID} sh -c 'if [ -d {cache} ]; then ls -1 {cache}; fi'",
                             timeout=10).splitlines()
        # The test saves its initial menu proof in files/ui-proof, outside
        # the diagnostic cache. Only retrieve that specific clean-install view.
        sources = {}
        home_probe = destination.parent.name == "probe-home" or (destination.parent.name == "focus-116" and destination.name == "home-control")
        if home_probe:
            for suffix in ("png", "xml"):
                name = "00-home-menu." + suffix
                sources[name] = "files/ui-proof/" + name
        for name in names:
            if destination.parent.name == "saf-wp10" and not (
                    destination.name == "picker" and name.startswith("saf-root-navigation-failed.")):
                continue
            toolbar_capture = name in TOOLBAR_FAILURE_FILES
            if destination.parent.name == "ui" and not (name.startswith("home-action-failed.") or toolbar_capture):
                continue
            if name.startswith("home-action-failed.") and not (home_probe or destination.parent.name == "ui"):
                continue
            if not toolbar_capture and not re.fullmatch(r"(home-action-failed|migration-failure|statistics-back-(immediate|2s)|statistics-navigation-failed|analysis-unpin-failed|focused-control-failed|settings-choice-failed|saf-disabled-(immediate|2s)|saf-root-navigation-failed)\.(png|xml)", name):
                missing.append("unexpected cache filename omitted")
                continue
            sources[name] = cache + "/" + name
        for name, source in sources.items():
            try:
                payload = device.private_bytes(source)
                if len(payload) > 2097152:
                    missing.append(name + ": exceeds 2 MiB limit")
                elif name.endswith(".png") and not payload.startswith(b"\x89PNG\r\n\x1a\n"):
                    missing.append(name + ": invalid PNG")
                elif name.endswith(".xml") and b"<hierarchy" not in payload:
                    missing.append(name + ": invalid hierarchy")
                else:
                    (destination / name).write_bytes(payload)
            except Exception as exc:
                missing.append(name + ": " + type(exc).__name__)
        # Only our cache, never persisted game data. Avoid carrying an earlier snapshot into another invocation.
        device.shell("run-as", APPLICATION_ID, "rm", "-rf", cache, timeout=10)
    except Exception as exc:
        missing.append("cache retrieval: " + type(exc).__name__)
    files = sorted(p.name for p in destination.iterdir() if p.is_file())
    for name in sorted(expected_toolbar_captures - set(files)):
        missing.append(name + ": expected toolbar failure capture missing or invalid")
    write_json(destination / "capture.json", {"missing_or_incomplete": missing, "files": files})
    if missing:
        print("Diagnostic capture incomplete:", "; ".join(missing), flush=True)


# Reserve the published slots per scenario, including every corruption variant.
# The predecessor driver increments its counters just before writing each file.
MIGRATION_PLAN = {Path(position).stem: (number, calls)
                  for number, (_, _, position, _, calls) in enumerate(expected_observations(), 1)}


def migration_failure(output, prefix, scenario, step, error):
    """Export a bounded stack at the failing call, before any reset or later successful call."""
    source = output / "instrumentation" / prefix
    record = {"scenario": scenario, "step": step, "invocation": prefix,
              "host_exception": type(error).__name__, "exceptions": [], "frames": [], "status": []}
    # Exception messages may contain live session JSON. Only retain known test
    # assertion text and source locations. Never export raw stdout or stderr.
    assertions = (
        "Missing contract grid resource", "Action did not become fully visible", "Contract cell not fully visible",
        "Contract grid changed before tap", "Contract tap rejected", "Contract did not commit the requested choice",
        "Missing enabled public control", "Table has not resumed", "Home entry point",
        "Unexpected launch activity", "Repeated external launcher ANR during migration",
        "Migration could not focus the Home window", "Requested table did not resume",
        "Production new-pool action did not use the fixture seed", "Expected current public action",
        "Public action listener", "Live session differs from its production persistence",
        "Intentional play must reach a genuine settled deal", "Legal control committed progress",
        "Actual application did not reach the requested fixture phase",
        "Paused fixture required the public Stop action", "No visible legal player card",
        "Unfinished deal was exportable", "Restore must not commit an unsolicited event",
    )
    for suffix in (".stdout", ".stderr", ".launch.log"):
        path = source.with_suffix(suffix)
        if not path.is_file():
            continue
        for line in path.read_text(errors="replace").splitlines():
            line = line.strip()
            exc = re.search(r"(?:^INSTRUMENTATION_STATUS: stack=|^Caused by: |AndroidRuntime:\s+)"
                            r"([\w.$]{1,160}(?:Error|Exception|Failure))\b", line)
            if exc and len(record["exceptions"]) < 8:
                record["exceptions"].append(exc[1])
            if "AssertionError:" in line:
                message = line.partition("AssertionError:")[2].strip()
                for label in assertions:
                    if message.startswith(label):
                        record["assertion"] = label
                        for control in ("Игровой стол", "Сочи", "Новая пуля", "Пуля · гора · висты",
                                        "Авто", "Пас", "Сделать заявку", "Вист", "Заказать контракт",
                                        "Подтвердить снос", "Следующая раздача"):
                            if message.startswith(label + " " + control):
                                record["control"] = control
                                break
                        break
            frame = re.search(r"\bat (org\.preferanslab\.[\w.$]{1,160}\([\w.$]+\.java:\d+\))", line)
            if frame and len(record["frames"]) < 12:
                record["frames"].append(frame[1])
            status = re.fullmatch(r"INSTRUMENTATION_STATUS_CODE: (-?\d{1,5})", line)
            if status and len(record["status"]) < 8:
                record["status"].append(int(status[1]))
    print("Migration failure " + json.dumps(record, ensure_ascii=True), flush=True)
    write_json(output.parent.parent / "diagnostics" / output.name / prefix / "failure.json", record)


class CandidateMatrix(DeliveredPredecessorMatrix):
    def configure(self, repository, candidate, context, output, apk, actual, instrument):
        super().configure(repository, candidate, context, output, apk, actual, instrument)
        previous = Path(context["delivered_045_apk"])
        measured = verify_identity(apk_identity(previous), DELIVERED_045)
        verify_upgrade_inputs(measured, self.new)
        self.old["0.4.5"] = previous
        self.predecessors["0.4.5"] = measured
        self.retention_count = 0
        self.retention = None

    def instrument(self, case, method, apk):
        number = self.observations + 1
        prefix = f"{number:03}-{case}-{method}"
        scenario, step = case, number
        if self.output.name == "migration":
            scenario = self.scenario
            step = number - self.offset
            require(1 <= step <= len(self.calls) and
                    self.calls[step - 1] == (method, "instrumentation/" + prefix),
                    f"Unexpected migration action: {scenario} step {step} {method}")
        target = self.output / "instrumentation" / prefix
        require(not target.with_suffix(".json").exists(), "duplicate migration invocation")
        try:
            observed = super().instrument(case, method, apk)
            test_digest = installed_sha(self.device, TEST_PACKAGE)
            require(test_digest == self.instrument_hash, "wrong on-device instrumentation APK")
            write_json(target.with_suffix(".verified.json"),
                       {"method": f"{MIGRATION_CLASS}#{method}", "application": apk["sha256"],
                        "scenario": scenario, "step": step, "instrumentation": test_digest,
                        "public_boundary": observed["publicBoundary"]})
            return observed
        except Exception as error:
            try:
                migration_failure(self.output, prefix, scenario, step, error)
            except Exception as capture:
                print("Migration diagnostic unavailable", prefix, type(capture).__name__, flush=True)
            raise
        finally:
            if method == "continueAndSettle" or (method == "preparePosition" and not target.with_suffix(".verified.json").exists()):
                collect_diagnostics(self.device, self.output.parent.parent / "diagnostics" /
                                    self.output.name / prefix)

    def single(self, case, variant=None):
        if self.output.name == "migration":
            self.scenario = f"{case}-{variant}" if variant else case
            require(self.scenario in MIGRATION_PLAN, "unknown migration scenario")
            fixture, self.calls = MIGRATION_PLAN[self.scenario]
            self.offset = int(Path(self.calls[0][1]).name.split("-", 1)[0]) - 1
            require(self.observations <= self.offset and self.retention_count < fixture,
                    "migration plan revisited an earlier slot")
            self.observations = self.offset
            self.retention_count = fixture - 1
            self.retention = None
        result = super().single(case, variant)
        if self.output.name == "migration":
            require(self.observations == self.offset + len(self.calls) and self.retention_count == fixture,
                    "incomplete migration scenario")
        if case == "MIG-06":
            require(result["settlement"]["deals"] == result["settlement"]["statistics"] == 2,
                    "WP10 requires two real committed settlements")
            observed = self.device.adb("emu", "avd", "snapshot", "save", TWO_DEALS, timeout=90)
            require("OK" in observed.splitlines(), "could not save the disposable two-settlement fixture")
        return result


def check_installation(matrix):
    matrix.device.package(matrix.new)
    require(installed_sha(matrix.device) == matrix.new["sha256"]
            and installed_sha(matrix.device, TEST_PACKAGE) == matrix.instrument_hash,
            "installed application or test APK differs from the single approved pair")


def invoke(matrix, root, name, selection, *, extra=None, fault=False, observation=False):
    device = matrix.device
    log = root / "invocations" / name
    log.mkdir(parents=True)
    home_group = root.name == "ui" and (name.startswith("TableSmokeTest--")
                                          or name in ("StageOneSettingsTest", "large-font"))
    arguments = ["-e", "class", selection]
    for key, value in (extra or {}).items():
        arguments.extend(("-e", key, value))
    argv = [*device.prefix, "shell", "am", "instrument", "-w", "-r", *arguments, RUNNER]
    status = {"argv": argv, "selected": selection, "state": "started", "exit_status": None, "completed": []}
    write_json(log / "status.json", status)
    print(name, selection, flush=True)
    started = time.monotonic()
    try:
        check_installation(matrix)
        device.adb("logcat", "-c")
        if home_group:
            device.shell("run-as", APPLICATION_ID, "rm", "-f",
                         "cache/wp11-diagnostics/home-action-failed.png", "cache/wp11-diagnostics/home-action-failed.xml")
        if name == "large-font":
            device.shell("run-as", APPLICATION_ID, "rm", "-f", FONT_OBSERVATIONS)
            require(not device.exists(FONT_OBSERVATIONS), "stale font measurements")
        if observation:
            device.shell("run-as", APPLICATION_ID, "rm", "-f", OBSERVATION)
        with (log / "stdout.log").open("wb") as stdout, (log / "stderr.log").open("wb") as stderr:
            exit_status = subprocess.run(argv, stdout=stdout, stderr=stderr, timeout=600, check=False).returncode
        status["exit_status"] = exit_status
        raw = (log / "stdout.log").read_text(errors="replace")
        proof = device.adb("logcat", "-d", "-v", "raw", "-s", "PreferansApkProof:I", "*:S")
        (log / "apk-proof.log").write_text(proof)
        require(re.findall(r"^installed-sha256=([0-9a-f]{64})$", proof, re.M) == [matrix.new["sha256"]],
                "missing or incorrect in-process application APK evidence")
        check_installation(matrix)
        status["installed"] = {"app": matrix.new["sha256"], "instrumentation": matrix.instrument_hash}
        measured = json.loads(device.private_bytes(OBSERVATION)) if observation else None
        if fault:
            test_started = re.search(r"^INSTRUMENTATION_STATUS_CODE: 1\s*$", raw, re.M)
            require(test_started and measured["committedBoundary"] is True
                    and all(measured[key] == extra["retirement_" + key] for key in ("action", "stage"))
                    and type(measured["pid"]) is int and measured["pid"] > 0
                    and not re.search(r"^(OK \(|INSTRUMENTATION_STATUS_CODE: 0\s*$)", raw, re.M),
                    "the retirement interruption was not demonstrated")
            pids = device.shell(f"pidof {APPLICATION_ID} || true").split()
            require(str(measured["pid"]) not in pids, "the targeted writer is still running")
            status["termination_confirmed"] = True
            status["state"] = "expected_process_termination"
        else:
            require(exit_status == 0, f"instrumentation transport exited {exit_status}")
            status["completed"] = parse_instrumentation(raw, set(selection.split(",")))
            if expected_toolbar_transitions(selection):
                # Bind successful instrumentation to actual, exactly-once UI
                # transition observations; report a missing observation as non-pass.
                toolbar_log = device.adb("logcat", "-d", "-v", "raw", "-s", "PreferansDiag:I", "*:S", timeout=15)
                (log / "toolbar-proof.log").write_text(toolbar_log)
                status["toolbar_transitions"] = require_toolbar_transitions(selection, toolbar_log)
            if name == "large-font":
                readings = device.private_bytes(FONT_OBSERVATIONS).decode("ascii").splitlines()
                write_json(log / "font-scale.json", readings)
                require(sorted(readings) == sorted(screen + "=1.3" for screen in (
                    "homeMenuTextFits", "tableHeaderLiveBothModes.game", "tableHeaderLiveBothModes.practice",
                    "completedReviewReadOnlyAndUnplayedPolicy")), "missing or incorrect live font scale")
            if observation:
                require(measured.get("publicBoundary") is True, "missing public-information boundary observation")
            status["state"] = "passed"
        if observation:
            write_json(log / "observation.json", measured)
        return measured
    except subprocess.TimeoutExpired:
        status["state"] = "timeout"
        raise
    except Exception:
        status["state"] = "failed"
        raise
    finally:
        status["duration_seconds"] = round(time.monotonic() - started, 3)
        print(f"Result {name}: {status['state']} in {status['duration_seconds']}s", flush=True)
        write_json(log / "status.json", status)
        if root.name in PROBES or root.name == "focus-117" or (status["state"] != "passed" and
                                  (root.name == "ui" or name.startswith("localizedStatisticsRemainReachableAfterRotation"))):
            collect_diagnostics(device, root.parent.parent / "diagnostics" / root.name / name)


def clean_candidate_installation(matrix):
    matrix.reset_fixture()
    matrix.device.install(matrix.apk)
    matrix.device.install(matrix.instrumentation, test_only=True)
    matrix.device.shell("settings", "put", "secure", "immersive_mode_confirmations", "confirmed")
    check_installation(matrix)


def restore_two_deals(matrix):
    device = matrix.device
    response = device.adb("emu", "avd", "snapshot", "load", TWO_DEALS, timeout=90)
    require("OK" in response.splitlines(), "could not reset the disposable two-settlement fixture")
    device.adb("wait-for-device", timeout=60)
    check_installation(matrix)


def retirement_case(matrix, output, action, stage):
    prefix = f"{action}-{stage}"
    settings = {"fixture": "wp11-disposable", "retirement_action": action, "retirement_stage": stage}
    invoke(matrix, output, prefix + "-prepare", WP10_CLASS + "#adaptRealSettlementsForLegacyRetirementFault",
           extra=settings, observation=True)
    boundary = invoke(matrix, output, prefix + "-interrupt", WP10_CLASS + "#terminateAtRetirementCommitBoundary",
                      extra=settings, fault=True, observation=True)
    records = []
    pids = {boundary["pid"]}
    for i in (1, 2):
        matrix.device.stop()
        before = {key: sha(matrix.device.private_bytes(path)) for key, path in (
            ("sessionFileSha256", SESSION), ("indexFileSha256", STATS))}
        if i == 1:
            require(all(boundary[key] == digest for key, digest in before.items()),
                    "retirement fault marker does not match committed bytes")
        write_json(output / f"{prefix}-restore-{i}-before.json", before)
        result = invoke(matrix, output, f"{prefix}-restore-{i}", WP10_CLASS + "#recoverRetirementInFreshProcess",
                        extra=settings, observation=True)
        require(type(result["pid"]) is int and result["pid"] not in pids, "recovery reused a writer process")
        pids.add(result["pid"])
        records.append({key: value for key, value in result.items() if key != "pid"})
    require(records[0] == records[1], "repeated retirement recovery changed the observed state")


def stability_checks(matrix, root):
    # Both samples are mandatory. Never count either in place of the full migration or UI suite.
    failures = []
    method = "localizedStatisticsRemainReachableAfterRotation"
    for index in (1, 2):
        try:
            print(f"Stability {index}/2: real predecessor and MIG-08 preparation", flush=True)
            matrix.before("MIG-08")
        except Exception as exc:
            failures.append(exc)
        try:
            restore_two_deals(matrix)
            matrix.device.shell("settings", "put", "system", "font_scale", "1.6")
            invoke(matrix, root, f"{method}-{index}", WP10_CLASS + "#" + method,
                   extra={"fixture": "wp11-disposable", "font_scale": "1.6"}, observation=True)
        except Exception as exc:
            failures.append(exc)
            path = root / "invocations" / f"{method}-{index}" / "stdout.log"
            if path.is_file():
                print_stack_excerpt(path)
    # The standard probe-auto is the first execution; this starts independently.
    name = "competitiveAutoDogfood-2"
    try:
        clean_candidate_installation(matrix)
        invoke(matrix, root, name, PROBES["probe-auto"])
    except Exception as exc:
        failures.append(exc)
        path = root / "invocations" / name / "stdout.log"
        if path.is_file():
            print_stack_excerpt(path)
    if failures:
        raise ExceptionGroup("Repeated device checks failed", failures)
    require(matrix.observations == matrix.retention_count == 2, "incomplete predecessor probes")


def ui_plan(expected, frontends):
    for group in frontends:
        methods = [test for test in sorted(expected) if test.split("#")[0].rsplit(".", 1)[1] == group]
        require(methods, f"invalid instrumentation group {group}")
        if group == "TableSmokeTest":
            require(len(methods) == 24, "table inventory changed")
            for method in methods:
                yield group + "--" + method.split("#")[1], [method]
        else:
            yield group, methods
    yield "large-font", [f"{APPLICATION_ID}.TableSmokeTest#{method}" for method in (
        "homeMenuTextFits", "tableHeaderLiveBothModes", "completedReviewReadOnlyAndUnplayedPolicy")]


def ui_checks(matrix, root, expected, frontends):
    clean_candidate_installation(matrix)
    failed = []
    for name, methods in ui_plan(expected, frontends):
        require(methods and set(methods) <= expected, f"invalid instrumentation group {name}")
        if name == "large-font":
            matrix.device.shell("settings", "put", "system", "font_scale", "1.3")
        try:
            invoke(matrix, root, name, ",".join(methods), extra={"font_scale": "1.3"} if name == "large-font" else None)
        except Exception as exc:
            failed.append(exc)
            print("Failed Android group:", name, type(exc).__name__, flush=True)
            capture = root / "invocations" / name / "stdout.log"
            if capture.is_file():
                print_stack_excerpt(capture)
            # Never rerun or overwrite the failed group. The next group starts clean.
            if name != "large-font":
                clean_candidate_installation(matrix)
        finally:
            if name == "large-font":
                matrix.device.shell("settings", "put", "system", "font_scale", "1.0")
            else:
                matrix.device.shell("settings", "put", "system", "accelerometer_rotation", "1")
    if failed:
        raise ExceptionGroup("Android UI checks failed", failed)


def storage_checks(matrix, root, expected, serial):
    output = root.parent
    require({f"{group}#{method}" for group, method in CASES} <= expected, "SAF test inventory differs")
    clean_candidate_installation(matrix)
    matrix.device.adb("logcat", "-c")
    failed = []
    try:
        run_saf(argparse.Namespace(adb="adb", serial=serial, output=output / "saf",
                                   apk_sha256=matrix.new["sha256"], test_apk_sha256=matrix.instrument_hash))
    except Exception as exc:
        failed.append(exc)
        collect_diagnostics(matrix.device, output.parent / "diagnostics" / "saf-wp10" / "picker")
        captures = list((output / "saf").glob("*.out"))
        if captures:
            print_stack_excerpt(max(captures, key=lambda path: path.stat().st_mtime_ns))

    # These cases use a separate two-settlement snapshot. Only failed independent
    # cases require an extra reset. Each retirement sequence always starts fresh.
    reset = True
    for method, settings in (
            ("localizedStatisticsRemainReachableAfterRotation", {"font_scale": "1.6"}),
            ("recoverPublishedResearchDealAndBlockIncompatibleContinuation", {}),
            ("rejectConflictingBatchOnDevice", {})):
        if reset:
            restore_two_deals(matrix)
            matrix.device.shell("settings", "put", "system", "font_scale", "1.6")
            reset = False
        try:
            invoke(matrix, root, method, WP10_CLASS + "#" + method,
                   extra={"fixture": "wp11-disposable", **settings}, observation=True)
        except Exception as exc:
            failed.append(exc)
            reset = True
            capture = root / "invocations" / method / "stdout.log"
            if capture.is_file():
                print_stack_excerpt(capture)
    failed.extend(retirement_sequences(matrix, root))
    if failed:
        raise ExceptionGroup("Android storage or settlement checks failed", failed)


def retirement_sequences(matrix, root):
    failed = []
    for action in ("close", "reset"):
        for stage in ("before", "after"):
            try:
                restore_two_deals(matrix)
                retirement_case(matrix, root, action, stage)
            except Exception as exc:
                failed.append(exc)
                captures = list((root / "invocations").glob(f"{action}-{stage}-*/stdout.log"))
                if captures:
                    print_stack_excerpt(max(captures, key=lambda path: path.stat().st_mtime_ns))
    return failed


def focused_migration(matrix, root):
    # The complete unchanged MIG-07 case, not just its formerly failing preparatory invocation.
    proof = matrix.single("MIG-07")
    verify_case("MIG-07", proof, matrix.new["sha256"], 0, expected_predecessor=DELIVERED_045)
    fixture, _ = MIGRATION_PLAN["MIG-07"]
    verify_retention("MIG-07", read_json(root / "retained-data" / f"{fixture:02}-MIG-07.json"))
    require(proof["settlement"]["deals"] == proof["settlement"]["statistics"] == 1,
            "MIG-07 must settle exactly one real migrated deal")
    write_json(root / "targeted-case.json", proof)


def summary(output, expected):
    observations = []
    for item in sorted(output.rglob("status.json")):
        if item.parent.name == "android-ui":
            continue
        row = read_json(item)
        if "selected" in row:
            if row["state"] == "passed":
                credited = set(row["completed"])
            elif row["state"] == "expected_process_termination":
                credited = set(row["selected"].split(","))
            else:
                credited = set()
            observations.extend((test, row["state"], str(item.relative_to(output))) for test in sorted(credited))
    for item in sorted((output / "saf").glob("*.json")):
        if item.name == "plan.json":
            continue
        row = read_json(item)
        if row["result"] in ("passed", "expected_process_termination"):
            observations.append((row["command"][row["command"].index("class") + 1], row["result"],
                                 str(item.relative_to(output))))
    for item in sorted(output.rglob("*.verified.json")):
        if item.parent.name == "instrumentation":
            row = read_json(item)
            if row["public_boundary"] is True:
                observations.append((row["method"], "passed", str(item.relative_to(output))))
    failed_invocations = []
    for item in sorted(output.rglob("status.json")):
        row = read_json(item)
        if row.get("state") in {"failed", "timeout"}:
            failed_invocations.append(str(item.relative_to(output)))
    migration_errors = [str(item.relative_to(output)) for item in sorted(output.rglob("failed-fixtures.json"))]
    administered = {test for test, _, _ in observations}
    by_method = {test: [label for seen, label, _ in observations if seen == test] for test in sorted(administered)}
    result = {"expected": sorted(expected), "expected_count": len(expected),
              "executed_methods_with_verified_outcome": by_method, "executed_count": len(administered),
              "observed_invocations": observations, "not_verified": sorted(expected - administered),
              "unexpected": sorted(administered - expected), "failed_invocations": failed_invocations,
              "migration_failures": migration_errors, "scope": "device_candidate_only"}
    write_json(output / "inventory-result.json", result)
    return result


def read_legacy_fixture():
    path = Path(".github/scripts/android-045-migration.py")
    spec = importlib.util.spec_from_file_location("legacy_android_upgrade_fixture", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def print_fixture_diagnostic(trial):
    # Only instrumentation exception text and Java stack frames from the
    # disposable, synthetic test; never dump application data or host logs.
    captures = sorted((trial / "instrumentation").glob("*.stdout"))
    if not captures:
        print("No instrumentation stdout captured", flush=True)
        return
    print_stack_excerpt(captures[-1])


def print_stack_excerpt(path):
    print("Last instrumentation capture: " + path.name, flush=True)
    lines = path.read_text(errors="replace").splitlines()
    # A long stack or many successful tests can fill the excerpt before later failures.
    cls = method = None
    for line in lines:
        if line.startswith("INSTRUMENTATION_STATUS: class="):
            cls = line.split("=", 1)[1]
        elif line.startswith("INSTRUMENTATION_STATUS: test="):
            method = line.split("=", 1)[1]
        elif line.startswith("INSTRUMENTATION_STATUS_CODE:"):
            if (line.split(":", 1)[1].strip() not in ("0", "1")
                    and re.fullmatch(r"org\.preferanslab\.\w+", cls or "") and re.fullmatch(r"\w+", method or "")):
                print("Non-passing Android method:", cls + "#" + method, flush=True)
            cls = method = None
    count = 0
    for line in lines:
        if (line.startswith("INSTRUMENTATION_STATUS: stack=")
                or re.match(r"^\s+(?:at |Caused by: |Suppressed: )", line)
                or line.startswith("Caused by: ")
                or line.startswith("INSTRUMENTATION_STATUS_CODE:")):
            # Remove control characters, cap diagnostic size.
            print("  " + "".join(c for c in line if c.isprintable())[:400], flush=True)
            count += 1
            if count >= 45:
                break


def diagnostic_trials(repository, candidate, inputs, root, apk, first):
    first.capture_clean_fixture()
    failures = 0
    for index in range(1, 4):
        trial = root / f"trial-{index}"
        trial.mkdir()
        matrix = first if index == 1 else CandidateMatrix.observe_hosted_build(
            repository, candidate, inputs, trial, apk)
        matrix.output = trial
        print(f"DIAGNOSTIC trial {index}/3: MIG-08 missing-field", flush=True)
        try:
            result = matrix.single("MIG-08", "missing-field")
            require(matrix.retention_count == 1, "expected exactly one retention observation")
            write_json(trial / "result.json", {"state": "passed", "fixture": "MIG-08:missing-field",
                                             "observations": matrix.observations})
            print(f"DIAGNOSTIC trial {index}: PASS ({matrix.observations} invocations)", flush=True)
        except Exception as exc:
            failures += 1
            print(f"DIAGNOSTIC trial {index}: FAIL ({type(exc).__name__})", flush=True)
            if isinstance(exc, Rejected):
                print("Harness rejection: " + "".join(c for c in str(exc) if c.isprintable())[:400], flush=True)
            print_fixture_diagnostic(trial)
            write_json(trial / "result.json", {"state": "failed", "fixture": "MIG-08:missing-field",
                                             "observations": matrix.observations})
    print(f"DIAGNOSTIC result: {3 - failures}/3 passed; NOT full qualification", flush=True)
    require(failures == 0, "targeted MIG-08 diagnostic had failures")


# Every one of the 18 named transitions, spread across eight existing
# Android methods. Cover the seven distinct methods before the remaining
# four repeat trials, so a time limit does not obscure breadth of coverage.
FOCUS_117 = (
    ("panel-1", PROBES["probe-ui"]),
    ("training-choice", f"{APPLICATION_ID}.TableSmokeTest#trainingAuctionAndAllPass"),
    ("header-training", f"{APPLICATION_ID}.TableSmokeTest#tableHeaderLiveBothModes"),
    ("settled-score", f"{APPLICATION_ID}.TableSmokeTest#competitiveAuctionAndSettlement"),
    ("computed-hint", f"{APPLICATION_ID}.TableSmokeTest#actualDealFromTalonThroughSettlement"),
    ("pickup-hint", f"{APPLICATION_ID}.TableSmokeTest#pickupAdviceDiscardAndDeclaration"),
    ("review-settings", f"{APPLICATION_ID}.TableSmokeTest#completedReviewReadOnlyAndUnplayedPolicy"),
    ("forced-game-choice", f"{APPLICATION_ID}.TableSmokeTest#manualForcedMoveExecution"),
    *((f"panel-{i}", PROBES["probe-ui"]) for i in range(2, 6)),
)

def focused_ui_trials(matrix, root, expected):
    require(len(FOCUS_117) == 12 and len({name for name, _ in FOCUS_117}) == 12
            and {method for _, method in FOCUS_117} <= expected
            and {method.split("#")[1] for _, method in FOCUS_117} == set(TOOLBAR_TRANSITIONS)
            and sum(len(expected_toolbar_transitions(method)) for _, method in FOCUS_117) == 50,
            "focused toolbar diagnostic inventory differs")
    matrix.capture_clean_fixture()
    failures = []
    for name, method in FOCUS_117:
        try:
            clean_candidate_installation(matrix)
            invoke(matrix, root, name, method)
        except Exception as exc:
            failures.append(name)
            capture = root / "invocations" / name / "stdout.log"
            if capture.is_file():
                print_stack_excerpt(capture)
            print(f"Focused trial {name}: failed ({type(exc).__name__})", flush=True)
    require(not failures, "failed focused UI trials: " + ", ".join(failures))


def permitted_event(env):
    if env.get("GITHUB_REF") != "refs/heads/engineering/0.4.6-standard-recovery" or env.get("GITHUB_RUN_ATTEMPT") != "1":
        return False
    if env.get("GITHUB_EVENT_NAME") != "push":
        return False
    event = read_json(Path(env["GITHUB_EVENT_PATH"]))
    number = env.get("GITHUB_RUN_NUMBER")
    initial = number == "118" and event.get("before") == "221cebb2059d22a8702a108888773202c9e76dc4"
    return (initial and env.get("GITHUB_ACTOR") == env.get("GITHUB_TRIGGERING_ACTOR") == "user4856vw"
            and event.get("after") == env["GITHUB_SHA"]
            and all(event.get(k) is False for k in ("forced", "created", "deleted")))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", required=True, choices=("stability", "migration", "compatibility", "ui", "saf-wp10", "fixture-setup", *PROBES))
    parser.add_argument("--state", required=True, type=Path)
    args = parser.parse_args()
    state = args.state.resolve()
    output = state / "evidence"
    repository = Repository(Path.cwd())
    candidate = repository.candidate(SOURCE)
    repository.checkout(candidate)
    require(candidate["tree"] == TREE and permitted_event(os.environ), "unexpected device-candidate invocation")
    expected = set(read_json(Path("docs/releases/0.4.6/stage-iv/wp11/preparation/ANDROID-INVENTORY.json"))[
        "compiled_and_discovered"])
    require(len(expected) == 52, "device source inventory must contain all 52 pinned methods")
    frontends = ("DeviceResourceTest", "TableSmokeTest", "EngineDiagnosticsTest", "MascotTest",
                 "StageOneSettingsTest", "StageTwoTrainingTest")
    inputs = {"serial": "emulator-5554", "isolated_fixture": True, "clean_emulator_snapshot": "wp11-008-clean",
              "instrumentation_apk": state / "pair/instrumentation.apk", "baseline_apk": state / "predecessors/043.apk",
              "pause_predecessor_apk": state / "predecessors/044.apk", "delivered_045_apk": state / "predecessors/045.apk"}
    root = output / args.stage
    root.mkdir(parents=True)
    matrix = CandidateMatrix.observe_hosted_build(repository, candidate, inputs, root, state / "pair/app.apk")
    if args.stage == "focus-117":
        focused_ui_trials(matrix, root, expected)
        return
    if args.stage == "diagnostic":
        diagnostic_trials(repository, candidate, inputs, root, state / "pair/app.apk", matrix)
        return
    try:
        if args.stage == "fixture-setup":
            matrix.capture_clean_fixture()
            proof = matrix.single("MIG-06")
            require(matrix.retention_count == 1 and proof["settlement"]["deals"] == 2
                    and proof["settlement"]["statistics"] == 2 and proof["settlement"]["exactly_once"] is True,
                    "two genuine settlements required for WP10")
            verify_case("MIG-06", proof, matrix.new["sha256"], 0, expected_predecessor=DELIVERED_045)
            verify_retention("MIG-06", read_json(root / "retained-data/01-MIG-06.json"))
            write_json(root / "setup-proof.json", proof)
            write_json(root / "setup-result.json", {"state": "passed", "case": "MIG-06",
                       "observations": matrix.observations, "purpose": "WP10 snapshot only"})
        elif args.stage == "migration-07":
            focused_migration(matrix, root)
        elif args.stage == "retirement-only":
            failures = retirement_sequences(matrix, root)
            if failures:
                raise ExceptionGroup("Android retirement interruption checks failed", failures)
        elif args.stage == "stability":
            stability_checks(matrix, root)
        elif args.stage == "migration":
            # The targeted fixture reserved the clean snapshot before any install.
            matrix.reset_fixture()
            # reset_fixture already verified a clean device. Reuse the saved
            # snapshot rather than overwriting it after the targeted checks.
            matrix.initial_clean_fixture = True
            write_json(root / "inputs.json", {"candidate": candidate, "predecessor": DELIVERED_045,
                       "artifact": matrix.new, "instrumentation_sha256": matrix.instrument_hash,
                       "environment": environment(), "run_id": os.environ["GITHUB_RUN_ID"],
                       "start": datetime.now(timezone.utc).isoformat(),
                       "scope": "device_candidate_only", "independent_attestation": False})
            verify_matrix(matrix.run(), candidate, matrix.new["sha256"], expected_predecessor=DELIVERED_045)
            require(matrix.retention_count == 13, "incomplete delivered-predecessor retention inventory")
            write_json(root / "matrix-outcome.json", {"fixtures": matrix.retention_count,
                       "invocations": matrix.observations, "scope": "observed_on_disposable_emulator"})
        elif args.stage == "compatibility":
            matrix.predecessor_snapshot_version = 1
            legacy = read_legacy_fixture()
            legacy.OUTPUT = root
            legacy.upgrade_044(matrix)
        elif args.stage in PROBES:
            clean_candidate_installation(matrix)
            selection = PROBES[args.stage]
            require(selection in expected, "targeted regression differs from the pinned inventory")
            invoke(matrix, root, "targeted", selection)
        elif args.stage == "ui":
            ui_checks(matrix, root, expected, frontends)
        else:
            storage_checks(matrix, root, expected, inputs["serial"])
    except Exception:
        # The broad suites already captured individual failures before fixture reset.
        if args.stage in PROBES:
            captures = list(root.rglob("stdout.log"))
            if captures:
                print_stack_excerpt(max(captures, key=lambda path: path.stat().st_mtime_ns))
        raise
    finally:
        result = summary(output, expected)
    # Do not mislabel a failed earlier stage as a SAF failure. The final
    # verifier always requires every invocation, all 52 methods and all stages.
    if args.stage == "saf-wp10" and all(read_json(output / (stage + "-process.json"))["state"] == "success"
                                        for stage in ("migration", "ui")):
        require(result["executed_count"] == 52 and not result["not_verified"] and not result["unexpected"],
                "candidate device observations do not yet cover the complete 52-method inventory")


if __name__ == "__main__":
    main()
