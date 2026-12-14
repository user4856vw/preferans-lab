#!/usr/bin/env python3
"""Exercise readiness failures with real, controlled child processes."""

import argparse
import importlib.util
import json
import os
from pathlib import Path
import select
import signal
import subprocess
import sys
import time

spec = importlib.util.spec_from_file_location("crash_driver", Path(__file__).with_name("check-crash-recovery.py"))
driver = importlib.util.module_from_spec(spec)
spec.loader.exec_module(driver)

BOUNDARY = "manifest-temporary"
EXPECTED = BOUNDARY.encode("ascii")


def readiness_control(out, name, data, expected_outcome, child_program, timeout, exit_status):
    case = out / name
    case.mkdir()
    marker = case / "ready"
    if data is not None:
        marker.write_bytes(data)
    row = driver.run_stage(case, name, name, [sys.executable, "-c", child_program],
                           marker=marker, wanted=EXPECTED, ready_timeout=timeout)
    ready = row["readiness"]
    observed = None if ready is None else ready["observations"][-1]
    expected_hex = None if data is None else data.hex()
    timed_out = expected_outcome.startswith("readiness_timeout_")
    matched = (
        observed is not None
        and observed["marker_hex"] == expected_hex
        and ready["deadline_reached"] == timed_out
        and row["failure_reason"] == expected_outcome
        and row["exit_status"] == exit_status
        and row["cleanup_exit_status"] == exit_status
        and row["cleanup_kill_sent"] == timed_out
        and not row["intentional_kill_sent"]
    )
    return {"control": name, "met_expectation": matched, "observation": f"{name}/{name}.json",
            "expected_reason": expected_outcome, "observed_reason": row["failure_reason"],
            "child_exit_status": row["exit_status"]}


def original_race(out):
    case = out / "original-existence-read-race"
    case.mkdir()
    marker = case / "ready"
    # The pipe holds the writer strictly between create/truncate and the payload write.
    writer = """
from pathlib import Path
import sys

with Path(sys.argv[1]).open('wb') as marker:
    print('created', flush=True)
    if sys.stdin.buffer.read(1) != b'1':
        raise SystemExit(3)
    marker.write(sys.argv[2].encode('ascii'))
"""
    argv = [sys.executable, "-c", writer, str(marker), BOUNDARY]
    start = time.monotonic_ns()
    record = {"argv": argv, "expected_marker_hex": EXPECTED.hex(), "child_pid": None,
              "cleanup_kill_sent": False, "exit_status": None, "original_assertion_failed": False,
              "before_release": None, "after_release": None, "error": None}
    child = None
    stdout = b""
    stderr = b""
    try:
        child = subprocess.Popen(argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                 stderr=subprocess.PIPE, start_new_session=True)
        record["child_pid"] = child.pid
        readable, _, _ = select.select([child.stdout], [], [], 5)
        if not readable:
            raise TimeoutError("controlled writer did not reach its creation barrier")
        stdout = child.stdout.readline()
        before = {
            "exists": marker.exists(),
            "marker_hex": marker.read_bytes().hex(),
            "child_exit_status": child.poll(),
            "elapsed_ns": time.monotonic_ns() - start,
        }
        record["before_release"] = before
        # The exact predicate from the original driver after its exists() loop.
        try:
            assert child.poll() is None and marker.read_text() == BOUNDARY, BOUNDARY
        except AssertionError as error:
            record["original_assertion_failed"] = True
            record["assertion_message"] = str(error)
        rest, stderr = child.communicate(input=b"1", timeout=5)
        stdout += rest
        record["after_release"] = {
            "marker_hex": marker.read_bytes().hex(),
            "child_exit_status": child.returncode,
            "elapsed_ns": time.monotonic_ns() - start,
        }
    except (OSError, subprocess.TimeoutExpired) as error:
        record["error"] = str(error)
    finally:
        if child is not None:
            if child.poll() is None:
                record["cleanup_kill_sent"] = driver.signal_child(child)
                extra_stdout, extra_stderr = child.communicate(timeout=5)
                stdout += extra_stdout
                stderr += extra_stderr
            record["exit_status"] = child.poll()
        (case / "writer.stdout").write_bytes(stdout)
        (case / "writer.stderr").write_bytes(stderr)
        record["elapsed_ns"] = time.monotonic_ns() - start
        driver.save_json(case / "observation.json", record)
    before, after = record["before_release"], record["after_release"]
    matched = (
        record["error"] is None and stdout == b"created\n"
        and before is not None and before["exists"] and before["marker_hex"] == ""
        and before["child_exit_status"] is None and record["original_assertion_failed"]
        and after is not None and after["marker_hex"] == EXPECTED.hex() and record["exit_status"] == 0
    )
    return {"control": "original-existence-read-race", "met_expectation": matched,
            "observation": "original-existence-read-race/observation.json",
            "original_assertion_failed": record["original_assertion_failed"],
            "child_exit_status": record["exit_status"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    out = parser.parse_args().output.resolve()
    out.mkdir(parents=True)
    idle = "import time; time.sleep(60)"
    cases = [
        ("partial-marker", b"manifest-", "readiness_timeout_partial", idle, 0.2, -signal.SIGKILL),
        ("wrong-marker", b"record-temporary", "readiness_timeout_wrong", idle, 0.2, -signal.SIGKILL),
        ("premature-child-exit", None, "premature_child_exit", "raise SystemExit(7)", 5, 7),
        ("no-marker-timeout", None, "readiness_timeout_absent", idle, 0.2, -signal.SIGKILL),
    ]
    results = [readiness_control(out, *case) for case in cases]
    results.append(original_race(out))
    driver.save_json(out / "results.json", {"controls": results})
    for result in results:
        print(json.dumps(result), flush=True)
    return int(not all(item["met_expectation"] for item in results))


if __name__ == "__main__":
    raise SystemExit(main())
