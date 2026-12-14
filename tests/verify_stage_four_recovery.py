#!/usr/bin/env python3
"""Exercise the actual batch journal boundaries in fresh host JVMs."""

import argparse
import importlib.util
import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
READY_DRIVER = ROOT / "docs/releases/0.4.6/stage-iii/qualification/check-crash-recovery.py"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("classes", "deps", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    spec = importlib.util.spec_from_file_location("crash_recovery", READY_DRIVER)
    runner = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(runner)
    runner.WRITER_MODES = ("batch-before-deal", "batch-record-temporary", "batch-record-published")
    runner.MODES = (*runner.WRITER_MODES, "recover", "recover")
    classes = args.classes.resolve()
    deps = args.deps.resolve()
    jars = ":".join(str(path) for path in sorted(deps.glob("host-deps/*.jar")) + sorted(deps.glob("downloads/*.jar")))
    fixture_classes = output / "fixture-classes"
    fixture_classes.mkdir()
    tests = ROOT / "tests/host-verification"
    compile_command = ["java", "com.sun.tools.javac.Main", "-encoding", "UTF-8", "-cp", f"{classes}:{jars}",
                       "-d", str(fixture_classes), str(tests / "StageFourExperimentVerification.java"),
                       str(tests / "StageFourCrashVerification.java")]
    compiled = runner.run_stage(output, "compile", "fixture-compile", compile_command, exit_timeout=30)
    if not compiled["passed"]:
        return 1
    command = ["java", "--add-opens=java.base/java.io=ALL-UNNAMED", f"-Djava.library.path={classes.parent}",
               "-Drobolectric.offline=true", f"-Drobolectric.dependency.dir={deps}/host-sdk",
               "-cp", f"{fixture_classes}:{classes}:{jars}", "org.preferanslab.HostTestRunner",
               "org.preferanslab.StageFourCrashVerification"]
    result = runner.run_attempt(output / "five-stage-sequence", command)
    print(json.dumps(result, indent=2))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
