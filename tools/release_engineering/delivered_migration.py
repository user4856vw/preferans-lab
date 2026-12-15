"""Authenticate and check the supplemental delivered 0.4.5 migration evidence."""
import json
import math
import re

from .common import Rejected, canonical, digest, fields, path_in, read_json, require, sha, unique_object
from .migration_contract import CASE_IDS, CORRUPTIONS, PHASES, verify_matrix

SUMMARY_FILES = ("inputs.json", "local-observations.json", "migration-matrix.json")
RAW_DIRECTORIES = ("position-observations", "retained-data", "instrumentation")


def methods_for_case(case):
    methods = ["prepare045UpgradeData" if case == "MIG-06" else "preparePosition"]
    if case == "MIG-06":
        methods.append("verify045ArchiveAfterUpgrade")
    if case == "MIG-08":
        methods.append("rejectsDamagedPersistence")
    if case == "MIG-09":
        return methods + ["observeMissingSessionLaunch"]
    methods.extend(("observeRestoredPosition", "continueAndSettle", "observeRestoredPosition", "observeRestoredPosition"))
    if case == "MIG-10":
        methods.extend(["observeRestoredPosition"] * 3)
    return methods


def expected_observations():
    fixture = invocation = 0
    for case in PHASES:
        for index, variant in enumerate(CORRUPTIONS if case == "MIG-08" else (None,)):
            fixture += 1
            label = f"{case}-{variant}" if variant is not None else case
            position = f"position-observations/{label}.json"
            retention = f"retained-data/{fixture:02}-{case}.json"
            calls = []
            for method in methods_for_case(case):
                invocation += 1
                calls.append((method, f"instrumentation/{invocation:03}-{case}-{method}"))
            yield case, index, position, retention, calls


def authenticated_reader(root, candidate, app, instrumentation, trust, observations, check):
    names = set(SUMMARY_FILES)
    for _, _, position, retention, calls in observations:
        names.update((position, retention))
        names.update(f"{base}.{suffix}" for _, base in calls for suffix in ("json", "stdout", "stderr"))
    proof = trust.verify(read_json(path_in(root, "attestation.json")), "producer:android-migration")
    fields(proof, "version scope candidate apk_sha256 instrumentation_sha256 files", "delivered migration attestation")
    require(proof["version"] == 2 and proof["scope"] == "delivered-045" and proof["candidate"] == candidate
            and proof["apk_sha256"] == app["sha256"] and proof["instrumentation_sha256"] == instrumentation
            and isinstance(proof["files"], dict) and proof["files"].keys() == names,
            "delivered migration attestation lacks the complete v2 observation inventory")
    for directory in RAW_DIRECTORIES:
        path = path_in(root, directory)
        require(path.is_dir(), f"missing delivered migration evidence directory: {directory}")
        expected = {name for name in names if name.startswith(directory + "/")}
        require({f"{directory}/{item.name}" for item in path.iterdir()} == expected,
                f"incomplete or ambiguous delivered migration observations: {directory}")
    require(not path_in(root, "failed-fixtures.json").exists(), "delivered migration has failed fixture evidence")
    def read(name):
        check()
        path = path_in(root, name)
        require(path.is_file(), f"missing authenticated delivered observation: {name}")
        data = path.read_bytes()
        require(proof["files"][name] == sha(data), f"unauthenticated delivered observation: {name}")
        return data

    return read


def observation_json(read, name):
    data = read(name)
    try:
        return json.loads(data, object_pairs_hook=unique_object,
                          parse_constant=lambda value: require(False, f"invalid observation number: {value}"))
    except ValueError as exc:
        raise Rejected(f"invalid delivered observation JSON {name}: {exc}") from exc


def verify_retention(case, record):
    from tools.saved_session import OBSERVATION, SESSION
    from tools.wp11_045_upgrade import ARCHIVE, SETTINGS, TRAINING, same_retained_files

    fields(record, "case before after_replacement after_restore archive_reopen same_uid_and_first_install_time",
           "delivered retention observation")
    require(record["case"] == case and record["same_uid_and_first_install_time"] is True,
            f"{case} device identity or first install time was not retained")
    for key in ("before", "after_replacement", "after_restore"):
        inventory = record[key]
        if key == "after_restore" and case == "MIG-09":
            require(inventory is None, "deleted session must not carry a successful restore inventory")
            continue
        require(isinstance(inventory, dict) and {SESSION, SETTINGS} <= inventory.keys()
                and all(re.fullmatch(r"(?:shared_prefs|files)/[A-Za-z0-9./_-]+", name)
                        and name != OBSERVATION and all(part not in ("", ".", "..") for part in name.split("/"))
                        and digest(value) for name, value in inventory.items()),
                f"{case} incomplete or invalid private-file digest inventory: {key}")
    require(record["before"] == record["after_replacement"], f"{case} installed update changed retained data")
    if case != "MIG-09":
        same_retained_files(record["before"], record["after_restore"])
    reopened = record["archive_reopen"]
    if case == "MIG-06":
        expected = {"publicBoundary", "predecessorArchiveReopened", "competitiveSnapshotUnchanged"}
        require({ARCHIVE, TRAINING} <= record["before"].keys() and isinstance(reopened, dict)
                and reopened.keys() == expected and all(value is True for value in reopened.values()),
                "completed predecessor archive or isolated training reopen was not observed")
    else:
        require(reopened is None, f"{case} has an unrelated archive observation")


def verify_instrumentation(read, serial, case, method, prefix):
    from .integrations import parse_instrumentation
    from tools.saved_session import RUNNER, TEST_CLASS

    test_id = f"{TEST_CLASS}#{method}"
    expected = ["adb", "-s", serial, "shell", "am", "instrument", "-w", "-r", "-e", "class", test_id,
                "-e", "migration_case", case, RUNNER]
    info = observation_json(read, prefix + ".json")
    fields(info, "argv seconds timed_out exit_status", "delivered instrumentation observation")
    require(info["argv"] == expected and info["timed_out"] is False and type(info["exit_status"]) is int
            and info["exit_status"] == 0 and type(info["seconds"]) in (int, float)
            and math.isfinite(info["seconds"]) and 0 <= info["seconds"] <= 275,
            f"{case} did not complete the expected Android instrumentation: {method}")
    parse_instrumentation(read(prefix + ".stdout").decode(errors="replace"), {test_id})
    read(prefix + ".stderr")


def verify_delivered(root, candidate, app, instrumentation, trust, *, check=lambda: None):
    from tools.wp11_045_upgrade import DELIVERED_045, verify_upgrade_inputs

    observations = tuple(expected_observations())
    read = authenticated_reader(root, candidate, app, instrumentation, trust, observations, check)
    inputs, report, matrix = (observation_json(read, name) for name in SUMMARY_FILES)
    serial = inputs["device_serial"]
    verify_upgrade_inputs(inputs["predecessor"], app)
    require(inputs["candidate"] == report["candidate"] == candidate and inputs["candidate_apk"] == app
            and inputs["instrumentation_sha256"] == instrumentation and report["cases"] == sorted(CASE_IDS)
            and type(report["fixtures"]) is int and report["fixtures"] == len(observations)
            and type(report["instrumentation_invocations"]) is int
            and report["instrumentation_invocations"] == sum(len(calls) for *_, calls in observations)
            and type(report["exit_status"]) is int and report["exit_status"] == 0
            and isinstance(serial, str) and re.fullmatch(r"emulator-[0-9]+", serial),
            "delivered 0.4.5 migration inventory is incomplete or bound to other bytes")
    verify_matrix(matrix, candidate, app["sha256"], expected_predecessor=DELIVERED_045)
    for case, index, position, retention, calls in observations:
        check()
        row = matrix["cases"][case][index]
        require(row["candidate_apk"] == app and row["instrumentation_sha256"] == instrumentation
                and row["before_sha256"] == row["expected_sha256"],
                f"{case} has inconsistent version-2 state or APK identity")
        expected_raw = {key: value for key, value in row.items() if key != "settlement"}
        if case == "MIG-10":
            expected_raw["fault"] = {key: value for key, value in row["fault"].items() if key != "statistics_repaired_once"}
        require(canonical(observation_json(read, position)) == canonical(expected_raw),
                f"{case} authenticated position observation contradicts its summary")
        pause = row["pause"]
        require(type(pause["samples_before"]) is int and type(pause["samples_after"]) is int,
                f"{case} solver budget observations must be integer counts")
        if row["fault"] is not None:
            require(all(value is True for key, value in row["fault"].items() if key != "variant"),
                    f"{case} fault observations must be positive booleans")
        if case != "MIG-09":
            expected_deals = 2 if case == "MIG-06" else 1
            settlement = row["settlement"]
            require(pause["before"] is pause["after"] and pause["auto_history_before"] is pause["auto_history_after"]
                    and settlement["deals"] == expected_deals and type(settlement["statistics"]) is int
                    and type(settlement["tricks"]) is int,
                    f"{case} pause state or exactly-once settlement changed")
        verify_retention(case, observation_json(read, retention))
        for method, prefix in calls:
            verify_instrumentation(read, serial, case, method, prefix)
    check()
