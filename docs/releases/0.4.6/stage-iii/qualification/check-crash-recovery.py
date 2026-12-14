#!/usr/bin/env python3
"""Exercise durable journal boundaries in separate host JVMs."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import tempfile
import time

WRITER_MODES = ("committed-before-header", "record-temporary", "manifest-temporary")
MODES = (*WRITER_MODES, "recover", "recover")
READY_TIMEOUT = 20
EXIT_TIMEOUT = 20
CLEANUP_TIMEOUT = 5
POLL_SECONDS = 0.025


def save_json(path, value):
    temporary = path.with_suffix(".json.new")
    temporary.write_text(json.dumps(value, indent=2) + "\n")
    temporary.replace(path)


def marker_sample(path, wanted):
    try:
        data = path.read_bytes()
    except FileNotFoundError:
        return {"marker_state": "absent", "marker_hex": None}
    except OSError as error:
        return {"marker_state": "read_error", "marker_hex": None, "read_error": str(error)}
    if data == wanted:
        state = "complete"
    elif wanted.startswith(data):
        state = "partial"
    else:
        state = "wrong"
    return {"marker_state": state, "marker_hex": data.hex()}


def await_ready(child, marker, wanted, started, timeout):
    deadline = started + int(timeout * 1_000_000_000)
    observations = []
    previous = None
    polls = 0
    while True:
        before_read = child.poll()
        sample = marker_sample(marker, wanted)
        child_exit = child.poll()
        now = time.monotonic_ns()
        polls += 1
        state = sample["marker_state"]
        if before_read is not None or child_exit is not None:
            decision = "premature_child_exit"
        elif state == "read_error":
            decision = "marker_read_failed"
        elif now >= deadline:
            decision = "readiness_timeout_" + state
        elif state == "complete":
            decision = "ready"
        else:
            decision = None
        if sample != previous or decision is not None:
            observations.append({
                **sample, "elapsed_ns": now - started,
                "child_exit_before_read": before_read, "child_exit_status": child_exit,
            })
            previous = sample
        if decision is not None:
            return {
                "outcome": decision,
                "expected_marker_hex": wanted.hex(),
                "elapsed_ns": now - started,
                "timeout_seconds": timeout,
                "deadline_reached": now >= deadline,
                "poll_count": polls,
                "observations": observations,
            }
        time.sleep(min(POLL_SECONDS, (deadline - now) / 1_000_000_000))


def signal_child(child):
    if child.poll() is not None:
        return False
    try:
        os.killpg(child.pid, signal.SIGKILL)
    except ProcessLookupError:
        return False
    return True


def run_stage(directory, label, mode, argv, *, env=None, marker=None, wanted=None,
              ready_timeout=READY_TIMEOUT, exit_timeout=EXIT_TIMEOUT):
    stdout = directory / (label + ".stdout")
    stderr = directory / (label + ".stderr")
    row = {
        "mode": mode, "argv": list(map(str, argv)),
        "started_utc": datetime.now(timezone.utc).isoformat(),
        "pid": None, "exit_status": None,
        "readiness": None, "marker_after_cleanup": None,
        "intentional_kill_sent": False, "cleanup_kill_sent": False,
        "child_status_before_cleanup": None, "cleanup_exit_status": None,
        "cleanup_error": None, "failure_reason": None, "error": None,
        "readiness_timeout_seconds": ready_timeout if marker else None,
        "exit_timeout_seconds": exit_timeout, "cleanup_timeout_seconds": CLEANUP_TIMEOUT,
        "stdout": stdout.name, "stderr": stderr.name,
    }
    child = None
    started = time.monotonic_ns()
    with stdout.open("wb") as log, stderr.open("wb") as errors:
        try:
            child = subprocess.Popen(row["argv"], env=env, stdin=subprocess.DEVNULL,
                                     stdout=log, stderr=errors, start_new_session=True)
            row["pid"] = child.pid
            if marker is not None:
                ready = await_ready(child, marker, wanted, started, ready_timeout)
                row["readiness"] = ready
                if ready["outcome"] == "ready":
                    row["intentional_kill_sent"] = signal_child(child)
                    if not row["intentional_kill_sent"]:
                        row["failure_reason"] = "child_exited_before_intentional_kill"
                else:
                    row["failure_reason"] = ready["outcome"]
            if row["failure_reason"] is None:
                try:
                    row["exit_status"] = child.wait(timeout=exit_timeout)
                except subprocess.TimeoutExpired:
                    row["failure_reason"] = "process_exit_timeout"
        except OSError as error:
            row["failure_reason"] = "launch_failed" if child is None else "process_control_failed"
            row["error"] = str(error)
        finally:
            if child is not None:
                row["child_status_before_cleanup"] = child.poll()
                try:
                    if row["child_status_before_cleanup"] is None:
                        row["cleanup_kill_sent"] = signal_child(child)
                        child.wait(timeout=CLEANUP_TIMEOUT)
                except (OSError, subprocess.TimeoutExpired) as error:
                    row["cleanup_error"] = str(error)
                    row["failure_reason"] = row["failure_reason"] or "cleanup_failed"
                row["cleanup_exit_status"] = child.poll()
                row["exit_status"] = row["cleanup_exit_status"]
    if marker is not None:
        row["marker_after_cleanup"] = marker_sample(marker, wanted)
    row["elapsed_ns"] = time.monotonic_ns() - started
    expected_exit = -signal.SIGKILL if marker is not None else 0
    if row["failure_reason"] is None and row["exit_status"] != expected_exit:
        row["failure_reason"] = "unexpected_child_exit"
    row["passed"] = row["failure_reason"] is None
    save_json(directory / (label + ".json"), row)
    return row


def run_attempt(directory, command):
    fixture = directory / "fixtures"
    fixture.mkdir(parents=True)
    marker = fixture / "ready"
    rows = []
    for index, mode in enumerate(MODES):
        label = f"{index}-{mode}"
        marker.unlink(missing_ok=True)
        env = dict(os.environ, QUALIFICATION_CRASH_FIXTURE=str(fixture),
                   QUALIFICATION_CRASH_MODE=mode)
        # Reap the JVM before removing its private scratch area. Fixture files are separate.
        java_scratch = Path(tempfile.mkdtemp(prefix="jvm-", dir=directory))
        argv = [command[0], f"-Djava.io.tmpdir={java_scratch}", *command[1:]]
        writer = mode in WRITER_MODES
        row = run_stage(directory, label, mode, argv, env=env,
                        marker=marker if writer else None, wanted=mode.encode("ascii") if writer else None)
        reaped = row["pid"] is None or row["cleanup_exit_status"] is not None
        if reaped:
            shutil.rmtree(java_scratch)
        if not writer and reaped:
            recovery = fixture / "recovery-result.json"
            if recovery.is_file():
                retained = directory / (label + "-result.json")
                recovery.rename(retained)
                row["manifest_sha256"] = hashlib.sha256(retained.read_bytes()).hexdigest()
                row["manifest_artifact"] = retained.name
            elif row["passed"]:
                row["passed"] = False
                row["failure_reason"] = "missing_recovery_result"
        row["prior_stages_passed"] = all(prior["passed"] for prior in rows)
        save_json(directory / (label + ".json"), row)
        rows.append(row)
        save_json(directory / "crash-observations.json", rows)
        print(json.dumps({
            "attempt": directory.name, "stage": label, "pid": row["pid"],
            "exit_status": row["exit_status"], "failure_reason": row["failure_reason"],
            "manifest_sha256": row.get("manifest_sha256"),
        }), flush=True)
        if not reaped:
            # A live child still owns this fixture. Preserve the logs and stop this sequence.
            break
    digests = [row.get("manifest_sha256") for row in rows if row["mode"] == "recover"]
    matched = len(digests) == 2 and digests[0] is not None and digests[0] == digests[1]
    result = {
        "attempt": directory.name,
        "stages_planned": len(MODES),
        "stages_launched": sum(row["pid"] is not None for row in rows),
        "stages_with_exit_status": sum(row["exit_status"] is not None for row in rows),
        "writer_exit_statuses": [row["exit_status"] for row in rows if row["mode"] in WRITER_MODES],
        "recovery_exit_statuses": [row["exit_status"] for row in rows if row["mode"] == "recover"],
        "recovery_manifest_sha256": digests,
        "matching_recovery_digests": matched,
        "passed": len(rows) == len(MODES) and all(row["passed"] for row in rows) and matched,
    }
    save_json(directory / "result.json", result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("classes", "deps", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--attempts", type=int, default=1)
    opts = parser.parse_args()
    if opts.attempts < 1:
        parser.error("--attempts must be positive")
    out = opts.output.resolve()
    out.mkdir(parents=True)
    probe = Path(__file__).with_name("CrashJournalVerification.java")
    deps = opts.deps.resolve()
    classes = opts.classes.resolve()
    jars = ":".join(str(p) for p in sorted(deps.glob("host-deps/*.jar")) + sorted(deps.glob("downloads/*.jar")))
    fixture_classes = out / "fixture-classes"
    fixture_classes.mkdir()
    build = ["java", "com.sun.tools.javac.Main", "-cp", f"{classes}:{jars}", "-d", str(fixture_classes), str(probe)]
    compiled = run_stage(out, "compile", "fixture-compile", build, exit_timeout=30)
    summary = {
        "attempts_requested": opts.attempts, "stages_per_attempt": len(MODES),
        "stages_planned": len(MODES) * opts.attempts,
        "timeouts_seconds": {"readiness": READY_TIMEOUT, "process_exit": EXIT_TIMEOUT, "cleanup": CLEANUP_TIMEOUT},
        "compile_exit_status": compiled["exit_status"],
        "attempts": [],
    }
    save_json(out / "campaign.json", summary)
    if not compiled["passed"]:
        return 1
    command = [
        "java", "--add-opens=java.base/java.io=ALL-UNNAMED", f"-Djava.library.path={classes.parent}",
        "-Drobolectric.offline=true", f"-Drobolectric.dependency.dir={deps}/host-sdk",
        "-cp", f"{fixture_classes}:{classes}:{jars}", "org.preferanslab.HostTestRunner",
        "org.preferanslab.CrashJournalVerification",
    ]
    for number in range(1, opts.attempts + 1):
        summary["attempts"].append(run_attempt(out / "attempts" / f"attempt-{number:02d}", command))
        save_json(out / "campaign.json", summary)
    return int(not all(item["passed"] for item in summary["attempts"]))


if __name__ == "__main__":
    raise SystemExit(main())
