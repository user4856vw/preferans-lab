"""Check the exact device-candidate invocation inventory and export typed public results."""
import argparse
from datetime import datetime, timezone
import os
from pathlib import Path
import re

from tools.release_engineering.artifact import APPLICATION_ID, CERTIFICATE, PREDECESSORS, expected_product
from tools.release_engineering.common import Rejected, digest, fields, file_sha, read_json, require, write_json
from tools.release_engineering.delivered_migration import expected_observations, verify_instrumentation, verify_retention
from tools.release_engineering.evidence import Repository
from tools.release_engineering.integrations import parse_instrumentation
from tools.release_engineering.migration_contract import verify_case, verify_matrix
from tools.run_stage_one_saf import CASES
from tools.saved_session import TEST_CLASS
from tools.wp11_045_upgrade import DELIVERED_045

SOURCE = "1d0909f9a2c73527a2cf33719bdc32d8d257330f"
TREE = "4ba4a5f906eac90241fc7098b74242360c42f522"
INVENTORY = "docs/releases/0.4.6/stage-iv/wp11/preparation/ANDROID-INVENTORY.json"
STAGES = ("fixture-setup", "compatibility", "probe-home", "probe-revoke", "probe-auto", "probe-ui", "probe-saf", "stability", "migration", "ui", "saf-wp10")
UI_GROUPS = ("DeviceResourceTest", "TableSmokeTest", "EngineDiagnosticsTest", "MascotTest",
             "StageOneSettingsTest", "StageTwoTrainingTest")
STAGE_FOUR = "org.preferanslab.StageFourDeviceTest#"
SUCCESSES = {"passed", "expected_process_termination"}
STATES = {"success", "running", "process-timeout", "process-failed", "monitor-failed", "monitor-missing"}
UNSIGNED_COMMANDS = (
    "build-checkout", "build-directory", "metadata-absent", "metadata-directory", "metadata-copy",
    "dependency-offline", "unsigned-build-graph", "supply-gate",
)
PREDECESSOR_PHASES = {f"predecessor-{version}-{check}" for version in ("043", "044", "045")
                      for check in ("download", "archive", "apk")}
GATE_LOGS = {"publisher-inputs": "supply-materialize", "supply-recheck": "supply-pre-signing",
             "permanent-certificate": "signing-validation", "signed-build": "build", "emulator-boot": "emulator"}
PUBLIC_GATE_EXCERPTS = {"publisher-inputs", "native-configure", "native-compile", "native-assets",
                        "device-avd", "emulator-boot"}
UNSIGNED_FAILURES = (
    ("storage-exhausted", (b"no space left on device", b"disk quota exceeded")),
    ("permission-denied", (b"permission denied", b"read-only file system")),
    ("verification-failed", (b"dependency verification failed", b"verified toolchain changed",
                             b"maven repository contains an extra or unsealed byte source")),
    ("pinned-offline-dependency-missing", (b"no cached version", b"not available for offline mode",
                                          b"verified wp11 maven file repository is unavailable")),
    ("android-platform-missing", (b"failed to find target with hash string", b"sdk location not found")),
    ("android-build-tools-missing", (b"failed to find build tools revision",)),
    ("ndk-unavailable", (b"ndk not configured", b"no versions of ndk", b"ndk was not found",
                         b"ndk is not installed", b"ndk did not have a source.properties file")),
    ("cmake-unavailable", (b"cmake was not found", b"cmake not found", b"failed to find cmake")),
    ("native-build-failed", (b"cmake error", b"ninja: build stopped")),
    ("file-missing", (b"no such file or directory",)),
)
UNSIGNED_LOG_HALF = 16 * 1024
UNSIGNED_EXCERPT_LIMIT = 768
TERMINAL_ESCAPE = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
ERROR_PREFIX = re.compile(r"^(?:fatal|error|caused by|cp|mkdir|git|timeout|bash|"
                          r"[a-z_][\w.]*(?:error|exception)):\s", re.IGNORECASE)
ENVIRONMENT_HEADER = re.compile(r"^(?:env|environment(?: dump| variables)?):", re.IGNORECASE)
ENVIRONMENT_VALUE = re.compile(r"^(?:export\s+|declare\s+|set\s+|[a-z_][a-z_0-9]*\s*=)", re.IGNORECASE)
SENSITIVE_LINE = re.compile(
    r"(?<![a-z0-9])(?:authorization|bearer|credential|credentials|cookie|secret|password|passwd|"
    r"passphrase|token|keystore|private[-_ ]key|api[-_ ]key|client[-_ ]secret)(?![a-z0-9])|"
    r"\b(?:sig|signature|x-amz-credential|x-amz-security-token)\s*=", re.IGNORECASE)
URL_START = re.compile(r"\b(?:[a-z][a-z0-9+.-]*://|(?:https?|ftp|file)(?::|%3a)(?:[/\\]|%2f)|www\.)",
                       re.IGNORECASE)
ABSOLUTE_PATH = re.compile(r"(?<![\w.])(?:[a-zA-Z]:[/\\]|/)[^\s'\"<>]+")
OPAQUE_VALUE = re.compile(r"\b(?:gh[pousr]_|github_pat_)[a-zA-Z0-9_]+|"
                          r"\beyJ[\w-]*\.[\w-]+\.[\w-]+|[a-zA-Z0-9_+/%=-]{24,}")
SUPPLY_PATH = re.compile(r"(?:sdk|jdk|gradle)/[A-Za-z0-9._+/-]{1,140}")
PRIVATE_SUPPLY_PATH = re.compile(r"token|secret|password|credential|keystore|private|signed[-_]?url", re.IGNORECASE)
SUPPLY_CHECK_MESSAGES = {
    "locked-inputs": "The caller or Gradle inputs do not match the reviewed supply lock.",
    "maven-cache-digests": "The sealed Maven cache does not match the pinned dependency files.",
    "maven-mirror-links": "The offline Maven repository does not match the sealed cache layout or links.",
    "installed-toolchain-snapshot": "The installed publisher input snapshot is missing or incomplete.",
    "installed-toolchain-inspection": "The installed toolchain could not be inspected with the required path boundaries.",
    "immutable-toolchain-inventory": "Published toolchain inputs changed or the package contains unexpected files.",
}
COMPATIBILITY = ("prepare044UpgradeData", "observeRestoredPosition", "verifyArchived044Deal",
                 "continueAndSettle", "observeRestoredPosition", "observeRestoredPosition")


def method_inventory(expected):
    rows = {}
    for case, _, position, _, calls in expected_observations():
        for step, (method, base) in enumerate(calls, 1):
            rows["migration/" + base] = (case, method, DELIVERED_045["sha256"], method.startswith("prepare"),
                                        Path(position).stem, step)
    for number, method in enumerate(COMPATIBILITY, 1):
        row = f"compatibility/instrumentation/{number:03}-MIG-06-{method}"
        rows[row] = ("MIG-06", method, PREDECESSORS[11][0], number == 1, "MIG-06", number)
    ui = {group: sorted(test for test in expected if test.split("#")[0].endswith("." + group))
          for group in UI_GROUPS}
    ui["large-font"] = ["org.preferanslab.TableSmokeTest#" + method for method in (
        "homeMenuTextFits", "tableHeaderLiveBothModes", "completedReviewReadOnlyAndUnplayedPolicy")]
    methods = {}
    for name, tests in ui.items():
        require(tests, f"empty UI group: {name}")
        args = {"font_scale": "1.3"} if name == "large-font" else {}
        if name == "TableSmokeTest":
            require(len(tests) == 24, "expected 24 individual table executions")
            for test in tests:
                methods["ui/invocations/TableSmokeTest--" + test.split("#")[1]] = ([test], "passed", {})
        else:
            methods[f"ui/invocations/{name}"] = (tests, "passed", args)
    for name, settings in (
            ("localizedStatisticsRemainReachableAfterRotation", {"font_scale": "1.6"}),
            ("recoverPublishedResearchDealAndBlockIncompatibleContinuation", {}),
            ("rejectConflictingBatchOnDevice", {})):
        methods[f"saf-wp10/invocations/{name}"] = (
            [STAGE_FOUR + name], "passed", {"fixture": "wp11-disposable", **settings})
    for action in ("close", "reset"):
        for boundary in ("before", "after"):
            ids = {"fixture": "wp11-disposable", "retirement_action": action, "retirement_stage": boundary}
            for suffix, method, outcome in (
                    ("prepare", "adaptRealSettlementsForLegacyRetirementFault", "passed"),
                    ("interrupt", "terminateAtRetirementCommitBoundary", "expected_process_termination"),
                    ("restore-1", "recoverRetirementInFreshProcess", "passed"),
                    ("restore-2", "recoverRetirementInFreshProcess", "passed")):
                methods[f"saf-wp10/invocations/{action}-{boundary}-{suffix}"] = ([STAGE_FOUR + method], outcome, ids)
    saf = {f"saf/{method}": f"{group}#{method}" for group, method in CASES}
    selected = ({TEST_CLASS + "#" + row[1] for row in rows.values()} |
                {method for summary, _, _ in methods.values() for method in summary} | set(saf.values()))
    require(len(expected) == 52 and selected == expected, "required 52-method Android inventory differs")
    methods.update({
        "probe-home/invocations/targeted": (["org.preferanslab.TableSmokeTest#homeMenuTextFits"], "passed", {}),
        "probe-revoke/invocations/targeted": (["org.preferanslab.StageOneSafControlledTest#unsupportedDescriptorsAndRevokedGrantsFailSafely"], "passed", {}),
        "probe-auto/invocations/targeted": (["org.preferanslab.TableSmokeTest#competitiveAutoDogfood"], "passed", {}),
        "probe-ui/invocations/targeted": (["org.preferanslab.TableSmokeTest#onDemandPanels"], "passed", {}),
        "probe-saf/invocations/targeted": (["org.preferanslab.StageOneSafControlledTest#providerWritesPersistedGrantAndReplaysImportedDeal"], "passed", {}),
    })
    for index in (1, 2):
        rows[f"stability/instrumentation/{index:03}-MIG-08-preparePosition"] = (
            "MIG-08", "preparePosition", DELIVERED_045["sha256"], True, "MIG-08", index)
        name = "localizedStatisticsRemainReachableAfterRotation"
        methods[f"stability/invocations/{name}-{index}"] = (
            [STAGE_FOUR + name], "passed", {"fixture": "wp11-disposable", "font_scale": "1.6"})
    methods["stability/invocations/competitiveAutoDogfood-2"] = (
        ["org.preferanslab.TableSmokeTest#competitiveAutoDogfood"], "passed", {})
    require(len(rows) + len(methods) + len(saf) == 141, "device invocation inventory differs")
    return rows, methods, saf


def result(identifier, methods, private_path, verify):
    if not private_path.is_file():
        return {"id": identifier, "methods": methods, "state": "missing"}
    try:
        return {"id": identifier, "methods": methods, **verify()}
    except (Rejected, KeyError, TypeError, ValueError, OSError):
        return {"id": identifier, "methods": methods, "state": "failed_verification"}


def redact_migration(root, identifier, row, app, instrument):
    case, method, predecessor, before, scenario, step = row
    prefix = root / identifier
    proof = read_json(prefix.with_suffix(".verified.json"))
    require(proof == {"scenario": scenario, "step": step,
                      "method": TEST_CLASS + "#" + method, "application": predecessor if before else app,
                      "instrumentation": instrument, "public_boundary": True}, "wrong installed pair or boundary")
    verify_instrumentation(lambda name: (root / name).read_bytes(), "emulator-5554", case, method, identifier)
    return {"state": "passed", "scenario": scenario, "step": step,
            "duration_seconds": read_json(prefix.with_suffix(".json"))["seconds"],
            "apk_sha256": proof["application"], "instrumentation_sha256": instrument}


def redact_device(root, directory, methods, outcome, args, app, instrument):
    path = root / directory
    record = read_json(path / "status.json")
    expected_selection = ",".join(methods)
    require(record["selected"] == expected_selection and record["state"] == outcome,
            "device invocation outcome or selection differs")
    settings = {record["argv"][i + 1]: record["argv"][i + 2] for i in range(len(record["argv"]) - 2)
                if record["argv"][i] == "-e"}
    require(settings == {"class": expected_selection, **args}, "device invocation arguments differ")
    require(record["installed"] == {"app": app, "instrumentation": instrument}, "wrong installed APK pair")
    raw = (path / "stdout.log").read_text(errors="replace")
    if outcome == "passed":
        require(record["exit_status"] == 0 and sorted(record["completed"]) == sorted(methods),
                "Android selection was not completed")
        parse_instrumentation(raw, set(methods))
    else:
        marker = read_json(path / "observation.json")
        require(record["completed"] == [] and marker["committedBoundary"] is True
                and marker["action"] == args["retirement_action"] and marker["stage"] == args["retirement_stage"]
                and type(marker["pid"]) is int and marker["pid"] > 0
                and record["termination_confirmed"] is True, "missing retirement boundary or termination")
    public = {"state": outcome, "apk_sha256": app, "instrumentation_sha256": instrument}
    expected_sites = toolbar_sites(methods)
    if expected_sites:
        receipts = verify_toolbar_report_receipts(methods, (path / "toolbar-proof.log").read_text())
        require(receipts == record["toolbar_transitions"], "raw and recorded toolbar receipts differ")
        require(re.findall(r"^installed-sha256=([0-9a-f]{64})$", (path / "apk-proof.log").read_text(), re.M) == [app],
                "missing runtime application proof")
        public["toolbar_transitions"] = receipts
    if directory == "ui/invocations/large-font":
        values = read_json(path / "font-scale.json")
        required = ["homeMenuTextFits", "tableHeaderLiveBothModes.game", "tableHeaderLiveBothModes.practice",
                    "completedReviewReadOnlyAndUnplayedPolicy"]
        require(type(values) is list and sorted(values) == sorted(screen + "=1.3" for screen in required),
                "incomplete or incorrect font measurements")
        public["font_scales"] = {line.split("=")[0]: float(line.split("=")[1]) for line in values}
    if directory.startswith("ui/invocations/TableSmokeTest--"):
        elapsed = record["duration_seconds"]
        require(type(elapsed) in (float, int) and 0 < elapsed < 2100, "missing individual table timing")
        public["duration_seconds"] = elapsed
    if methods == [STAGE_FOUR + "localizedStatisticsRemainReachableAfterRotation"]:
        observation = read_json(path / "observation.json")
        require(observation["publicBoundary"] is True and observation["locales"] == ["ru", "en"]
                and type(observation["fontScale"]) is float and abs(observation["fontScale"] - 1.6) < .001
                and digest(observation["statisticsJsonSha256"]),
                "missing statistics export evidence")
        public["locales"] = observation["locales"]
        public["font_scale"] = observation["fontScale"]
    return public


def redact_saf(root, identifier, method, product, app, instrument):
    plan = read_json(root / "saf/plan.json")
    require(plan["source_commit"] == product["commit"] and plan["source_tree"] == product["tree"]
            and plan["candidate_apk_sha256"] == app and plan["instrumentation_apk_sha256"] == instrument,
            "SAF fixture used another product or APK pair")
    record = read_json(root / (identifier + ".json"))
    require(record["command"][record["command"].index("class") + 1] == method, "wrong SAF selection")
    path = root / (identifier + ".out")
    raw = path.read_text(errors="replace")
    if method.endswith("#interruptAppAtPublicationBoundary"):
        require(record["result"] == "expected_process_termination"
                and type(record["terminated_pid"]) is int and record["terminated_pid"] > 0
                and re.findall(r"^INSTRUMENTATION_STATUS: wp1_saf_pid=(\d+)\s*$", raw, re.M) == [str(record["terminated_pid"])]
                and re.findall(r"^INSTRUMENTATION_STATUS: wp1_saf_hold=(\S+)\s*$", raw, re.M) == ["live-after-read"]
                and re.findall(r"^INSTRUMENTATION_STATUS: wp1_saf_interruption=(\S+)\s*$", raw, re.M) == ["staged-and-held"]
                and not re.search(r"^OK \(1 test\)", raw, re.M), "saf termination did not occur")
    else:
        require(record["result"] == "passed" and record["exit_status"] == 0, "unsuccessful SAF instrumentation")
        parse_instrumentation(raw, {method})
    return {"state": record["result"], "apk_sha256": app, "instrumentation_sha256": instrument}


def public_fixture_matrix(root, product, app, instrument):
    path = root / "migration/migration-matrix.json"
    matrix = verify_matrix(read_json(path), product, app, expected_predecessor=DELIVERED_045)
    fixtures = []
    for case, index, _, retention, _ in expected_observations():
        body = matrix["cases"][case][index]
        require(body["instrumentation_sha256"] == instrument and body["before_sha256"] == body["expected_sha256"],
                "candidate migration used another pair or logical position")
        preserve = read_json(root / "migration" / retention)
        verify_retention(case, preserve)
        position = {key: body[key] for key in ("before_sha256", "expected_sha256", "after_sha256")}
        require(all(digest(value) for value in position.values()), "invalid logical position fingerprint")
        fault = body["fault"]
        fault_flags = {} if fault is None else {key: value for key, value in fault.items() if key != "variant"}
        require(all(value is True for value in fault_flags.values()), "missing observed migration fault control")
        settlement = body["settlement"]
        counts = None if settlement is None else {key: settlement[key] for key in ("deals", "statistics", "tricks")}
        expected_deals = 2 if case == "MIG-06" else 1
        if case != "MIG-09":
            require(counts and counts["deals"] == expected_deals and type(counts["statistics"]) is int
                    and type(counts["tricks"]) is int and settlement["exactly_once"] is True,
                    "real recovery or settlement scope incomplete")
        else:
            require(counts is None, "deleted session incorrectly reports settlement")
        fixtures.append({"case": case, "fixture": index + 1, "position_fingerprints": position, "fault": fault_flags,
                         "settlement_counts": counts, "retained_installation": True,
                         "archive_reopened_in_training": case == "MIG-06",
                         "private_file_count": len(preserve["before"])})
    require(len(fixtures) == 13 and not (root / "migration/failed-fixtures.json").exists(),
            "a required 0.4.5 fixture failed or is missing")
    verify_compatibility(root, product, app, instrument)
    return {"state": "passed", "delivered_045": fixtures, "compatibility_044": "verified"}


def verify_compatibility(root, product, app, instrument):
    old = read_json(root / "compatibility/upgrade-from-044.json")
    require(old["candidate"] == product and old["apk"]["sha256"] == app and old["instrumentation_sha256"] == instrument
            and old["same_installation"] is True and old["previous"]["sha256"] == PREDECESSORS[11][0]
            and old["archive"]["archiveOperations"] is True and old["archive"]["competitiveSnapshotUnchanged"] is True
            and old["settlement"]["exactly_once"] is True, "prior-predecessor compatibility proof is incomplete")
    return {"state": "passed", "compatibility_044": "verified"}


def approved_pair(state, product, repository):
    directory = state / "pair"
    pair = read_json(directory / "manifest.json")
    fields(pair, "version candidate app instrumentation workflow_commit provider_run scope independent_acceptance", "APK pair")
    require(type(pair["version"]) is int and pair["version"] == 1 and pair["candidate"] == product
            and pair["scope"] == "device_candidate_only" and pair["independent_acceptance"] is False
            and re.fullmatch(r"[1-9][0-9]{0,19}", pair["provider_run"])
            and re.fullmatch(r"[a-f0-9]{40}", pair["workflow_commit"])
            and pair["provider_run"] == "50783370207"
            and pair["workflow_commit"] == "221cebb2059d22a8702a108888773202c9e76dc4"
            and pair["app"]["sha256"] == "0491ffcf4cf8c78b3637bbd4b25fb3163467fc9d8cbf9b80e3a0cd5028573909"
            and pair["instrumentation"]["sha256"] == "c76d4b579428a6d4119b5c830700c924799eec8a3dea55ad683e0a2d80976904",
            "APK pair provenance is inconsistent")
    identity = expected_product(repository, product)
    for name, package in (("app", APPLICATION_ID), ("instrumentation", APPLICATION_ID + ".test")):
        apk = pair[name]
        fields(apk, "application_id version_code version_name certificate sha256", "APK identity")
        path = directory / (name + ".apk")
        require(not path.is_symlink() and apk["certificate"] == CERTIFICATE and apk["application_id"] == package
                and file_sha(path) == apk["sha256"], "APK pair hash or permanent identity differs")
        if name == "app":
            require(all(apk[key] == value for key, value in identity.items()), "wrong app package or version")
        else:
            require(apk["version_code"] is None or type(apk["version_code"]) is int, "invalid test package code")
            require(apk["version_name"] in (None, "0.4.6", ""), "unexpected test package name")
    original = read_json(directory / "original-manifest.json")
    provenance = read_json(directory / "instrumentation-provenance.json")
    require(file_sha(directory / "original-manifest.json") == "d8834a741149f2bc871fac5bc6b9ab4b5307e2f493e70ff838dfcab6e12e7e92"
            and original["candidate"] == product and original["provider_run"] == "50774288659"
            and original["workflow_commit"] == "0be30f03061373ec15c89b804e4818314d5ab607"
            and original["app"] == pair["app"] and pair["app"]["version_code"] == 14
            and original["instrumentation"]["sha256"] == "aa9f40476b64389f7eb2bba556c996e4d2cf63a39168a66c2430bfaf6fd4fbea"
            and original["instrumentation"]["sha256"] != pair["instrumentation"]["sha256"],
            "retained application or reference instrumentation differs")
    require(provenance["app_original_build_run"] == "50454505075"
            and provenance["retained_pair_run"] == original["provider_run"]
            and provenance["app_retained_artifact"] == 17426197105
            and provenance["app_retained_archive_sha256"] == "e84342df88cb97413b81cf4a60ab70f423812d7441c484ce3422b5263f3f2e67"
            and provenance["app_sha256"] == pair["app"]["sha256"]
            and provenance["original_instrumentation_sha256"] == original["instrumentation"]["sha256"]
            and provenance["corrected_instrumentation_sha256"] == pair["instrumentation"]["sha256"]
            and provenance["instrumentation_build_run"] == pair["provider_run"]
            and provenance["instrumentation_workflow_commit"] == pair["workflow_commit"],
            "test-only rebuild provenance differs")
    caller = Path(os.environ["GITHUB_WORKSPACE"]) / "caller"
    paths = ["app/src/androidTest/java/org/preferanslab/" + name for name in
             ("DeviceChecks.java", "MigrationSessionTest.java", "PortableSafDevice.java", "PortableSafFixtureProvider.java",
              "StageOneSafControlledTest.java", "StageOneSafPlatformTest.java", "StageOneSettingsTest.java",
              "StageTwoTrainingTest.java", "StageFourDeviceTest.java", "TableSmokeTest.java")]
    require(provenance["test_source_sha256"] == {path: file_sha(caller / path) for path in paths},
            "corrected test source hashes differ")
    return pair


def check_stage(root, stage, product):
    private_path = root / f"{stage}-process.json"
    if not private_path.is_file():
        return {"state": "missing"}
    row = read_json(private_path)
    require(row.get("state") in STATES and row.get("candidate") == product, "unexpected device operation")
    code = row.get("exit_status")
    require(code is None or type(code) is int, "invalid stage exit status")
    return {"state": row["state"], "exit_status": code}


def public_supply(root, product):
    path = root / "supply-verification.json"
    if not path.is_file():
        return {"state": "missing"}
    proof = read_json(path)
    fields(proof, "product lock_sha256 metadata_sha256 installed_inventory_sha256 module_artifacts tool_files "
                  "publisher_archives", "prepared toolchain")
    require(proof["product"] == product and all(digest(proof[key]) for key in (
        "lock_sha256", "metadata_sha256", "installed_inventory_sha256"))
        and all(type(proof[key]) is int and proof[key] > 0 for key in ("module_artifacts", "tool_files"))
        and type(proof["publisher_archives"]) is int and proof["publisher_archives"] == 11,
        "invalid candidate input qualification record")
    return {"state": "verified", **proof}


def earlier_gates(root):
    phases = {
        "qualification": {"runner-resources", "dispatch-identity", "publisher-inputs",
                          "unsigned-dependency-and-build-graph", "predecessor-identity",
                          "native-configure", "native-compile", "native-assets"} | PREDECESSOR_PHASES,
        "build": {"supply-recheck", "permanent-certificate", "signed-build", "pair-identity"},
        "device": {"device-pair", "device-avd", "emulator-boot", "device-profile", "device-pair-recheck", *STAGES},
    }
    gates = {}
    for gate, allowed in phases.items():
        path = root / (gate + ".json")
        if not path.is_file():
            gates[gate] = {"state": "missing"}
            continue
        require(not path.is_symlink() and path.stat().st_size <= 512, "invalid private gate record")
        row = read_json(path)
        fields(row, "phase state exit_status", "private stage decision")
        state, code = row["state"], row["exit_status"]
        require(row["phase"] in allowed and ((state == "active" and code is None) or
                (type(code) is int and ((state == "passed" and code == 0) or
                                        (state == "failed" and 1 <= code <= 255)))), "unexpected private gate record")
        gates[gate] = row
    return gates


def unsigned_log(root, command):
    log = root / (command + ".log")
    if not log.is_file() or log.is_symlink():
        return (), False
    with log.open("rb") as stream:
        head = stream.read(UNSIGNED_LOG_HALF)
        tail_start = max(len(head), os.fstat(stream.fileno()).st_size - UNSIGNED_LOG_HALF)
        stream.seek(tail_start)
        tail = stream.read(UNSIGNED_LOG_HALF)
    if tail_start == len(head):
        return (head + tail,), False
    # Drop fragments at the read boundaries before parsing or redaction.
    return (head.rpartition(b"\n")[0], tail.partition(b"\n")[2]), True


def unsigned_failure(command, code, chunks):
    sample = b"\n".join(chunks).lower()
    if b"error while loading shared libraries" in sample:
        return "shared-library-load-failed"
    if code in (124, 126, 127):
        return {124: "timeout-exit", 126: "command-not-executable", 127: "exit-127"}[code]
    if command == "metadata-absent" and code == 1:
        return "metadata-already-present"
    for label, markers in UNSIGNED_FAILURES:
        if any(marker in sample for marker in markers):
            return label
    return "unclassified-command-failure"


def unsigned_error_excerpt(chunks, truncated):
    lines = []
    redacted = False
    for chunk in chunks:
        gradle_error = False
        for raw in chunk.decode("utf-8", errors="replace").splitlines():
            line = TERMINAL_ESCAPE.sub("", raw).strip()
            line = "".join(character if character.isprintable() else " " for character in line).strip()
            if line == "* What went wrong:":
                gradle_error = True
                continue
            if not line or line.startswith("* "):
                gradle_error = False
                continue
            line = line.lstrip("> \t")
            if ENVIRONMENT_HEADER.match(line) or line.startswith(("{", '["', "[{", "-----BEGIN ", "-----END ")):
                gradle_error = False
                redacted = True
                continue
            if not gradle_error and not ERROR_PREFIX.match(line):
                continue
            link = URL_START.search(line)
            if link:
                line = line[:link.start()].rstrip() + " [URL redacted]"
                redacted = True
                gradle_error = False
            if ENVIRONMENT_VALUE.match(line) or SENSITIVE_LINE.search(line):
                redacted = True
                continue
            cleaned = OPAQUE_VALUE.sub("[value redacted]", ABSOLUTE_PATH.sub("[path redacted]", line))
            redacted |= cleaned != line
            lines.append(cleaned)
    text = "\n".join(lines)
    return {"text": text[:UNSIGNED_EXCERPT_LIMIT].rstrip(),
            "truncated": truncated or len(text) > UNSIGNED_EXCERPT_LIMIT, "redacted": redacted}


def supply_admission_failure(root):
    path = root / "unsigned-supply-admission.json"
    if not path.exists():
        return None
    require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 8192, "invalid supply receipt file")
    row = read_json(path)
    fields(row, "check changes", "unsigned supply receipt")
    check, changes = row["check"], row["changes"]
    require(isinstance(check, str) and check in SUPPLY_CHECK_MESSAGES, "unexpected supply check")
    if check == "immutable-toolchain-inventory":
        fields(changes, "counts paths truncated", "supply inventory changes")
        counts, paths = changes["counts"], changes["paths"]
        fields(counts, "added removed modified", "supply inventory counts")
        fields(paths, "added removed modified", "supply inventory paths")
        require(all(type(count) is int and count >= 0 for count in counts.values()) and any(counts.values()),
                "invalid supply change counts")
        for kind, names in paths.items():
            require(isinstance(names, list) and len(names) <= min(6, counts[kind]) and all(
                isinstance(name, str) and SUPPLY_PATH.fullmatch(name) and not PRIVATE_SUPPLY_PATH.search(name)
                and all(part not in ("", ".", "..") for part in name.split("/")) for name in names),
                "invalid supply change paths")
            require(names == sorted(set(names)), "duplicate or unordered supply change paths")
        require(changes["truncated"] is any(len(paths[kind]) < counts[kind] for kind in counts),
                "supply sample does not match its counts")
    else:
        require(changes is None, "unexpected supply inventory changes")
    return {**row, "message": SUPPLY_CHECK_MESSAGES[check]}


def gate_failures(root, gates):
    failures = {}
    for gate, row in gates.items():
        if row["state"] != "failed":
            continue
        phase, code = row["phase"], row["exit_status"]
        log = phase.rsplit("-", 1)[0] if phase in PREDECESSOR_PHASES else GATE_LOGS.get(phase, phase)
        chunks, truncated = unsigned_log(root, log)
        record = {"phase": phase, "exit_status": code, "diagnostic": unsigned_failure(phase, code, chunks),
                  "log_sampled": any(chunks), "sample_truncated": truncated}
        if phase in PUBLIC_GATE_EXCERPTS:
            record["excerpt"] = unsigned_error_excerpt(chunks, truncated)
        failures[gate] = record
    return failures


def unsigned_commands(root):
    results = {}
    excerpts = {}
    for command in UNSIGNED_COMMANDS:
        path = root / ("unsigned-" + command + ".json")
        if not path.exists():
            continue
        require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 512,
                "invalid unsigned command receipt file")
        row = read_json(path)
        fields(row, "state exit_status", "unsigned command receipt")
        state, code = row["state"], row["exit_status"]
        require((state == "active" and code is None) or
                (type(code) is int and ((state == "passed" and code == 0) or
                                        (state == "failed" and 1 <= code <= 255))),
                "unsigned command state disagrees with exit status")
        results[command] = row
        if state == "failed":
            chunks, truncated = unsigned_log(root, command)
            results[command] = {**row, "diagnostic": unsigned_failure(command, code, chunks)}
            if command != "supply-gate":
                excerpts[command] = unsigned_error_excerpt(chunks, truncated)
    return results, excerpts


def baseline_count(rows):
    # Preserve the old denominator: one group credit only after every table method passes.
    prior = [row for row in rows if not row["id"].startswith("stability/")]
    table = [row for row in prior if row["id"].startswith("ui/invocations/TableSmokeTest--")]
    require(len(table) == 24 and len(prior) == 136, "baseline inventory drift")
    return (sum(row["state"] in SUCCESSES for row in prior if row not in table)
            + int(all(row["state"] == "passed" for row in table)))


def safe_report(state, source):
    repository = Repository(source)
    product = repository.candidate(SOURCE)
    repository.checkout(product)
    require(product["tree"] == TREE, "unexpected product tree")
    expected = set(read_json(source / INVENTORY)["compiled_and_discovered"])
    migration, device, saf = method_inventory(expected)
    root = state / "evidence"
    pair = None
    if (state / "pair/manifest.json").is_file():
        pair = approved_pair(state, product, repository)
    app, instrument = (pair["app"]["sha256"], pair["instrumentation"]["sha256"]) if pair else (None, None)
    rows = []
    for name, row in migration.items():
        entry = result(name, [TEST_CLASS + "#" + row[1]], root / (name + ".json"),
                       lambda: redact_migration(root, name, row, app, instrument))
        entry.update(scenario=row[4], step=row[5])
        rows.append(entry)
    for name, (methods, outcome, args) in device.items():
        rows.append(result(name, methods, root / name / "status.json",
                           lambda: redact_device(root, name, methods, outcome, args, app, instrument)))
    for name, method in saf.items():
        rows.append(result(name, [method], root / (name + ".json"),
                           lambda: redact_saf(root, name, method, product, app, instrument)))
    stages = {stage: check_stage(root, stage, product) for stage in STAGES}
    supply = {"state": "standard_sdkmanager", "app_build_run": "50454505075", "retained_pair_run": "50783370207",
              "artifact_id": 17429024008,
              "instrumentation_build_run": "50783370207",
              "archive_sha256": "7bf0af3ee28f34f96d2fa86053c1343f533512edf84b545f9082797c91ab0b2d"}
    verified_methods = {test for row in rows if row["state"] in SUCCESSES for test in row["methods"]}
    fixtures = result("fixture-matrices", [], root / "migration/migration-matrix.json",
                      lambda: public_fixture_matrix(root, product, app, instrument))
    missing, failed = [], []
    for row in rows:
        if row["state"] == "missing":
            missing.append(row["id"])
        elif row["state"] not in SUCCESSES:
            failed.append(row["id"])
    actual_private = ({path.relative_to(root).as_posix().removesuffix(".json")
                       for stage in ("migration", "compatibility", "stability") for path in (root / stage / "instrumentation").glob("*.json")
                       if not path.name.endswith(".verified.json")} |
                      {path.parent.relative_to(root).as_posix()
                       for stage in STAGES for path in (root / stage / "invocations").glob("*/status.json")} |
                      {"saf/" + path.stem for path in (root / "saf").glob("*.json") if path.name != "plan.json"})
    unexpected = actual_private - set(migration) - set(device) - set(saf)
    ready = bool(pair and fixtures["state"] == "passed"
                 and os.environ.get("WP11_DEVICE_COMPLETE") == "1"
                 and not missing and not failed and not unexpected
                 and verified_methods == expected and all(row["state"] == "success" and row["exit_status"] == 0
                                                            for row in stages.values()))
    compatibility = result("compatibility-proof", [], root / "compatibility/upgrade-from-044.json",
                           lambda: verify_compatibility(root, product, app, instrument))
    required_transitions = sum(len(toolbar_sites(methods)) for methods, _, _ in device.values())
    require(required_transitions == 29, "full toolbar transition inventory differs")
    verified_transitions = sum(len(row.get("toolbar_transitions", {})) for row in rows if row["state"] == "passed")
    ready = bool(ready and compatibility["state"] == "passed" and verified_transitions == required_transitions)
    partial = {"qualification_scope": "retained_app_and_tests_full_device_checks",
               "test_provider_run": os.environ["GITHUB_RUN_ID"], "test_workflow_commit": os.environ["GITHUB_WORKFLOW_SHA"],
               "historical_evidence_not_relabelled": True,
               "compatibility_proof": compatibility,
               "instrumentation_provenance": read_json(state / "pair/instrumentation-provenance.json") if pair else None}
    return {"scope": "device_candidate_only", "product": product, "artifact_pair": pair, "stages": stages, "supply": supply,
            **partial,
            "baseline_required": 113, "baseline_verified": baseline_count(rows),
            "expected_method_count": len(expected), "verified_method_count": len(verified_methods),
            "required_invocation_count": len(rows), "verified_invocation_count": len(rows) - len(missing) - len(failed),
            "missing_invocations": missing, "failed_invocations": failed, "unexpected_invocation_count": len(unexpected),
            "fixture_result": fixtures, "invocations": rows, "review_ready": ready,
            "required_toolbar_transition_count": required_transitions, "verified_toolbar_transition_count": verified_transitions,
            "recorded_at": datetime.now(timezone.utc).isoformat(), "independent_acceptance": False}


def focused_report(state, source):
    full = safe_report(state, source)
    require(full["review_ready"] is False and full["unexpected_invocation_count"] == 0,
            "unexpected full or out-of-scope evidence")
    product = full["product"]
    pair = full["artifact_pair"]
    app, test = pair["app"]["sha256"], pair["instrumentation"]["sha256"]
    root = state / "evidence"
    expected = set(read_json(source / INVENTORY)["compiled_and_discovered"])
    migration, device, _ = method_inventory(expected)
    mig_ids = {name for name, row in migration.items() if row[4] == "MIG-07" and name.startswith("migration/")}
    retirement_ids = {name for name in device if re.fullmatch(
        r"saf-wp10/invocations/(close|reset)-(before|after)-(prepare|interrupt|restore-1|restore-2)", name)}
    ids = mig_ids | retirement_ids
    require(len(mig_ids) == 5 and len(retirement_ids) == 16, "focused inventory drift")
    rows = [row for row in full["invocations"] if row["id"] in ids]
    require(len(rows) == 21 and {row["id"] for row in rows} == ids, "missing focused result inventory")
    require(all(row["state"] == "missing" for row in full["invocations"] if row["id"] not in ids),
            "unexpected unrelated regressions in focused diagnostic")
    stages = {name: check_stage(root, name, product) for name in ("fixture-setup", "migration-07", "retirement-only")}

    def verify_mig07():
        proof = read_json(root / "migration/targeted-case.json")
        verify_case("MIG-07", proof, app, 0, expected_predecessor=DELIVERED_045)
        require(proof["instrumentation_sha256"] == test and proof["settlement"]["deals"] == 1,
                "MIG-07 candidate or settlement differs")
        verify_retention("MIG-07", read_json(root / "migration/retained-data/07-MIG-07.json"))
        return {"state": "passed", "paused_after_upgrade": True, "same_installation": True,
                "retention_verified": True, "settlements": 1}

    mig_case = result("MIG-07", [], root / "migration/targeted-case.json", verify_mig07)
    # Every boundary must have preparation, observed process termination, and
    # both recovery invocations. The stage also enforces on-disk equality and distinct PIDs.
    passed = sum(row["state"] in SUCCESSES for row in rows)
    ready = (passed == 21 and mig_case["state"] == "passed"
             and all(r == {"state": "success", "exit_status": 0} for r in stages.values()))
    return {"scope": "focused-diagnostic-only", "release_qualified": False, "review_ready": False,
            "candidate": product, "app_sha256": app, "instrumentation_sha256": test,
            "provider_run": pair["provider_run"], "workflow_commit": pair["workflow_commit"],
            "stages": stages, "migration_case": mig_case, "verified_invocation_count": passed,
            "required_invocation_count": 21, "invocations": rows, "targeted_pass": ready}


def selection_fixture_controls(root, product, app, instrument, migration):
    setup = result("fixture-setup", [], root / "fixture-setup/setup-proof.json",
                   lambda: verify_selection_setup(root, app, instrument))
    compatible = result("compatibility-proof", [], root / "compatibility/upgrade-from-044.json",
                        lambda: verify_compatibility(root, product, app, instrument))
    rows = []
    for name, row in migration.items():
        if not name.startswith("compatibility/"):
            continue
        rows.append(result(name, [TEST_CLASS + "#" + row[1]], root / (name + ".json"),
                           lambda: redact_migration(root, name, row, app, instrument)))
    require(len(rows) == 6, "legacy acceptance inventory changed")
    return {"setup": setup, "compatibility": compatible, "compatibility_invocations": rows}


def verify_selection_setup(root, app, instrument):
    proof = read_json(root / "fixture-setup/setup-proof.json")
    verify_case("MIG-06", proof, app, 0, expected_predecessor=DELIVERED_045)
    require(proof["instrumentation_sha256"] == instrument and proof["settlement"]["deals"] == 2
            and proof["settlement"]["statistics"] == 2 and proof["settlement"]["exactly_once"] is True,
            "wrong instrument or incomplete fixture")
    verify_retention("MIG-06", read_json(root / "fixture-setup/retained-data/01-MIG-06.json"))
    return {"state": "passed", "retained_installation": True, "settlements": 2}


# Independently pinned focused evidence inventory. The offline checks compare
# this plan with the driver and the 18 actual Java call sites.
TOOLBAR_REPORT_PLAN = {
    **{f"panel-{i}": "onDemandPanels" for i in range(1, 6)},
    "training-choice": "trainingAuctionAndAllPass",
    "header-training": "tableHeaderLiveBothModes",
    "settled-score": "competitiveAuctionAndSettlement",
    "computed-hint": "actualDealFromTalonThroughSettlement",
    "pickup-hint": "pickupAdviceDiscardAndDeclaration",
    "review-settings": "completedReviewReadOnlyAndUnplayedPolicy",
    "forced-game-choice": "manualForcedMoveExecution",
}
TOOLBAR_REPORT_SITES = {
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


def toolbar_sites(methods):
    result = {}
    for method in methods:
        if method.startswith("org.preferanslab.TableSmokeTest#"):
            result.update(TOOLBAR_REPORT_SITES.get(method.split("#")[1], {}))
    return result


def verify_toolbar_report_receipts(methods, log):
    expected = toolbar_sites([methods] if isinstance(methods, str) else methods)
    rows = re.findall(r"^toolbar ([a-z0-9-]+) verified expected=([A-Z_]+) elapsedMs=([0-9]+)\r?$", log, re.M)
    receipts = {site: {"destination": dest, "elapsed_ms": int(elapsed)} for site, dest, elapsed in rows}
    require(len(rows) == len(expected) and {site: value["destination"] for site, value in receipts.items()} == expected
            and not re.search(r"^toolbar [a-z0-9-]+ failed phase=", log, re.M),
            "toolbar receipt inventory or result differs")
    return receipts


def focused_ui_report(state, source):
    repository = Repository(source)
    product = repository.candidate(SOURCE)
    repository.checkout(product)
    require(product["tree"] == TREE, "wrong product tree")
    pair = approved_pair(state, product, repository)
    app, test = pair["app"]["sha256"], pair["instrumentation"]["sha256"]
    root = state / "evidence"
    base = root / "focus-117/invocations"
    plan = {name: "org.preferanslab.TableSmokeTest#" + method for name, method in TOOLBAR_REPORT_PLAN.items()}
    expected = set(read_json(source / INVENTORY)["compiled_and_discovered"])
    method_inventory(expected) # full, unchanged regression contract remains mandatory later
    expected_receipts = lambda method: TOOLBAR_REPORT_SITES[method.split("#")[1]]
    check_receipts = verify_toolbar_report_receipts
    require(len(plan) == 12 and set(plan.values()) <= expected
            and len(set(plan.values())) == 8
            and sum(len(expected_receipts(method)) for method in plan.values()) == 50,
            "focused toolbar inventory differs")
    unexpected = sorted(p.name for p in base.iterdir() if p.name not in plan) if base.is_dir() else []
    rows = []
    for name, method in plan.items():
        path = base / name
        transition = state / "diagnostics/focus-117" / name / "transitions.log"
        wanted = expected_receipts(method)
        row = {"id": name, "method": method, "state": "missing", "required_toolbar_sites": sorted(wanted)}
        # Partial observations are diagnostic only. Capture the precise failed
        # site and available snapshot channels without crediting a failed test.
        exported = transition.read_text(errors="replace") if transition.is_file() else ""
        log = "\n".join(line.split("I PreferansDiag: ", 1)[1] for line in exported.splitlines()
                        if "I PreferansDiag: " in line)
        finished = re.findall(r"^toolbar ([a-z0-9-]+) verified expected=([A-Z_]+) elapsedMs=([0-9]+)$", log, re.M)
        row["observed_toolbar_sites"] = sorted(site for site in wanted
            if sum(s == site for s, _, _ in finished) == 1
            and any(s == site and dest == wanted[site] for s, dest, _ in finished))
        failed = re.findall(r"^toolbar ([a-z0-9-]+) failed phase=([a-z-]+) expected=([A-Z_]+)", log, re.M)
        row["toolbar_failures"] = [
            {"site": site, "phase": phase, "destination": dest,
             "screenshot_present": (transition.parent / f"toolbar-{site}-failed.png").is_file(),
             "hierarchy_present": (transition.parent / f"toolbar-{site}-failed.xml").is_file()}
            for site, phase, dest in failed if site in wanted and dest == wanted[site]
            and phase in ("before-touch", "inject-touch", "await-destination", "verify-destination-content")]
        if (path / "status.json").is_file():
            try:
                observed = redact_device(root, f"focus-117/invocations/{name}", [method], "passed", {}, app, test)
                require(re.findall(r"^installed-sha256=([0-9a-f]{64})$", (path / "apk-proof.log").read_text(), re.M) == [app],
                        "missing runtime application proof")
                receipts = check_receipts(method, (path / "toolbar-proof.log").read_text())
                require(receipts == read_json(path / "status.json")["toolbar_transitions"]
                        and receipts == check_receipts(method, log), "raw, recorded and exported toolbar receipts differ")
                if name.startswith("panel-"):
                    markers = ["analysis-unpin observed unchanged game and restored width",
                               *[f"settings-choice observed settings_{key} index=2" for key in ("budget", "speed", "surface")],
                               "settings-save observed all three applied values and persistence"]
                    require(all(exported.count(marker) == 1 for marker in markers),
                            "missing or duplicated focused UI transition observation")
                row.update(observed, toolbar_transitions=receipts)
            except (Rejected, KeyError, TypeError, ValueError, OSError):
                row["state"] = "failed_verification"
        rows.append(row)
    stages = {"focus-117": check_stage(root, "focus-117", product)}
    passed = sum(row["state"] == "passed" for row in rows)
    transitions = sum(len(row.get("toolbar_transitions", {})) for row in rows if row["state"] == "passed")
    ready = (passed == 12 and transitions == 50 and not unexpected
             and stages["focus-117"] == {"state": "success", "exit_status": 0})
    return {"scope": "focused-toolbar-diagnostic-only", "release_qualified": False, "review_ready": False,
            "independent_acceptance": False, "candidate": product, "provider_run": pair["provider_run"],
            "workflow_commit": pair["workflow_commit"], "app_sha256": app, "instrumentation_sha256": test,
            "required_invocation_count": 12, "verified_invocation_count": passed,
            "required_toolbar_transition_count": 50, "verified_toolbar_transition_count": transitions,
            "required_distinct_toolbar_sites": 18, "unexpected_invocation_count": len(unexpected),
            "invocations": rows, "stages": stages, "targeted_pass": ready}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--state", type=Path, required=True)
    parser.add_argument("--require-complete", action="store_true")
    parser.add_argument("--focus-117", action="store_true")
    args = parser.parse_args()
    state = args.state.absolute()
    source = Path.cwd().resolve()
    require(state.resolve() == state and state.is_dir() and not state.is_relative_to(source), "unsafe evidence state")
    if args.focus_117:
        require(not args.require_complete, "focused checks cannot qualify a release")
        try:
            report = focused_ui_report(state, source)
        except (Rejected, KeyError, TypeError, ValueError, OSError):
            report = {"scope": "focused-toolbar-diagnostic-only", "release_qualified": False, "review_ready": False,
                      "targeted_pass": False, "state": "report_input_rejected"}
        write_json(state / "diagnostics/targeted-results.json", report)
        return
    public = state / "public-evidence"
    public.mkdir(mode=0o700)
    try:
        report = safe_report(state, source)
    except (Rejected, KeyError, TypeError, ValueError, OSError):
        # No unvalidated file name, log line, arbitrary error text, or credential crosses this boundary.
        report = {"scope": "device_candidate_only", "source": SOURCE, "tree": TREE, "expected_method_count": 52,
                  "state": "report_input_rejected", "review_ready": False, "independent_acceptance": False}
    output = public / "device-observations.json"
    write_json(output, report)
    (public / "SHA256SUMS").write_text(file_sha(output) + "  device-observations.json\n")
    require(not args.require_complete or report["review_ready"], "incomplete required Android device evidence")


if __name__ == "__main__":
    main()
