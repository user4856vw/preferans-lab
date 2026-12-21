"""Offline regression tests for migration and device evidence. Run from the repository root with PYTHONPATH=."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from tools.release_engineering.common import Rejected, read_json, write_json
from tools.release_engineering.delivered_migration import methods_for_case
from tools.wp11_045_upgrade import DELIVERED_045, DeliveredPredecessorMatrix

HERE = Path(__file__).parent
driver = runpy.run_path(str(HERE / "wp11-device-008.py"))
report = runpy.run_path(str(HERE / "wp11-device-evidence-009.py"))
Matrix = driver["CandidateMatrix"]
APP = "a" * 64
TEST = "b" * 64


class FixtureDevice:
    """Replace only the disposable device and its responses. Never contacts adb."""
    serial = "emulator-5554"
    prefix = ["adb", "-s", "emulator-5554"]

    def shell(self, *args, **kwargs):
        if args[:2] == ("pm", "path"):
            return "package:/" + args[2] + ".apk"
        if args[0] == "sha256sum":
            return TEST if ".test.apk" in args[1] else self.app
        return ""

    def adb(self, *args, **kwargs):
        if args[:2] == ("emu", "avd"):
            return "OK\n"
        return "installed-sha256=" + self.app + "\nPreferansDiag\n"

    def private_bytes(self, path):
        return b'{"publicBoundary":true}'


def simulated_deal(matrix, case, variant=None):
    for method in methods_for_case(case):
        apk = DELIVERED_045 if method.startswith("prepare") else {"sha256": APP}
        matrix.device.app = apk["sha256"]
        matrix.instrument(case, method, apk)
        if method.startswith("prepare"):
            matrix.retention_count += 1
    return {"settlement": {"deals": 2, "statistics": 2}}


def replay(state, failure):
    matrix = Matrix.__new__(Matrix)
    matrix.output = state / "evidence/migration"
    matrix.output.mkdir(parents=True)
    matrix.candidate = {}
    matrix.observations = matrix.retention_count = 0
    matrix.instrument_hash = TEST
    matrix.device = FixtureDevice()
    order = []

    def transport(argv, **kwargs):
        case = argv[argv.index("migration_case") + 1]
        cls, method = argv[argv.index("class") + 1].split("#")
        order.append((case, method))
        start = f"INSTRUMENTATION_STATUS: class={cls}\nINSTRUMENTATION_STATUS: test={method}\n"
        log = start + "INSTRUMENTATION_STATUS_CODE: 1\n" + start
        if matrix.scenario == failure and method == "preparePosition":
            log += ("INSTRUMENTATION_STATUS: stack=java.lang.AssertionError: Missing enabled public control Новая пуля. Last candidate label: PRIVATE_SENTINEL\n"
                    "    at org.preferanslab.MigrationSessionTest.click(MigrationSessionTest.java:102)\n"
                    "INSTRUMENTATION_STATUS_CODE: -2\n")
        else:
            log += "INSTRUMENTATION_STATUS_CODE: 0\n"
        return subprocess.CompletedProcess(argv, 0, (log + "INSTRUMENTATION_CODE: -1\n").encode(), b"")

    with patch.object(DeliveredPredecessorMatrix, "single", simulated_deal), \
            patch.object(subprocess, "run", transport), redirect_stdout(StringIO()) as output:
        try:
            matrix.run()
        except Rejected as exc:
            if not failure or str(exc) != "Android migration failed: " + failure.replace("MIG-08-", "MIG-08:"):
                raise
        else:
            if failure:
                raise AssertionError("a failed fixture was accepted")
    return order, output.getvalue()


class DeviceRecoveryTest(unittest.TestCase):
    def test_home_diagnostics_export_only_the_selected_views(self):
        class HomeDevice(FixtureDevice):
            app = APP

            def shell(self, *args, **kwargs):
                return "home-action-failed.xml\nhome-action-failed.png\nunrelated.xml"

            def private_bytes(self, path):
                calls.append(path)
                return b"<hierarchy />" if path.endswith(".xml") else b"\x89PNG\r\n\x1a\n"

        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
            for probe in ("probe-home", "probe-ui", "ui", "focus-116"):
                calls = []
                out = Path(tmp) / probe / ("large-font" if probe == "ui" else "home-control" if probe == "focus-116" else "targeted")
                driver["collect_diagnostics"](HomeDevice(), out)
                expected = set()
                if probe in ("probe-home", "ui", "focus-116"):
                    expected |= {"cache/wp11-diagnostics/home-action-failed." + ext for ext in ("png", "xml")}
                if probe in ("probe-home", "focus-116"):
                    expected |= {"files/ui-proof/00-home-menu." + ext for ext in ("png", "xml")}
                self.assertEqual(set(calls), expected)
                self.assertEqual(set(read_json(out / "capture.json")["files"]),
                                 {"transitions.log"} | {Path(p).name for p in expected})
                self.assertFalse((out / "unrelated.xml").exists())

    def test_export_failure_preserves_window_diagnostics_without_unrelated_snapshots(self):
        class ExportFailure(FixtureDevice):
            def shell(self, *args, **kwargs):
                return "home-action-failed.xml\nsaf-disabled-immediate.png\nunrelated.xml"
            def adb(self, *args, **kwargs):
                return ("I PreferansDiag: saf-export failed phase=dialog\n"
                        "I PreferansDiag: saf-export window focus=false field=true shown=true\n")
            def private_bytes(self, path):
                calls.append(path)
                return b"\x89PNG\r\n\x1a\n"
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
            for probe in ("probe-saf", "probe-revoke", "saf-wp10"):
                calls = []
                out = Path(tmp) / probe / ("picker" if probe == "saf-wp10" else "targeted")
                driver["collect_diagnostics"](ExportFailure(), out)
                self.assertIn("saf-export failed phase=dialog", (out / "transitions.log").read_text())
                self.assertIn("window focus=false field=true", (out / "transitions.log").read_text())
                self.assertEqual(calls, [] if probe == "saf-wp10"
                                 else ["cache/wp11-diagnostics/saf-disabled-immediate.png"])

    def test_every_toolbar_site_has_the_expected_destination(self):
        import re
        path = HERE.parent.parent / "app/src/androidTest/java/org/preferanslab/TableSmokeTest.java"
        source = path.read_text()
        expected = driver["TOOLBAR_TRANSITIONS"]
        found = {}
        methods = re.split(r"@Test\s+public\s+void\s+(\w+)\s*\(", source)
        for method, body in zip(methods[1::2], methods[2::2]):
            sites = re.findall(r'observedToolbar\("([a-z0-9-]+)","[^"]+",ToolbarDestination\.([A-Z_]+)', body)
            if sites:
                self.assertEqual(len(sites), len(dict(sites)), method)
                found[method] = dict(sites)
        self.assertEqual(found, expected)
        self.assertEqual(len(driver["TOOLBAR_SITES"]), 18)
        self.assertEqual(sum(map(len, found.values())), 18)
        self.assertEqual(len(found), 8)
        # No raw toolbar action may bypass the shared observation boundary.
        # The only uses are the old helper declaration and the one call in
        # observedToolbar, which also encloses original destination assertions.
        self.assertEqual(len(re.findall(r"\btapToolbar\(", source)), 2)
        self.assertEqual(set(driver["TOOLBAR_FAILURE_FILES"]),
                         {f"toolbar-{site}-failed.{ext}" for site in driver["TOOLBAR_SITES"] for ext in ("png", "xml")})
        self.assertIn('observedToolbar("panels-hint-preview","Подсказка",ToolbarDestination.HINT,()->text("Закрепить панель анализа"))', source)

    def test_toolbar_pass_requires_real_complete_transition_receipts(self):
        verify = driver["require_toolbar_transitions"]
        prefix = "org.preferanslab.TableSmokeTest#"
        for method, expected in driver["TOOLBAR_TRANSITIONS"].items():
            selection = prefix + method
            observations = [f"toolbar {site} verified expected={destination} elapsedMs=101"
                            for site, destination in expected.items()]
            good = "\n".join(observations) + "\n"
            self.assertEqual(verify(selection, good),
                             {site: {"destination": destination, "elapsed_ms": 101}
                              for site, destination in expected.items()})
            failure = "toolbar " + next(iter(expected)) + " failed phase=verify-destination-content expected=HINT"
            for bad in ("", "\n".join(observations[1:]), good + observations[0] + "\n",
                        good.replace("expected=" + next(iter(expected.values())), "expected=WRONG", 1),
                        good + "toolbar unreviewed verified expected=HINT elapsedMs=1\n",
                        good + failure + "\n"):
                with self.assertRaises(Rejected):
                    verify(selection, bad)
        # A grouped invocation must retain all of its methods' observations.
        selection = ",".join(prefix + method for method in driver["TOOLBAR_TRANSITIONS"])
        expected = driver["expected_toolbar_transitions"](selection)
        self.assertEqual(len(expected), 18)
        log = "\n".join(f"toolbar {site} verified expected={dest} elapsedMs=1" for site,dest in expected.items())
        self.assertEqual(len(verify(selection, log)), 18)
        self.assertEqual(driver["expected_toolbar_transitions"]("org.preferanslab.StageOneSettingsTest#sharedSettingsOnBothTablesAndOrientations"), {})

    def test_toolbar_failure_capture_all_sites_and_missing_channels(self):
        class ToolbarDevice(FixtureDevice):
            app = APP
            def adb(self, *args, **kwargs):
                return ("I PreferansDiag: toolbar " + site + " failed phase=verify-destination-content expected=HINT\n"
                        "I PreferansDiag: toolbar " + site + " failed hintDecor=present pinCheckbox=absent\n")
            def shell(self, *args, **kwargs):
                return "\n".join(filenames + ["unrelated.xml", "toolbar-unreviewed-failed.png"])
            def private_bytes(self, path):
                calls.append(path)
                name = Path(path).name
                if name == invalid:
                    return b"not a capture"
                return b"<hierarchy />" if name.endswith(".xml") else b"\x89PNG\r\n\x1a\n"
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
            for site in sorted(driver["TOOLBAR_SITES"]):
                for stage in ("ui", "focus-116", "focus-117"):
                    for case in ("complete", "missing-png", "invalid-xml", "both-missing"):
                        calls = []
                        png, xml = (f"toolbar-{site}-failed.{ext}" for ext in ("png", "xml"))
                        filenames = [png, xml] if case in ("complete", "invalid-xml") else [xml] if case == "missing-png" else []
                        invalid = xml if case == "invalid-xml" else None
                        out = Path(tmp) / stage / (site + "-" + case)
                        driver["collect_diagnostics"](ToolbarDevice(), out)
                        kept = set(filenames) - {invalid}
                        report = read_json(out / "capture.json")
                        self.assertEqual(set(calls), {"cache/wp11-diagnostics/" + x for x in filenames})
                        self.assertEqual(set(report["files"]), kept | {"transitions.log"})
                        self.assertIn("toolbar " + site + " failed phase=", (out / "transitions.log").read_text())
                        for expected in {png, xml} - kept:
                            self.assertIn(expected + ": expected toolbar failure capture missing or invalid",
                                          report["missing_or_incomplete"])
                        self.assertFalse((out / "unrelated.xml").exists())
                        self.assertFalse((out / "toolbar-unreviewed-failed.png").exists())

    def test_ui_focus_plan_repeats_each_failure_on_clean_fixture_without_retry(self):
        plan = driver["FOCUS_117"]
        self.assertEqual(len(plan), 12)
        self.assertEqual(len({name for name, _ in plan}), 12)
        self.assertEqual(sum(name.startswith("panel-") for name, _ in plan), 5)
        self.assertEqual(len({method for _, method in plan[:8]}), 8)
        self.assertEqual({name: method.split("#")[1] for name, method in plan},
                         report["TOOLBAR_REPORT_PLAN"])
        self.assertEqual(driver["TOOLBAR_TRANSITIONS"], report["TOOLBAR_REPORT_SITES"])
        self.assertEqual(sum(len(driver["expected_toolbar_transitions"](method)) for _, method in plan), 50)
        observed = []
        class MatrixStub:
            def capture_clean_fixture(self):
                observed.append("snapshot")
        matrix = MatrixStub()
        def install(actual):
            self.assertIs(actual, matrix)
            observed.append("fresh-install")
        def invoke(actual, root, name, method):
            self.assertIs(actual, matrix)
            observed.append((name, method))
            if name in ("panel-2", "pickup-hint"):
                raise Rejected("injected non-pass")
        trial = driver["focused_ui_trials"]
        with tempfile.TemporaryDirectory() as tmp, patch.dict(trial.__globals__, {
                "clean_candidate_installation": install, "invoke": invoke}), redirect_stdout(StringIO()):
            with self.assertRaises(Rejected):
                trial(matrix, Path(tmp), {method for _, method in plan})
        self.assertEqual(observed, ["snapshot"] + [item for row in plan for item in ("fresh-install", row)])

    def test_ui_focus_report_fails_closed_for_missing_or_changed_receipts(self):
        focus = report["focused_ui_report"]
        candidate = {"commit": report["SOURCE"], "tree": report["TREE"]}
        pair = {"app": {"sha256": APP}, "instrumentation": {"sha256": TEST},
                "provider_run": "123", "workflow_commit": "a" * 40}
        class RepositoryStub:
            def __init__(self, source): pass
            def candidate(self, source): return candidate
            def checkout(self, source): pass
        with tempfile.TemporaryDirectory() as tmp, patch.dict(focus.__globals__, {
                "Repository": RepositoryStub, "approved_pair": lambda *args: pair}):
            state = Path(tmp)
            evidence = state / "evidence"
            base = evidence / "focus-117/invocations"
            evidence.mkdir()
            stage_result = {"state": "success", "exit_status": 0, "candidate": candidate}
            stage = evidence / "focus-117-process.json"
            write_json(stage, stage_result)
            for name, method in driver["FOCUS_117"]:
                dest = base / name
                dest.mkdir(parents=True)
                receipts = driver["expected_toolbar_transitions"](method)
                raw = "".join(f"toolbar {site} verified expected={target} elapsedMs=12\n" for site,target in receipts.items())
                write_json(dest / "status.json", {"selected": method, "state": "passed",
                    "argv": ["adb", "-e", "class", method], "installed": {"app": APP, "instrumentation": TEST},
                    "exit_status": 0, "completed": [method],
                    "toolbar_transitions": driver["require_toolbar_transitions"](method, raw)})
                cls, test = method.split("#")
                event = f"INSTRUMENTATION_STATUS: class={cls}\nINSTRUMENTATION_STATUS: test={test}\n"
                (dest / "stdout.log").write_text(event + "INSTRUMENTATION_STATUS_CODE: 1\n" + event
                    + "INSTRUMENTATION_STATUS_CODE: 0\nINSTRUMENTATION_CODE: -1\n")
                (dest / "apk-proof.log").write_text("--------- beginning of main\ninstalled-sha256=" + APP + "\n")
                (dest / "toolbar-proof.log").write_text(raw)
                log = state / "diagnostics/focus-117" / name / "transitions.log"
                log.parent.mkdir(parents=True)
                output = "".join("12-21 10:11:12.000 100 200 I PreferansDiag: " + line + "\n" for line in raw.splitlines())
                if name.startswith("panel-"):
                    output += ("analysis-unpin observed unchanged game and restored width\n"
                        + "".join(f"settings-choice observed settings_{key} index=2\n"
                                  for key in ("budget", "speed", "surface"))
                        + "settings-save observed all three applied values and persistence\n")
                log.write_text(output)
            def verify(want, passes, transitions):
                result = focus(state, Path.cwd())
                self.assertEqual(result["targeted_pass"], want, result)
                self.assertEqual(result["verified_invocation_count"], passes)
                self.assertEqual(result["verified_toolbar_transition_count"], transitions)
                self.assertEqual(result["required_invocation_count"], 12)
                self.assertEqual(result["required_toolbar_transition_count"], 50)
                self.assertFalse(result["release_qualified"])
                self.assertFalse(result["review_ready"])
                return result
            verify(True, 12, 50)
            logs = state / "diagnostics/focus-117"
            for filename, alteration, remaining in (
                (base / "panel-1/status.json", lambda _: "{}", 42),
                (base / "pickup-hint/apk-proof.log", lambda text: text.replace(APP, "d" * 64), 49),
                (base / "panel-3/stdout.log", lambda text: text.replace("STATUS_CODE: 0", "STATUS_CODE: -2"), 42),
                (base / "panel-2/toolbar-proof.log", lambda text: text.replace("expected=HINT", "expected=WRONG", 1), 42),
                (base / "panel-2/toolbar-proof.log", lambda text: text + text, 42),
                (base / "panel-2/status.json", lambda text: text.replace('"elapsed_ms":12', '"elapsed_ms":13', 1), 42),
                (logs / "panel-5/transitions.log", lambda text: text.replace("settings_speed index=2", "settings_speed index=1"), 42),
                (logs / "panel-4/transitions.log", lambda text: text.replace("settings-save observed", "settings-save absent"), 42),
                (logs / "review-settings/transitions.log", lambda text: text.replace("review-share verified", "review-share absent"), 48),
                (logs / "header-training/transitions.log", lambda text: text + text, 49)):
                original = filename.read_text()
                changed = alteration(original)
                self.assertNotEqual(changed, original, filename)
                filename.write_text(changed)
                verify(False, 11, remaining)
                filename.write_text(original)
            status = base / "panel-2/status.json"
            old = status.read_bytes()
            status.unlink()
            verify(False, 11, 42)
            status.write_bytes(old)
            (base / "unapproved-retry").mkdir()
            verify(False, 12, 50)
            (base / "unapproved-retry").rmdir()
            write_json(stage, {**stage_result, "state": "process-failed", "exit_status": 1})
            verify(False, 12, 50)
            write_json(stage, stage_result)
            # Failure must be visible even when the test emitted some correct
            # observations, and absent screenshot/XML must be distinguishable.
            log = logs / "panel-3/transitions.log"
            previous = log.read_text()
            log.write_text(previous.splitlines()[0] + "\n"
                           "12-21 10:11:12.000 100 200 I PreferansDiag: toolbar panels-score failed phase=await-destination expected=SCORE exception=AssertionError\n")
            d = log.parent / "toolbar-panels-score-failed.png"
            d.write_bytes(b"fixture")
            failed = verify(False, 11, 42)
            row = next(r for r in failed["invocations"] if r["id"] == "panel-3")
            self.assertEqual(row["observed_toolbar_sites"], ["panels-hint-preview"])
            self.assertEqual(row["toolbar_failures"], [{"site": "panels-score", "phase": "await-destination",
                         "destination": "SCORE", "screenshot_present": True, "hierarchy_present": False}])
            d.unlink()
            log.write_text(previous)
            verify(True, 12, 50)

    def test_no_unscoped_in_app_choice_clicks_remain(self):
        import re
        root = HERE.parent.parent / "app/src/androidTest/java/org/preferanslab"
        texts = {p.stem: p.read_text() for p in root.glob("*.java")}
        self.assertEqual(len(texts), 14)
        for label in ("Сочи", "Закрытые карты · обычная тренировка", "Открытые карты · точный расчёт", "Диагностический отчёт"):
            for name, source in texts.items():
                self.assertIsNone(re.search(r'\.text\("' + label + r'"\)\.click\(', source), name)
        table = texts["TableSmokeTest"]
        self.assertEqual(table.count('tapChoice("Конвенция","Сочи",0)'), 14)
        self.assertEqual(len(re.findall(r'tapChoice\("Учебный стол",', table)), 16)
        self.assertEqual(table.count('tapChoice("Поделиться раздачей",'), 1)
        self.assertEqual(texts["MigrationSessionTest"].count("DeviceChecks.tapChoice("), 2)
        self.assertEqual(texts["StageFourDeviceTest"].count("DeviceChecks.tapChoice("), 1)
        self.assertIn("getSelectedItemPosition()", table)
        self.assertIn("tapChoice(title[0],choice,index)", table.replace(" ", ""))

    def test_one_authorized_push_cannot_be_replayed(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "event.json"
            env = dict(GITHUB_REF="refs/heads/engineering/0.4.6-standard-recovery", GITHUB_RUN_ATTEMPT="1",
                       GITHUB_EVENT_NAME="push", GITHUB_EVENT_PATH=str(path), GITHUB_SHA="a" * 40,
                       GITHUB_RUN_NUMBER="117", GITHUB_ACTOR="user4856vw", GITHUB_TRIGGERING_ACTOR="user4856vw")
            event = dict(before="0be30f03061373ec15c89b804e4818314d5ab607", after=env["GITHUB_SHA"],
                         created=False, forced=False, deleted=False)
            write_json(path, event)
            permitted = driver["permitted_event"]
            self.assertTrue(permitted(env))
            self.assertFalse(permitted(dict(env, GITHUB_EVENT_NAME="workflow_dispatch", GITHUB_RUN_NUMBER="117")))
            for k, v in dict(GITHUB_RUN_NUMBER="118", GITHUB_RUN_ATTEMPT="2", GITHUB_REF="refs/heads/main",
                             GITHUB_EVENT_NAME="pull_request", GITHUB_ACTOR="another", GITHUB_TRIGGERING_ACTOR="another",
                             GITHUB_SHA="b" * 40).items():
                self.assertFalse(permitted({**env, k: v}))
            for k, v in dict(before="c" * 40, after="d" * 40, forced=True, created=True, deleted=True).items():
                write_json(path, {**event, k: v})
                self.assertFalse(permitted(env))

            event["head_commit"] = {"message": "Confirm Android 110 on its unchanged source tree"}
            write_json(path, event)
            self.assertFalse(permitted(dict(env, GITHUB_RUN_NUMBER="118")))
            self.assertFalse(permitted(dict(env, GITHUB_RUN_NUMBER="117", GITHUB_RUN_ATTEMPT="2")))

    def test_picker_diagnostics_are_scoped_to_the_failed_picker(self):
        class Picker(FixtureDevice):
            app = APP
            def shell(self, *args, **kwargs):
                return "saf-root-navigation-failed.xml\nsaf-disabled-2s.png\nunrelated.xml"
            def private_bytes(self, path):
                calls.append(path)
                return b"<hierarchy />"
        with tempfile.TemporaryDirectory() as tmp:
            for name in ("picker", "localizedStatisticsRemainReachableAfterRotation"):
                calls = []
                driver["collect_diagnostics"](Picker(), Path(tmp) / "saf-wp10" / name)
                self.assertEqual(calls, ["cache/wp11-diagnostics/saf-root-navigation-failed.xml"] if name == "picker" else [])

    def test_focused_report_requires_every_receipt_case_and_stage(self):
        expected = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        mig, device, saf = report["method_inventory"](expected)
        prod = {"commit": "1" * 40, "tree": "2" * 40}
        rows = [{"id": name, "state": "passed" if data[4] == "MIG-07" else "missing"}
                for name, data in mig.items()]
        for name, (_, outcome, _) in device.items():
            target = name.startswith("saf-wp10/invocations/close-") or name.startswith("saf-wp10/invocations/reset-")
            rows.append({"id": name, "state": outcome if target else "missing"})
        rows.extend({"id": name, "state": "missing"} for name in saf)
        full = {"product": prod, "artifact_pair": {"app": {"sha256": APP}, "instrumentation": {"sha256": TEST},
                                                   "provider_run": "112", "workflow_commit": "a" * 40},
                "review_ready": False, "unexpected_invocation_count": 0, "invocations": rows}
        with tempfile.TemporaryDirectory() as tmp:
            state = Path(tmp)
            evidence = state / "evidence"
            (evidence / "migration/retained-data").mkdir(parents=True)
            proof = evidence / "migration/targeted-case.json"
            write_json(proof, {"instrumentation_sha256": TEST, "settlement": {"deals": 1}})
            write_json(evidence / "migration/retained-data/07-MIG-07.json", {})
            for name in ("fixture-setup", "migration-07", "retirement-only"):
                write_json(evidence / (name + "-process.json"), {"candidate": prod, "state": "success", "exit_status": 0})
            focus = report["focused_report"]
            with patch.dict(focus.__globals__, safe_report=lambda *a: full, verify_case=lambda *a, **k: None,
                            verify_retention=lambda *a, **k: None):
                result = focus(state, Path.cwd())
                self.assertEqual(result["verified_invocation_count"], 21)
                self.assertTrue(result["targeted_pass"])
                self.assertFalse(result["release_qualified"])
                for row in rows:
                    if row["state"] == "missing":
                        continue
                    previous = row["state"]
                    for bad in ("missing", "failed_verification"):
                        row["state"] = bad
                        self.assertFalse(focus(state, Path.cwd())["targeted_pass"])
                    row["state"] = previous
                for name in ("fixture-setup", "migration-07", "retirement-only"):
                    path = evidence / (name + "-process.json")
                    original = read_json(path)
                    write_json(path, {**original, "state": "process-failed", "exit_status": 1})
                    self.assertFalse(focus(state, Path.cwd())["targeted_pass"])
                    write_json(path, original)
                proof.unlink()
                self.assertFalse(focus(state, Path.cwd())["targeted_pass"])
                unrelated = next(row for row in rows if row["state"] == "missing")
                unrelated["state"] = "passed"
                with self.assertRaises(Rejected):
                    focus(state, Path.cwd())

    def test_retirement_actual_invocation_and_two_fresh_recoveries(self):
        # Execute invoke (including its finally block), retention sequence and
        # evidence verifier. Only the device / transport are simulated.
        run = driver["retirement_case"]
        expected = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        groups = report["method_inventory"](expected)[1]
        for action in ("close", "reset"):
            for boundary in ("before", "after"):
                for invalid in (None, "writer-alive", "no-start", "uncommitted", "wrong-action", "reported-pass"):
                    with self.subTest(action=action, boundary=boundary, invalid=invalid), \
                            tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
                        root = Path(tmp) / "saf-wp10"
                        observations = []
                        session = b"session bytes"
                        index = b"index bytes"
                        config = {"fixture": "wp11-disposable", "retirement_action": action, "retirement_stage": boundary}
                        marker = {"publicBoundary": True, "committedBoundary": invalid != "uncommitted",
                                  "action": "other" if invalid == "wrong-action" else action, "stage": boundary,
                                  "sessionFileSha256": driver["sha"](session), "indexFileSha256": driver["sha"](index)}

                        class RetirementDevice(FixtureDevice):
                            app = APP
                            def package(self, identity):
                                self_identity = identity["sha256"]
                                if self_identity != APP:
                                    raise AssertionError("wrong app identity")
                            def shell(self, *args, **kwargs):
                                if args[0].startswith("pidof "):
                                    return "123" if invalid == "writer-alive" else ""
                                return super().shell(*args, **kwargs)
                            def stop(self):
                                pass
                            def private_bytes(self, path):
                                if path == driver["SESSION"]:
                                    return session
                                if path == driver["STATS"]:
                                    return index
                                import json
                                return json.dumps(observations[-1]).encode()

                        matrix = type("Matrix", (), {"device": RetirementDevice(), "new": {"sha256": APP},
                                                     "instrument_hash": TEST})()
                        def transport(argv, stdout, stderr, **kwargs):
                            selection = argv[argv.index("class") + 1]
                            cls, method = selection.split("#")
                            interrupt = method == "terminateAtRetirementCommitBoundary"
                            obs = dict(marker, pid=123 if interrupt else 200 + len(observations))
                            observations.append(obs)
                            start = f"INSTRUMENTATION_STATUS: class={cls}\nINSTRUMENTATION_STATUS: test={method}\n"
                            raw = "" if interrupt and invalid == "no-start" else start + "INSTRUMENTATION_STATUS_CODE: 1\n"
                            if not interrupt or invalid == "reported-pass":
                                raw += start + "INSTRUMENTATION_STATUS_CODE: 0\nINSTRUMENTATION_CODE: -1\n"
                            stdout.write(raw.encode())
                            return subprocess.CompletedProcess(argv, 0)

                        with patch.object(subprocess, "run", transport):
                            if invalid is None:
                                run(matrix, root, action, boundary)
                            else:
                                with self.assertRaises(Rejected):
                                    run(matrix, root, action, boundary)
                        self.assertEqual(len(observations), 4 if invalid is None else 2)
                        stem = action + "-" + boundary
                        for suffix in ("prepare", "interrupt", "restore-1", "restore-2"):
                            directory = "saf-wp10/invocations/" + stem + "-" + suffix
                            path = Path(tmp) / directory / "status.json"
                            if invalid and suffix.startswith("restore"):
                                self.assertFalse(path.exists())
                                continue
                            record = read_json(path)
                            self.assertIsInstance(record["duration_seconds"], float)
                            self.assertGreaterEqual(record["duration_seconds"], 0)
                            methods, outcome, settings = groups[directory]
                            self.assertEqual(settings, config)
                            if invalid and suffix == "interrupt":
                                self.assertEqual(record["state"], "failed")
                                with self.assertRaises(Rejected):
                                    report["redact_device"](Path(tmp), directory, methods, outcome, settings, APP, TEST)
                            else:
                                self.assertEqual(record["state"], outcome)
                                self.assertEqual(report["redact_device"](Path(tmp), directory, methods, outcome, settings, APP, TEST)["state"], outcome)

    def test_interruption_needs_live_hold_and_confirmed_writer(self):
        product = {"commit": "1" * 40, "tree": "2" * 40}
        name = "interruptAppAtPublicationBoundary"
        method = "org.preferanslab.StageOneSafControlledTest#" + name
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "saf").mkdir()
            write_json(root / "saf/plan.json", {"source_commit": product["commit"], "source_tree": product["tree"],
                       "candidate_apk_sha256": APP, "instrumentation_apk_sha256": TEST})
            write_json(root / f"saf/{name}.json", {"command": ["class", method], "terminated_pid": 123,
                       "result": "expected_process_termination"})
            raw = ("INSTRUMENTATION_STATUS: wp1_saf_interruption=staged-and-held\n"
                   "INSTRUMENTATION_STATUS: wp1_saf_pid=123\n"
                   "INSTRUMENTATION_STATUS: wp1_saf_hold=live-after-read\n")
            def verify(text):
                (root / f"saf/{name}.out").write_text(text)
                return report["redact_saf"](root, "saf/" + name, method, product, APP, TEST)
            self.assertEqual(verify(raw)["state"], "expected_process_termination")
            for bad in (raw.split("INSTRUMENTATION_STATUS: wp1_saf_hold")[0], raw.replace("123", "124"),
                        raw.replace("live-after-read", "expired"), raw + raw, raw + "OK (1 test)\n"):
                with self.assertRaises(Rejected):
                    verify(bad)

    def test_failed_settings_stays_failed_and_does_not_hide_training_or_font_checks(self):
        expected = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        names = ("DeviceResourceTest", "TableSmokeTest", "EngineDiagnosticsTest", "MascotTest",
                 "StageOneSettingsTest", "StageTwoTrainingTest")
        groups = report["method_inventory"](expected)[1]
        run = driver["ui_checks"]
        calls = []
        def observe(matrix, root, name, selection, extra=None):
            calls.append(name)
            tests, _, args = groups["ui/invocations/" + name]
            self.assertEqual(selection, ",".join(tests))
            self.assertEqual(extra or {}, args)
            if name == "StageOneSettingsTest":
                raise Rejected("settings")
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()), patch.dict(
                run.__globals__, invoke=observe, clean_candidate_installation=lambda m: calls.append("clean")):
            with self.assertRaises(ExceptionGroup) as failure:
                run(type("Matrix", (), {"device": FixtureDevice()})(), Path(tmp), expected, names)
        self.assertEqual([str(e) for e in failure.exception.exceptions], ["settings"])
        table = sorted("TableSmokeTest--" + t.split("#")[1] for t in expected if ".TableSmokeTest#" in t)
        self.assertEqual(len(table), 24)
        self.assertEqual(calls, ["clean", names[0], *table, *names[2:5], "clean", names[5], "large-font"])

    def test_saf_failure_cannot_mask_independent_checks_or_resume_a_failed_sequence(self):
        expected = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        run = driver["storage_checks"]
        groups = report["method_inventory"](expected)[1]
        matrix = type("Matrix", (), {"device": FixtureDevice(), "new": {"sha256": APP}, "instrument_hash": TEST})()
        matrix.device.app = APP
        matrix.device.stop = lambda: None
        def saf(args):
            events.append("saf")
            if "staging" in faults:
                raise ValueError("staging")
        def observe(matrix, root, name, selection, extra=None, observation=False, fault=False):
            events.append(name)
            methods, result, args = groups["saf-wp10/invocations/" + name]
            self.assertEqual((selection, extra, fault, observation),
                             (methods[0], args, result == "expected_process_termination", True))
            if name in faults:
                raise Rejected(name)
            digest = driver["sha"](matrix.device.private_bytes("synthetic"))
            return {"pid": len(events), "sessionFileSha256": digest, "indexFileSha256": digest}
        for faults in ([], ["staging"], ["staging", "localizedStatisticsRemainReachableAfterRotation", "close-before-interrupt"]):
            events = []
            with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()), patch.dict(
                    run.__globals__, invoke=observe, run_saf=saf, collect_diagnostics=lambda *a: events.append("capture"),
                    clean_candidate_installation=lambda m: events.append("clean"),
                    restore_two_deals=lambda m: events.append("restore")):
                args = (matrix, Path(tmp), expected, "emulator-5554")
                if faults:
                    with self.assertRaises(ExceptionGroup) as failure:
                        run(*args)
                    self.assertEqual([str(e) for e in failure.exception.exceptions], faults)
                else:
                    run(*args)
            self.assertEqual(events[:2], ["clean", "saf"])
            self.assertEqual(events.count("capture"), int("staging" in faults))
            self.assertEqual(events.count("restore"), 6 if "localizedStatisticsRemainReachableAfterRotation" in faults else 5)
            self.assertEqual(events[events.index("localizedStatisticsRemainReachableAfterRotation") - 1], "restore")
            broken = "close-before-interrupt" in faults
            self.assertEqual(events[events.index("close-before-interrupt") + 1], "restore" if broken else "close-before-restore-1")
            observed = [n for n in events if n not in ("clean", "saf", "capture", "restore")]
            required = [n.split("/")[-1] for n in groups if n.startswith("saf-wp10/")]
            self.assertEqual(observed, [n for n in required if not (broken and n.startswith("close-before-restore-"))])

    def test_probes_are_additional_and_cannot_replace_broad_checks(self):
        inventory = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        migration, device, saf = report["method_inventory"](inventory)
        probes = {name.split("/")[0]: methods[0] for name, (methods, _, _) in device.items()
                  if name.endswith("/invocations/targeted")}
        self.assertEqual(probes, driver["PROBES"])
        self.assertEqual(set(probes), {s for s in report["STAGES"] if s.startswith("probe-")})
        self.assertEqual(len(migration) + len(device) + len(saf), 141)
        home, revoke = probes["probe-home"], probes["probe-revoke"]
        self.assertIn(home, device["ui/invocations/TableSmokeTest--homeMenuTextFits"][0])
        self.assertIn(home, device["ui/invocations/large-font"][0])
        self.assertIn(revoke, saf.values())
        self.assertTrue(set(probes.values()) <= inventory)

    def test_table_timeout_stays_fatal_and_only_resets_the_next_process(self):
        expected = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        run = driver["ui_checks"]
        calls, resets = [], []
        def observe(matrix, root, name, selection, extra=None):
            calls.append(name)
            if name.startswith("TableSmokeTest--"):
                self.assertEqual(selection, "org.preferanslab." + name.replace("--", "#"))
                if name.endswith("--actualCardSuitColours"):
                    raise subprocess.TimeoutExpired("adb", 600)
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()), patch.dict(
                run.__globals__, invoke=observe, clean_candidate_installation=lambda m: resets.append(len(calls))):
            with self.assertRaises(ExceptionGroup) as failure:
                run(type("Matrix", (), {"device": FixtureDevice()})(), Path(tmp), expected, ("TableSmokeTest",))
        self.assertEqual(len(failure.exception.exceptions), 1)
        self.assertIsInstance(failure.exception.exceptions[0], subprocess.TimeoutExpired)
        self.assertEqual(resets, [0, 1])
        self.assertEqual(len(calls), 25)
        self.assertEqual(len(set(calls)), 25)
        self.assertEqual(calls[-1], "large-font")

    def test_stability_probes_are_additional_and_cannot_erase_failure(self):
        run = driver["stability_checks"]
        expected = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        migration, device, saf = report["method_inventory"](expected)
        rows = [{"id": name, "state": "passed"} for name in (*migration, *device, *saf)]
        self.assertEqual(report["baseline_count"](rows), 113)
        next(r for r in rows if "TableSmokeTest--" in r["id"])["state"] = "missing"
        self.assertEqual(report["baseline_count"](rows), 112)
        self.assertEqual(len([r for r in rows if r["id"].startswith("stability/")]), 5)
        for error in (None, "stats", "setup", "auto"):
            calls = []
            class Sample:
                device = FixtureDevice()
                observations = retention_count = 0
                def before(self, case):
                    calls.append(case)
                    self.observations += 1
                    if error == "setup" and self.observations == 1:
                        raise Rejected("setup")
                    self.retention_count += 1
            def observe(matrix, root, name, selection, extra=None, observation=False):
                methods, _, args = device["stability/invocations/" + name]
                self.assertEqual(([selection], extra or {}, observation), (methods, args, name != "competitiveAutoDogfood-2"))
                if name == "competitiveAutoDogfood-2":
                    calls.append("auto")
                    if error == "auto":
                        raise Rejected("auto")
                    return
                calls.append("stats")
                if error == "stats" and name.endswith("-1"):
                    raise Rejected("stats")
            with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()), patch.dict(
                    run.__globals__, invoke=observe, restore_two_deals=lambda m: calls.append("snapshot"),
                    clean_candidate_installation=lambda m: calls.append("clean")):
                if error:
                    with self.assertRaises(ExceptionGroup) as group:
                        run(Sample(), Path(tmp))
                    self.assertEqual([str(e) for e in group.exception.exceptions], [error])
                else:
                    run(Sample(), Path(tmp))
                self.assertEqual(calls, ["MIG-08", "snapshot", "stats"] * 2 + ["clean", "auto"])

    def test_large_font_requires_the_four_live_readings(self):
        class FontDevice(FixtureDevice):
            app = APP
            stale = False
            def package(self, identity):
                pass
            def exists(self, path):
                return self.stale
            def adb(self, *args, **kwargs):
                if args and args[0] == "logcat" and "PreferansDiag:I" in args:
                    return "\n".join(f"toolbar {site} verified expected={dest} elapsedMs=1"
                                     for site,dest in driver["expected_toolbar_transitions"](",".join(methods)).items())
                return super().adb(*args, **kwargs)
            def private_bytes(self, path):
                if path != "cache/wp11-font-scale.txt":
                    raise AssertionError(path)
                return ("\n".join(readings) + "\n").encode("ascii")

        inventory = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        key = "ui/invocations/large-font"
        methods, outcome, settings = report["method_inventory"](inventory)[1][key]
        self.assertEqual(settings, {"font_scale": "1.3"})
        good = ["homeMenuTextFits=1.3", "tableHeaderLiveBothModes.game=1.3",
                "completedReviewReadOnlyAndUnplayedPolicy=1.3", "tableHeaderLiveBothModes.practice=1.3"]
        def transport(argv, **kwargs):
            self.assertIn("font_scale", argv)
            self.assertEqual(argv[argv.index("font_scale") + 1], "1.3")
            for method in methods:
                cls, name = method.split("#")
                for code in (1, 0):
                    kwargs["stdout"].write((f"INSTRUMENTATION_STATUS: class={cls}\n"
                        f"INSTRUMENTATION_STATUS: test={name}\nINSTRUMENTATION_STATUS_CODE: {code}\n").encode())
            kwargs["stdout"].write(b"INSTRUMENTATION_CODE: -1\n")
            return subprocess.CompletedProcess(argv, 0)

        bad = [[], good[:-1], good + good[:1], good[1:] + good[1:2],
               good[:-1] + ["tableHeaderLiveBothModes.practice=1.0"]]
        for readings in [good, None, *bad]:
            with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()), patch.object(subprocess, "run", transport):
                root = Path(tmp) / "evidence"
                matrix = type("FakeMatrix", (), {"device": FontDevice(), "new": {"sha256": APP},
                                                   "instrument_hash": TEST})()
                def invoke():
                    driver["invoke"](matrix, root / "ui", "large-font", ",".join(methods), extra=settings)
                def verify():
                    return report["redact_device"](root, key, methods, outcome, settings, APP, TEST)
                if readings is None:
                    matrix.device.stale = True
                    with self.assertRaisesRegex(Rejected, "stale font measurements"):
                        invoke()
                    continue
                if readings != good:
                    with self.assertRaises(Rejected):
                        invoke()
                    self.assertEqual(read_json(root / key / "status.json")["state"], "failed")
                    continue
                invoke()
                self.assertEqual(len(verify()["font_scales"]), 4)
                path = root / key / "font-scale.json"
                path.unlink()
                with self.assertRaises(Rejected):
                    verify()
                for invalid in bad:
                    write_json(path, invalid)
                    with self.assertRaises(Rejected):
                        verify()
                write_json(path, good)
                status = read_json(root / key / "status.json")
                index = status["argv"].index("font_scale")
                status["argv"][index+1] = "1.0"
                write_json(root / key / "status.json", status)
                with self.assertRaises(Rejected):
                    verify()

    def test_statistics_requires_both_locales_and_the_observed_scale(self):
        inventory = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        key = "saf-wp10/invocations/localizedStatisticsRemainReachableAfterRotation"
        methods, outcome, settings = report["method_inventory"](inventory)[1][key]
        cls, case = methods[0].split("#")
        header = f"INSTRUMENTATION_STATUS: class={cls}\nINSTRUMENTATION_STATUS: test={case}\n"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / key
            path.mkdir(parents=True)
            argv = ["-e", "class", methods[0]]
            for k, v in settings.items():
                argv.extend(["-e", k, v])
            write_json(path / "status.json", {"argv": argv, "selected": methods[0], "completed": methods,
                       "state": "passed", "exit_status": 0, "installed": {"app": APP, "instrumentation": TEST}})
            (path / "stdout.log").write_text(header + "INSTRUMENTATION_STATUS_CODE: 1\n" + header +
                                              "INSTRUMENTATION_STATUS_CODE: 0\nINSTRUMENTATION_CODE: -1\n")
            def verify():
                return report["redact_device"](root, key, methods, outcome, settings, APP, TEST)
            with self.assertRaises(Rejected):
                verify()
            good = {"locales": ["ru", "en"], "publicBoundary": True,
                    "fontScale": 1.600000023841858, "statisticsJsonSha256": "c" * 64}
            write_json(path / "observation.json", good)
            self.assertEqual(verify()["locales"], ["ru", "en"])
            for change in ({"locales": ["ru"]}, {"publicBoundary": False}, {"fontScale": 1.0},
                           {"statisticsJsonSha256": "missing"}):
                write_json(path / "observation.json", {**good, **change})
                with self.assertRaises(Rejected):
                    verify()

    def test_group_failures_remain_visible_after_the_excerpt_limit(self):
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()) as output:
            path = Path(tmp) / "stdout.log"
            def status(name, code):
                return ("INSTRUMENTATION_STATUS: class=org.preferanslab.TableSmokeTest\n"
                        f"INSTRUMENTATION_STATUS: test={name}\nINSTRUMENTATION_STATUS_CODE: {code}\n")
            path.write_text(status("homeMenuTextFits", -2) + status("passed", 0) * 50
                            + status("tableHeaderLiveBothModes", -1))
            driver["print_stack_excerpt"](path)
            self.assertIn("TableSmokeTest#homeMenuTextFits", output.getvalue())
            self.assertIn("TableSmokeTest#tableHeaderLiveBothModes", output.getvalue())
            self.assertNotIn("TableSmokeTest#passed", output.getvalue())


class MigrationRecoveryTest(unittest.TestCase):
    def test_interrupted_and_complete_matrices(self):
        inventory = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        rows = report["method_inventory"](inventory)[0]
        planned = {name: row for name, row in rows.items() if name.startswith("migration/")}
        self.assertEqual(len(planned), 70)
        for failure in (None, "MIG-01", "MIG-08-missing-field"):
            with self.subTest(failure=failure), tempfile.TemporaryDirectory() as tmp:
                state = Path(tmp)
                root = state / "evidence"
                order, log = replay(state, failure)
                self.assertNotIn("PRIVATE_SENTINEL", log)
                present = {p.relative_to(root).with_suffix("").as_posix()
                           for p in (root / "migration/instrumentation").glob("*.json")
                           if not p.name.endswith(".verified.json")}
                missing = {name for name, row in planned.items() if row[4] == failure and row[5] > 1}
                self.assertEqual(present, set(planned) - missing)
                self.assertEqual(len(order), len(present))
                for name in sorted(present):
                    row = planned[name]
                    verified = lambda: report["redact_migration"](root, name, row, APP, TEST)
                    if row[4] == failure:
                        with self.assertRaises(Rejected):
                            verified()
                        detail = read_json(state / "diagnostics" / name.replace("instrumentation/", "") / "failure.json")
                        self.assertEqual(detail["exceptions"], ["java.lang.AssertionError"])
                        self.assertEqual(detail["assertion"], "Missing enabled public control")
                        self.assertEqual(detail["control"], "Новая пуля")
                        self.assertIn("MigrationSessionTest.java:102", detail["frames"][0])
                        self.assertEqual(detail["status"], [1, -2])
                        self.assertNotIn("PRIVATE_SENTINEL", str(detail))
                    else:
                        self.assertEqual(verified()["state"], "passed")
                # A plausible repeated method from a different variant must fail.
                name, row = next((n, r) for n, r in planned.items()
                                 if r[4] == "MIG-08-invalid-type" and r[5] == 3)
                path = root / (name + ".verified.json")
                write_json(path, {**read_json(path), "scenario": "MIG-08-malformed"})
                with self.assertRaises(Rejected):
                    report["redact_migration"](root, name, row, APP, TEST)


if __name__ == "__main__":
    unittest.main()
