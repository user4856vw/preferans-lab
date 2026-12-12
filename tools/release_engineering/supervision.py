"""Evaluate scheduler and host observations independent of the worker's reports."""
from contextlib import contextmanager
import os
from pathlib import Path
import threading
import time

from .common import Rejected, digest, fields, require, write_json

VERDICTS = {"waiting", "running", "success", "failure"}


def evaluate(plan, observation, witness, now, verify_completion):
    """Schedule, process lifecycle, progress and watchdog have different failure signals."""
    fields(plan, "version execution candidate due dispatch_grace heartbeat_grace progress_grace completion_grace "
                 "watchdog_grace observer_domain witness_domain", "dispatch plan")
    fields(observation, "execution candidate domain at dispatch_id dispatched_at process worker_exit heartbeat "
                        "progress_at completed_at completion", "scheduler and host observation")
    fields(witness, "execution candidate domain observed_at watchdog_at", "watchdog witness")
    require(plan["version"] == 1 and type(now) is int and type(plan["due"]) is int, "invalid schedule clock")
    for key in ("dispatch_grace", "heartbeat_grace", "progress_grace", "completion_grace", "watchdog_grace"):
        require(type(plan[key]) is int and plan[key] > 0, "invalid observation deadline")
    if any(record[key] != plan[key] for record in (observation, witness) for key in ("execution", "candidate")):
        return "failure", "contradictory execution identity"
    if (observation["domain"], witness["domain"]) != (plan["observer_domain"], plan["witness_domain"]) or (
            observation["domain"] == witness["domain"]):
        return "failure", "watchdog observation lacks a separate failure domain"
    clocks = [observation[k] for k in ("at", "dispatched_at", "heartbeat", "progress_at", "completed_at")]
    clocks += [witness["observed_at"], witness["watchdog_at"]]
    require(all(x is None or (type(x) is int and 0 <= x <= now) for x in clocks), "invalid observation timestamp")
    require(type(observation["at"]) is int and type(witness["observed_at"]) is int, "missing observation timestamp")
    if (now - witness["observed_at"] > plan["watchdog_grace"] or witness["watchdog_at"] is None
            or now - witness["watchdog_at"] > plan["watchdog_grace"]
            or now - observation["at"] > plan["watchdog_grace"]):
        return "failure", "watchdog or independent witness heartbeat missing"
    dispatch = observation["dispatched_at"]
    process = observation["process"]
    exit_code = observation["worker_exit"]
    heartbeat, progress = observation["heartbeat"], observation["progress_at"]
    completion = observation["completion"]
    completed = observation["completed_at"]
    require(process in ("none", "alive", "exited", "missing") and
            (exit_code is None or type(exit_code) is int), "invalid process lifecycle observation")
    if dispatch is None or not observation["dispatch_id"]:
        if dispatch is not None or observation["dispatch_id"] or process != "none" or any(
                x is not None for x in (exit_code, heartbeat, progress, completion, completed)):
            return "failure", "contradictory worker evidence without scheduler dispatch"
        if now > plan["due"] + plan["dispatch_grace"]:
            return "failure", "scheduled dispatch missing"
        return "waiting", "dispatch within its grace period"
    if (dispatch < plan["due"] or any(x is not None and x < dispatch for x in (heartbeat, progress, completed))
            or (exit_code is not None and process != "exited") or (completed is None) != (completion is None)):
        return "failure", "contradictory worker lifecycle evidence"
    if completion is not None:
        if exit_code not in (0, None) or process != "exited" or exit_code is None or not digest(completion):
            return "failure", "contradictory completion evidence"
        try:
            verify_completion(completion)
        except (OSError, Rejected) as exc:
            return "failure", f"missing or invalid completion evidence: {exc}"
        if dispatch > plan["due"] + plan["dispatch_grace"]:
            return "failure", "scheduler dispatched after the deadline"
        return "success", "completion independently verified"
    if process == "exited" and exit_code not in (None, 0):
        return "failure", f"worker exited {exit_code}"
    if process == "missing" or (process == "none" and now - dispatch > plan["heartbeat_grace"]):
        return "failure", "worker disappeared or did not start after dispatch"
    if process == "exited":
        if now - dispatch > plan["completion_grace"]:
            return "failure", "worker exited without engineering completion evidence"
        return "waiting", "awaiting durable completion evidence"
    if now - (heartbeat if heartbeat is not None else dispatch) > plan["heartbeat_grace"]:
        return "failure", "worker heartbeat missing"
    if now - (progress if progress is not None else dispatch) > plan["progress_grace"]:
        return "failure", "worker execution stalled"
    return "running", "execution is observed"


def external_verdict(trust, schedule, observation, witness, now, verify_completion):
    plan = trust.verify(schedule, "scheduler")
    observed = trust.verify(observation, "watchdog")
    oversight = trust.verify(witness, "watchdog-witness")
    return evaluate(plan, observed, oversight, now, verify_completion)


def process_start(pid):
    """Linux birth identity avoids treating a reused PID as the worker."""
    require(type(pid) is int and pid > 0, "invalid local worker pid")
    try:
        remainder = (Path("/proc") / str(pid) / "stat").read_text().rsplit(")", 1)[1].split()
    except (FileNotFoundError, ProcessLookupError):
        return None
    if remainder[0] in ("Z", "X"):
        return None
    return remainder[19]


def process_status(pid, start):
    return "alive" if start is not None and process_start(pid) == start else "missing"


@contextmanager
def worker_heartbeat(path, candidate, execution, interval=2):
    """Report liveness during an active operation while its checkpoint lock is held."""
    pid = os.getpid()
    born = process_start(pid)
    stop = threading.Event()

    def report():
        write_json(path, {"version": 1, "candidate": candidate, "worker": execution,
                          "pid": pid, "birth": born, "at": int(time.time())})

    def loop():
        while not stop.wait(interval):
            report()

    report()
    heartbeat = threading.Thread(target=loop, daemon=True)
    heartbeat.start()
    try:
        yield
    finally:
        stop.set()
        heartbeat.join()
