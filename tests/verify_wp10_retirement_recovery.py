#!/usr/bin/env python3
"""Kill host writers at the two pool-retirement commit boundaries."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DRIVER = ROOT / "docs/releases/0.4.6/stage-iii/qualification/check-crash-recovery.py"


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def attempt(driver, out, command, action):
    fixture = out / "fixture"
    fixture.mkdir(parents=True)
    marker = fixture / "ready"
    stages = []
    for number, stage in enumerate(("before", "after", "recover", "recover")):
        label = f"{number}-{stage}"
        marker.unlink(missing_ok=True)
        scratch = Path(tempfile.mkdtemp(prefix="jvm-", dir=out))
        env = dict(os.environ, WP10_RETIREMENT_FIXTURE=str(fixture),
                   WP10_RETIREMENT_ACTION=action, WP10_RETIREMENT_STAGE=stage)
        is_writer = stage != "recover"
        row = driver.run_stage(out, label, stage, [command[0], f"-Djava.io.tmpdir={scratch}", *command[1:]], env=env,
                               marker=marker if is_writer else None, wanted=stage.encode("ascii") if is_writer else None)
        reaped = row["pid"] is None or row["cleanup_exit_status"] is not None
        if reaped:
            shutil.rmtree(scratch)
        if row["passed"] and is_writer:
            inputs = {path.name: sha(path) for path in sorted((fixture / stage).glob("*.xml"))}
            if set(inputs) != {"competitive_session.xml", "competitive_rounds_v1.xml"}:
                row.update(passed=False, failure_reason="missing_committed_preference_file")
            row["preference_sha256"] = inputs
        elif row["passed"]:
            result = fixture / "recovery-result.json"
            if result.is_file():
                kept = out / f"{label}-result.json"
                result.replace(kept)
                row["recovery_sha256"] = sha(kept)
            else:
                row.update(passed=False, failure_reason="missing_recovery_result")
        stages.append(row)
        driver.save_json(out / f"{label}.json", row)
        print(json.dumps({"action":action,"stage":stage,"pid":row["pid"],"exit_status":row["exit_status"],
                          "failure_reason":row["failure_reason"]}),flush=True)
        if not row["passed"] or not reaped:
            break
    digests = [row.get("recovery_sha256") for row in stages if row["mode"] == "recover"]
    passed = (len(stages) == 4 and all(row["passed"] for row in stages) and
              len(digests) == 2 and digests[0] is not None and digests[0] == digests[1])
    result = {"action":action,"passed":passed,"stages":stages,"recovery_sha256":digests}
    driver.save_json(out / "result.json", result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("classes", "deps", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    out, classes, deps = args.output.resolve(), args.classes.resolve(), args.deps.resolve()
    out.mkdir(parents=True, exist_ok=False)
    spec = importlib.util.spec_from_file_location("crash_recovery", DRIVER)
    driver = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(driver)
    jars = ":".join(str(path) for path in sorted(deps.glob("host-deps/*.jar")) + sorted(deps.glob("downloads/*.jar")))
    fixture_classes = out / "fixture-classes"
    fixture_classes.mkdir()
    tests = ROOT / "tests/host-verification"
    compile_command = ["java", "com.sun.tools.javac.Main", "-encoding", "UTF-8", "-cp", f"{classes}:{jars}",
                       "-d", str(fixture_classes), str(tests / "StageTenRetirementVerification.java"),
                       str(tests / "StageTenRetirementCrashVerification.java")]
    if not driver.run_stage(out,"compile","fixture-compile",compile_command,exit_timeout=30)["passed"]:
        return 1
    command = ["java", "--add-opens=java.base/java.io=ALL-UNNAMED", f"-Djava.library.path={classes.parent}",
               "-Drobolectric.offline=true", f"-Drobolectric.dependency.dir={deps}/host-sdk",
               "-cp", f"{fixture_classes}:{classes}:{jars}", "org.preferanslab.HostTestRunner",
               "org.preferanslab.StageTenRetirementCrashVerification"]
    results = [attempt(driver,out/action,command,action) for action in ("close","reset")]
    driver.save_json(out/"results.json",results)
    return 0 if all(case["passed"] for case in results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
