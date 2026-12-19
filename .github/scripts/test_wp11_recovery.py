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
            for probe in ("probe-home", "probe-ui"):
                calls = []
                out = Path(tmp) / probe / "targeted"
                driver["collect_diagnostics"](HomeDevice(), out)
                expected = set()
                if probe == "probe-home":
                    expected |= {"cache/wp11-diagnostics/home-action-failed." + ext for ext in ("png", "xml")}
                    expected |= {"files/ui-proof/00-home-menu." + ext for ext in ("png", "xml")}
                self.assertEqual(set(calls), expected)
                self.assertEqual(set(read_json(out / "capture.json")["files"]),
                                 {"transitions.log"} | {Path(p).name for p in expected})
                self.assertFalse((out / "unrelated.xml").exists())

    def test_probes_are_additional_and_cannot_replace_broad_checks(self):
        inventory = set(read_json(Path(report["INVENTORY"]))["compiled_and_discovered"])
        migration, device, saf = report["method_inventory"](inventory)
        probes = {name.split("/")[0]: methods[0] for name, (methods, _, _) in device.items()
                  if name.endswith("/invocations/targeted")}
        self.assertEqual(probes, driver["PROBES"])
        self.assertEqual(set(probes), {s for s in report["STAGES"] if s.startswith("probe-")})
        self.assertEqual(len(migration) + len(device) + len(saf), 113)
        home, revoke = probes["probe-home"], probes["probe-revoke"]
        self.assertIn(home, device["ui/invocations/TableSmokeTest"][0])
        self.assertIn(home, device["ui/invocations/large-font"][0])
        self.assertIn(revoke, saf.values())
        self.assertTrue(set(probes.values()) <= inventory)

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
