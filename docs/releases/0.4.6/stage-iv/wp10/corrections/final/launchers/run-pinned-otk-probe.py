from datetime import datetime, timezone
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time

base = Path(sys.argv[1])
out = Path(sys.argv[2]) / "reviewer-probe"
work = base / "host-build"
deps = Path(os.environ["HOST_VERIFICATION_DEPS_DIR"])
probe = base / "probe-source/OtkStageThreeProbe.java"
classes = base / "probe-classes"
qualified = "org.preferanslab.OtkStageThreeProbe"
out.mkdir()
classes.mkdir()

def run(label, argv, max_seconds):
    started = time.monotonic_ns()
    at = datetime.now(timezone.utc).isoformat()
    streams = [out / f"{label}.{mode}.log" for mode in ("stdout", "stderr")]
    record = {"argv": list(map(str, argv)), "started_utc": at, "timeout_seconds": max_seconds,
              "stdout": streams[0].name, "stderr": streams[1].name,
              "process_id": None, "timed_out": False, "exit_status": None}
    with streams[0].open("wb") as stdout, streams[1].open("wb") as stderr:
        try:
            child = subprocess.Popen(record["argv"], stdout=stdout, stderr=stderr, start_new_session=True)
            record["process_id"] = child.pid
            try:
                record["exit_status"] = child.wait(timeout=max_seconds)
            except subprocess.TimeoutExpired:
                record["timed_out"] = True
                os.killpg(child.pid, signal.SIGKILL)
                record["exit_status"] = child.wait(timeout=10)
        except OSError as err:
            stderr.write((str(err) + "\n").encode())
    record["elapsed_ns"] = time.monotonic_ns() - started
    record["log_sha256"] = {p.name: sha256(p.read_bytes()).hexdigest() for p in streams}
    (out / f"{label}.json").write_text(json.dumps(record, indent=2) + "\n")
    return record

normal = os.pathsep.join(map(str, (
    work / "classes", deps / "host-deps/*", deps / "downloads/android.jar",
    deps / "downloads/junit-4.13.2.jar", deps / "downloads/hamcrest-core-1.3.jar",
    deps / "downloads/core-1.13.1.jar", deps / "downloads/kotlin-stdlib.jar",
)))
compiler = os.pathsep.join(map(str, (
    work / "classes", *sorted((deps / "host-deps").glob("*.jar")),
    deps / "downloads/android.jar", deps / "downloads/junit-4.13.2.jar",
    deps / "downloads/hamcrest-core-1.3.jar", deps / "downloads/core-1.13.1.jar",
    deps / "downloads/kotlin-stdlib.jar",
)))
compiled = run("compile", ["java", "com.sun.tools.javac.Main", "-encoding", "UTF-8", "-cp",
                          compiler, "-d", classes, probe], 90)
summary = {"request_id": "OTK-SIII-PROBE-001", "independent_execution": False,
           "probe_sha256": sha256(probe.read_bytes()).hexdigest(),
           "compile": compiled, "cases": {}}
assert summary["probe_sha256"] == "90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66"
if compiled["exit_status"] != 0:
    (out / "results.json").write_text(json.dumps(summary, indent=2) + "\n")
    raise SystemExit(1)

runner = ["java", "--add-opens=java.base/java.io=ALL-UNNAMED", f"-Djava.library.path={work}",
          "-Drobolectric.offline=true", f"-Drobolectric.dependency.dir={deps / 'host-sdk'}",
          "-cp", str(classes) + os.pathsep + normal, "org.preferanslab.HostTestRunner"]
expected_ids = {
    "main": [qualified + "#" + method for method in (
        "rejectsForeignRunCapsuleEvenWithValidDigest",
        "rejectsAlteredTerminalTrickCountBeforePublication",
        "clusterVarianceWithNonidenticalSeatDeltas",
    )],
    "pass": [qualified + "$Pass#normal"],
    "abort": [qualified + "$Abort#aborted"],
    "skip": [qualified + "$Skip#ignored"],
    "mixed": [qualified + "$Mixed#normal", qualified + "$Mixed#aborted"],
    "duplicate": [],
}
invocations = {
    "main": [qualified],
    "pass": [qualified + "$Pass"],
    "abort": [qualified + "$Abort"],
    "skip": [qualified + "$Skip"],
    "mixed": [qualified + "$Mixed"],
    "duplicate": [qualified + "$Pass", qualified + "$Pass"],
}
for label, names in invocations.items():
    record = run(label, [*runner, *names], 90)
    stdout = (out / record["stdout"]).read_text()
    stderr = (out / record["stderr"]).read_text()
    events = {kind.lower(): re.findall(rf"^HOST_{kind} (.+)$", stdout, re.M)
              for kind in ("DISCOVERED", "TEST", "PASSED", "FAILED", "ABORTED", "SKIPPED")}
    record["events"] = events
    record["expected_ids"] = expected_ids[label]
    record["expected_exit"] = "0" if label in ("main", "pass") else "nonzero"
    clean = record["exit_status"] is not None and not record["timed_out"]
    event_ids = sorted(events["discovered"]) == sorted(expected_ids[label])
    err = record["exit_status"]
    if label in ("main", "pass"):
        meets = event_ids and err == 0 and sorted(events["passed"]) == sorted(expected_ids[label]) and not events["failed"]
    elif label == "abort":
        meets = event_ids and err != 0 and events["aborted"] == expected_ids[label] and not events["passed"]
    elif label == "skip":
        meets = event_ids and err != 0 and events["skipped"] == expected_ids[label] and not events["passed"]
    elif label == "mixed":
        meets = event_ids and err != 0 and events["passed"] == expected_ids[label][:1] and events["aborted"] == expected_ids[label][1:]
    else:
        invalid = re.findall(r"^HOST_INVALID (.+)$", stderr, re.M)
        record["runner_invalid"] = invalid
        meets = event_ids and err != 0 and any("duplicate test discovery" in item for item in invalid) and not events["passed"]
    record["met_expectation"] = clean and meets
    summary["cases"][label] = record
    print(json.dumps({"case": label, "exit_status": err, "events": events,
                      "met_expectation": record["met_expectation"]}), flush=True)
    (out / "results.json").write_text(json.dumps(summary, indent=2) + "\n")
raise SystemExit(0 if all(case["met_expectation"] for case in summary["cases"].values()) else 1)
