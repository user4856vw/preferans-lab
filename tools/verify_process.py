#!/usr/bin/env python3
"""Start or recover an observable verification process without duplicating its work."""
import argparse
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.release_engineering.common import Rejected, lock, read_json, require, write_json
from tools.release_engineering.evidence import Repository, environment
from tools.release_engineering.supervision import process_start

TERMINAL = {"success", "process-failed", "process-timeout", "monitor-failed"}


def alive(pid, birth):
    return pid is not None and birth is not None and process_start(pid) == birth


def monitor(root):
    plan = read_json(root / "plan.json")
    started = time.monotonic_ns()
    record = {"version": 1, "state": "running", "supervisor": os.getpid(),
              "supervisor_birth": process_start(os.getpid()), "pid": None, "birth": None,
              "candidate": plan["candidate"], "exit_status": None, "elapsed_ns": 0}
    write_json(root / "status.json", record)
    with (root / "stdout.log").open("xb") as stdout, (root / "stderr.log").open("xb") as stderr:
        try:
            child = subprocess.Popen(plan["argv"], cwd=plan["cwd"], stdin=subprocess.DEVNULL,
                                     stdout=stdout, stderr=stderr, start_new_session=True)
        except OSError as error:
            stderr.write(f"launch failed: {error}\n".encode())
            record.update(state="monitor-failed", exit_status=125)
        else:
            record.update(pid=child.pid, birth=process_start(child.pid))
            write_json(root / "status.json", record)
            try:
                code = child.wait(timeout=plan["timeout"])
                record.update(state="success" if code == 0 else "process-failed", exit_status=code)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(child.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                child.wait()
                record.update(state="process-timeout", exit_status=124, child_exit_status=child.returncode)
    record["elapsed_ns"] = time.monotonic_ns() - started
    write_json(root / "status.json", record)


def status(root):
    plan = read_json(root / "plan.json")
    path = root / "status.json"
    if not path.exists():
        return {"state": "starting" if time.time_ns() - plan["requested_ns"] < 10**10 else "monitor-missing",
                "candidate": plan["candidate"]}
    record = read_json(path)
    if record["state"] not in TERMINAL:
        record["supervisor_alive"] = alive(record["supervisor"], record["supervisor_birth"])
        record["process_alive"] = alive(record["pid"], record["birth"])
        record["output_bytes"] = {name: (root / name).stat().st_size if (root / name).exists() else 0
                                  for name in ("stdout.log", "stderr.log")}
        if not record["supervisor_alive"]:
            record["state"] = "monitor-missing"
    return record


def start(root, cwd, timeout, argv):
    require(argv and type(timeout) is int and 0 < timeout <= 6000, "invalid supervised command or execution deadline")
    if argv[0] == "--":
        argv = argv[1:]
    require(argv, "missing supervised command")
    cwd = Path(cwd).resolve()
    require(not root.is_relative_to(cwd), "supervision evidence belongs outside the source checkout")
    repository = Repository(cwd)
    candidate = repository.candidate(repository.git("rev-parse", "HEAD").decode().strip())
    repository.checkout(candidate)
    with lock(root / "launch.lock"):
        path = root / "plan.json"
        if path.exists():
            previous = read_json(path)
            require((previous["cwd"], previous["candidate"], previous["argv"], previous["timeout"]) ==
                    (str(cwd), candidate, argv, timeout), "a different execution already owns this evidence directory")
        else:
            write_json(path, {"version": 1, "candidate": candidate, "cwd": str(cwd), "argv": argv,
                              "timeout": timeout, "requested_ns": time.time_ns(), "environment": environment()})
            with (root / "supervisor.log").open("ab") as log:
                subprocess.Popen([sys.executable, str(Path(__file__).resolve()), "_worker", str(root)],
                                 stdin=subprocess.DEVNULL, stdout=log, stderr=log, start_new_session=True)
    return status(root)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    for action in ("start", "status", "wait", "_worker"):
        command = commands.add_parser(action)
        command.add_argument("workspace", type=Path)
        if action == "start":
            command.add_argument("--cwd", type=Path, default=Path.cwd())
            command.add_argument("--timeout", type=int, required=True)
        if action == "wait":
            command.add_argument("--seconds", type=int, default=40)
    args, remainder = parser.parse_known_args()
    root = args.workspace.resolve()
    try:
        if args.action == "_worker":
            monitor(root)
            return 0
        if args.action == "start":
            import json
            print(json.dumps(start(root, args.cwd, args.timeout, remainder), sort_keys=True))
            return 0
        require(not remainder, "unexpected status arguments")
        if args.action == "wait":
            require(0 < args.seconds <= 55, "observer wait must be bounded")
            end = time.monotonic() + args.seconds
            while time.monotonic() < end:
                report = status(root)
                if report["state"] in TERMINAL or report["state"] == "monitor-missing":
                    break
                time.sleep(0.25)
        report = status(root)
        import json
        print(json.dumps(report, sort_keys=True))
        if args.action == "wait":
            return report["exit_status"] if report["state"] in TERMINAL else 2
        return 0
    except (OSError, KeyError, Rejected) as exc:
        print(f"verification supervision rejected: {exc}", file=sys.stderr)
        return 125


if __name__ == "__main__":
    sys.exit(main())
