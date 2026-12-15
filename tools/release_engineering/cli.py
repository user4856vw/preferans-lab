"""Operational entry points for the repository's existing release guard."""
import argparse
import os
from pathlib import Path
import sys
import time
import uuid

from .checkpoint import authorized, grant_valid, record_iteration, reserve_operation, resume_progress
from .common import (Rejected, Unavailable, canonical, digest, fields, file_sha, lock, read_json,
                     reference, require, sha, verified_file, write_json)
from .contract import Contract, PIN
from .controller import Controller, ReleaseInputs, rehearsal_grant, stage_order
from .dependencies import checksums, prepare_host, validate_cache, verify_gradle_cache
from .evidence import Repository, Trust, run_test, verify_execution
from .operations import Claims, qualify, update_engineering_ref


def repository_and_candidate():
    repository = Repository(Path.cwd())
    return repository, repository.candidate(repository.git("rev-parse", "HEAD").decode().strip())


def scope_context():
    path = os.environ.get("ATOMIC_CONTEXT")
    require(path, "scope requires an explicit context file")
    return read_json(path)


def evidence_dir():
    output = os.environ.get("ATOMIC_EVIDENCE_DIR")
    require(output, "scope requires a separate evidence directory")
    return Path(output)


def write_results(tests):
    path = os.environ.get("ATOMIC_REPORT_PATH")
    if path:
        write_json(path, {"version": 1, "tests": tests})
    else:
        for name, result in tests.items():
            print(f"{name}: {result['status']} ({len(result['details'])} observations)")


def passed(name, details):
    write_results({name: {"status": "pass", "details": list(details)}})


def fault_tests():
    from .fault_runner import run
    return run()


def run_controller(args, mode):
    repository, candidate = repository_and_candidate()
    workspace = Path(args.workspace or evidence_dir() / "controller").resolve()
    graph = read_json(repository.path / "release" / "atomic" / "graph-v1.json")
    stage_order(graph)
    context = None
    if mode == "release":
        require(args.context, "release mode requires external trusted inputs")
        context = read_json(args.context)
        grant = authorized_release(candidate, context["authorization"], context["trust"])
        inputs = {key: value for key, value in context.items() if key != "authorization"}
    else:
        grant = rehearsal_grant(candidate)
        inputs = {"type": "non-publishing", "candidate": candidate}
        checkpoint = workspace / "checkpoint.json"
        if checkpoint.is_file():
            from .checkpoint import Checkpoint
            grant = Checkpoint(checkpoint, stage_order(graph), sha(canonical(graph))).load()["authorization"]
    controller = Controller(repository, candidate, graph, workspace, mode, grant, inputs)
    driver = ReleaseInputs(repository, candidate, workspace, grant, context=inputs if context else None)
    state = controller.run(driver, heartbeat=True)
    print(f"{state['execution']} {mode} {state['stage']}: {controller.store.path}")
    if state["stage"] != "success":
        for diagnostic in state["diagnostics"]:
            print(diagnostic)
        return 1
    if mode == "rehearsal":
        passed("local-release-rehearsal", (f"{stage}: {state['completed'][stage]['sha256']}" for stage in controller.stages))
    return 0


def authorized_release(candidate, authorization, trust_path):
    trust = Trust(read_json(trust_path))
    require(trust.contract_sha256 == PIN, "release authorization has wrong contract pin")
    grant = trust.verify(read_json(authorization), "authorizer")
    grant_valid(grant, candidate)
    return grant


def accept(args):
    repository, candidate = repository_and_candidate()
    repository.checkout(candidate)
    context = read_json(args.context)
    grant = authorized_release(candidate, context["authorization"], context["trust"])
    authorized(grant, "local_verify", 1, {})
    context.pop("authorization")
    driver = ReleaseInputs(repository, candidate, Path(args.workspace), grant, context=context)
    result, _ = driver.accepted()
    driver.installed()
    print(canonical(result).decode())
    return 0


def record(args):
    repository, candidate = repository_and_candidate()
    contract = Contract(repository.path / "release/atomic/contract-v1.json")
    require(args.scope in contract.scopes, "unknown verification scope")
    repository.checkout(candidate)
    plan = contract.commands[args.scope]
    expected = contract.scopes[args.scope]
    grant = rehearsal_grant(candidate)
    operation = "local_verify"
    required_tools = ["git", plan[0]]
    dependency_probe = None
    if args.scope in {"github", "external-supervision", "physical", "android", "android-migration",
                      "android-migration-fault", "signed-apk", "android-dependencies"}:
        require(args.context, "this scope requires a context and separate authorization")
        context = read_json(args.context)
        grant = authorized_release(candidate, context["authorization"], context["trust"])
        if args.scope in {"physical", "android", "android-migration"}:
            operation = "device_verify"
            required_tools.append("adb")
        if args.scope == "github":
            required_tools.append("curl")
    if args.scope == "native":
        required_tools.extend(("cmake", "ctest", "c++", "make"))
    if args.scope in {"host-dependencies", "migration-local"}:
        root = os.environ.get("HOST_VERIFICATION_DEPS_DIR")
        require(root, "provide HOST_VERIFICATION_DEPS_DIR for offline host dependency verification")

        def dependency_probe():
            validate_cache(root, checksums(repository.path / "tests/host-verification/dependencies.sha256"))

    if args.scope == "migration-local":
        required_tools.extend(("cmake", "ctest", "c++", "make", "java", "openssl"))
    qualify(repository, candidate, Path(args.output).resolve().parent, grant, operation=operation,
            tools=required_tools, min_free=(512 if args.scope in {"native", "android", "migration-local"} else 64) * 1024**2,
            dependencies=dependency_probe, seconds=args.timeout)
    with lock(Path(args.output).parent / ("." + Path(args.output).name + ".record.lock"), nonblocking=True):
        require(not Path(args.output).exists(), "result location already exists")
        budget_root = context["budget_root"] if operation == "device_verify" or args.scope in {
            "github", "external-supervision", "signed-apk", "android-dependencies", "android-migration-fault"} else Path(args.output).parent / ".budget"
        require(not Path(budget_root).resolve().is_relative_to(repository.path), "budget audit must be external")
        budget = reserve_operation(budget_root, grant, candidate, operation, args.timeout, str(Path(args.output).resolve()))
        result = run_test(repository, candidate, args.scope, plan, expected, args.output, args.timeout,
                          context=args.context, budget=budget)
    print(f"{args.scope}: process exit {result['exit_status']}; evidence {args.output}")
    verify_execution(args.output, result, candidate, args.scope, plan, expected)
    return 0


def verify_record(args):
    repository, candidate = repository_and_candidate()
    contract = Contract(repository.path / "release/atomic/contract-v1.json")
    require(args.scope in contract.scopes, "unknown verification scope")
    report = verify_execution(args.output, read_json(Path(args.output) / "execution.json"),
                              candidate, args.scope, contract.commands[args.scope], contract.scopes[args.scope])
    print(f"{args.scope}: revalidated {len(report['tests'])} verification identifiers")
    return 0


def dependencies(args):
    if args.kind == "host":
        workspace = args.cache or os.environ.get("HOST_VERIFICATION_DEPS_DIR") or os.environ.get("HOST_VERIFICATION_WORK_DIR")
        require(workspace, "set --cache or HOST_VERIFICATION_DEPS_DIR")
        source, candidate = repository_and_candidate()
        grant = rehearsal_grant(candidate)
        if args.online:
            online = {"version": 1, "candidate": candidate, "issued_by": "local operator",
                      "reference": "explicit --online host dependency acquisition",
                      "expires_ns": time.time_ns() + 1800 * 10**9,
                      "limits": {"dependency_network": {"attempts": 1, "seconds": 900}}}
            grant = online
        qualify(source, candidate, workspace, grant, tools=("git", "python3", "curl") if args.online
                else ("git", "python3"), min_free=512 * 1024**2 if args.online else 64 * 1024**2,
                operation="dependency_network" if args.online else "local_verify")
        deadline = None
        if args.online:
            reserve_operation(Path(workspace) / ".budget", grant, candidate, "dependency_network", 900, str(uuid.uuid4()))
            deadline = time.monotonic() + 900
        items = prepare_host(source.path, workspace, online=args.online, deadline=deadline)
        if os.environ.get("ATOMIC_EVIDENCE_DIR"):
            write_json(evidence_dir() / "dependencies.json",
                       {name: reference(workspace, name) for name in items})
        passed("verified-host-dependencies", items)
    else:
        require(not args.online, "Android verification consumes preprovisioned dependencies")
        context = scope_context()
        source, candidate = repository_and_candidate()
        grant = authorized_release(candidate, context["authorization"], context["trust"])
        authorized(grant, "local_verify", 1, {})
        trust = Trust(read_json(context["trust"]))
        pin = trust.verify(read_json(context["dependency_inventory"]), "dependency-reviewer")
        fields(pin, "candidate metadata_sha256 toolchain_sha256", "Android dependency authorization")
        require(pin["candidate"] == candidate and file_sha(context["toolchain_checksums"]) == pin["toolchain_sha256"],
                "Android toolchain inventory is stale or substituted")
        items = verify_gradle_cache(context["gradle_cache"], context["verification_metadata"], pin["metadata_sha256"])
        toolchain = validate_cache(context["android_sdk"], checksums(context["toolchain_checksums"]))
        passed("verified-android-dependencies", [*items, *toolchain])
    return 0


def test_pins(args):
    repository, candidate = repository_and_candidate()
    contract = Contract(repository.path / "release/atomic/contract-v1.json")
    print(canonical(contract.test_source_pins(repository, candidate)).decode())
    return 0


def supervise(args):
    from .supervision import external_verdict
    repository, candidate = repository_and_candidate()
    require(not Path(args.output).resolve().is_relative_to(repository.path), "supervision evidence must be external")
    context = read_json(args.context)
    grant = authorized_release(candidate, context["authorization"], context["trust"])
    authorized(grant, "local_verify", 1, {})
    trust = Trust(read_json(context["trust"]))
    contract = Contract(repository.path / "release/atomic/contract-v1.json", trusted_pin=trust.contract_sha256)
    now = int(time.time())
    execution = None
    try:
        schedule = read_json(context["schedule"])
        plan = trust.verify(schedule, "scheduler")
        require(plan["candidate"] == candidate, "dispatch belongs to another candidate")
        execution = plan["execution"]

        def completed(value):
            if context["completion_mode"] == "rehearsal":
                receipt = contract.verified_scope(context["evidence"], candidate, "rehearsal", trust)
                require(receipt["sha256"] == value, "wrong engineering completion receipt")
            elif context["completion_mode"] == "release":
                release = read_json(context["release_inputs"])
                release.pop("authorization")
                driver = ReleaseInputs(repository, candidate, Path(context["release_workspace"]), grant, context=release)
                accepted, apk = driver.accepted()
                driver.installed()
                handoff = Path(context["release_workspace"]) / "handoff/preferans-lab.apk"
                require(file_sha(apk) == file_sha(handoff) == accepted["apk_sha256"] == value,
                        "handoff does not match independently accepted release bytes")
            else:
                raise Rejected("unknown completion evidence mode")

        status, diagnostic = external_verdict(trust, schedule, read_json(context["observation"]),
                                              read_json(context["witness"]), now, completed)
    except (OSError, KeyError, Rejected) as exc:
        status, diagnostic = "failure", f"independent supervision evidence unavailable or rejected: {exc}"
    write_json(args.output, {"version": 1, "candidate": candidate, "execution": execution, "observed_at": now,
                            "status": status, "diagnostic": diagnostic})
    print(f"{status}: {diagnostic}")
    return int(status == "failure")


def inventory(args):
    repository, candidate = repository_and_candidate()
    source = repository.path / "release/atomic"
    contract = Contract(source / "contract-v1.json")
    items = contract.inventory(args.path or source / "acceptance-v1.json", repository, candidate)
    print(f"acceptance completeness verified for {len(items)} mandatory identifiers")
    return 0


def progress(args):
    repo, candidate = repository_and_candidate()
    journal = Path(args.journal).resolve()
    require(not journal.is_relative_to(repo.path), "progress journal belongs outside the source checkout")
    with lock(journal.with_suffix(".lock"), nonblocking=True):
        if journal.exists():
            envelope = read_json(journal)
            fields(envelope, "record sha256", "progress envelope")
            run = envelope["record"]
            require(sha(canonical(run)) == envelope["sha256"] and run["version"] == 1
                    and run["repository"] == repo.identity, "invalid or unrelated progress checkpoint")
        else:
            run = {"version": 1, "execution": uuid.uuid4().hex, "repository": repo.identity,
                   "stage": "open", "diagnostics": [], "progress": {"count": 0, "seen": [], "iterations": []}}
        if args.remediate:
            run["progress"] = resume_progress(run["progress"], repo, candidate["commit"])
            run["stage"] = "open"
            run["diagnostics"].append({"remediation": candidate, "iteration": args.iteration})
            tripped = False
        else:
            if run["stage"] == "failure":
                raise Rejected("circuit breaker persisted; a verified different implementation is required")
            revision = candidate["commit"]
            tripped = record_iteration(run["progress"], repo, revision, repo.baseline, args.iteration)
            if tripped:
                run["stage"] = "failure"
                run["diagnostics"].append({"candidate": candidate, "error": "two iterations without substantive progress",
                                           "recovery": "preserve this journal; execute a different corrective approach "
                                                       "and resume on its verified descendant"})
        write_json(journal, {"record": run, "sha256": sha(canonical(run))})
    print(f"{run['stage']}: {journal}")
    return int(tripped)


def push(args):
    repository, candidate = repository_and_candidate()
    grant = read_json(args.authorization)
    if not args.dry_run:
        reserve_operation(Path(args.authorization).resolve().parent / ".budget", grant, candidate,
                          "engineering_ref", 1, str(uuid.uuid4()))
    print(update_engineering_ref(repository, candidate, args.expected, grant=grant,
                                 inspected_workflows=args.workflows_sha256, dry_run=args.dry_run).decode())
    return 0


def ci_run(args):
    repository, candidate = repository_and_candidate()
    require(candidate["commit"] == args.candidate and args.scope in {"fault", "native", "rehearsal", "android-migration"},
            "CI requested wrong candidate or unsupported verification scope")
    workspace = Path(args.workspace).resolve()
    require(not workspace.is_relative_to(repository.path), "CI claim storage must be external")
    contract = Contract(repository.path / "release/atomic/contract-v1.json")
    context = read_json(args.context)
    trust = Trust(read_json(context["trust"]))
    grant = authorized_release(candidate, context["authorization"], context["trust"])
    is_migration = args.scope == "android-migration"
    require(0 < args.timeout <= (5400 if is_migration else 540), "CI scope deadline exceeds the authorized bound")
    authorized(grant, "remote_ci", args.timeout, {})
    if is_migration:
        authorized(grant, "device_verify", args.timeout, {})
        qualify(repository, candidate, workspace, grant, operation="device_verify", seconds=args.timeout,
                tools=("git", "python3", "openssl", "adb"), min_free=2 * 1024**3)
    require(os.environ.get("RUNNER_ENVIRONMENT") == "self-hosted", "hosted remote CI requires separate integration")
    owner = "/".join(os.environ.get(key, "") for key in ("GITHUB_RUN_ID", "GITHUB_RUN_ATTEMPT"))
    require(all(token.isdigit() for token in owner.split("/")), "runner execution identity unavailable")
    claims = Claims(workspace / "claims")

    def verify_existing(value):
        root = workspace / "results" / value
        require(file_sha(root / "execution.json") == value, "cached CI execution digest mismatch")
        verify_execution(root, read_json(root / "execution.json"), candidate, args.scope,
                         contract.commands[args.scope], contract.scopes[args.scope])
        if is_migration:
            from .migration_contract import verify_matrix
            verify_matrix(read_json(root / "migration-matrix.json"), candidate, context["apk_sha256"])

    outcome, entry = claims.acquire(candidate, args.scope, owner, retry_of=args.retry_of,
                                    validate_evidence=verify_existing)
    print(f"{outcome} {entry['key']} attempt {entry['attempt']}")
    if outcome != "acquired":
        return 0
    run = workspace / "runs" / f"{entry['key']}-{entry['attempt']}"
    budget = reserve_operation(workspace / "budgets", grant, candidate, "remote_ci", args.timeout,
                               f"{entry['key']}/{entry['attempt']}")
    if is_migration:
        budget = {"remote_ci": budget, "device_verify": reserve_operation(
            workspace / "budgets", grant, candidate, "device_verify", args.timeout,
            f"{entry['key']}/{entry['attempt']}/device")}
    result = run_test(repository, candidate, args.scope, contract.commands[args.scope],
                      contract.scopes[args.scope], run, args.timeout, budget=budget,
                      context=args.context if is_migration else None)
    evidence = file_sha(run / "execution.json")
    target = workspace / "results" / evidence
    target.parent.mkdir(parents=True, exist_ok=True)
    require(not target.exists(), "CI result already exists")
    os.rename(run, target)
    if result["exit_status"] != 0:
        print(f"failed execution preserved: {evidence}; independent handover required")
        return 1
    claims.finish(candidate, args.scope, owner, entry["attempt"], "passed", evidence,
                  verify=lambda value, status, handover: verify_existing(value))
    return 0


def ci_recover(args):
    repository, candidate = repository_and_candidate()
    root = Path(args.workspace).resolve()
    require(not root.is_relative_to(repository.path), "CI claim storage must be external")
    trust = Trust(read_json(args.trust))
    package = read_json(args.handover)
    handover = trust.verify(package, "watchdog")
    fields(handover, "candidate scope owner attempt status exposure evidence", "CI recovery handover")
    require(handover["candidate"] == candidate and handover["status"] in ("failed", "interrupted")
            and handover["exposure"] == "runner-terminal-confirmed" and digest(handover["evidence"]),
            "independent runner termination and evidence are required before retry")
    claims = Claims(root / "claims")
    claims.finish(candidate, handover["scope"], handover["owner"], handover["attempt"], handover["status"],
                  handover["evidence"], handover=sha(canonical(package)),
                  verify=lambda evidence, status, key: require(
                      evidence == handover["evidence"] and status == handover["status"],
                      "mismatched CI recovery evidence"))
    return 0


def integrations(args):
    from .integrations import observe_ci, observe_supervision, inspect_apks, android_verify, device_verify
    entry = {"observe-ci": observe_ci, "observe-supervision": observe_supervision, "inspect-apks": inspect_apks,
             "android-verify": android_verify, "device-verify": device_verify}[args.action]
    repo, candidate = repository_and_candidate()
    if args.action == "inspect-apks" and args.historical:
        entry(repo, candidate, read_json(args.historical), historical=True)
    else:
        context = scope_context()
        grant = authorized_release(candidate, context["authorization"], context["trust"])
        operation = "device_verify" if args.action in {"android-verify", "device-verify"} else "local_verify"
        authorized(grant, operation, 1, {})
        entry(repo, candidate, context)
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("faults").set_defaults(handler=lambda _: fault_tests())
    for name in ("rehearse", "release"):
        p = sub.add_parser(name)
        p.add_argument("--workspace", type=Path)
        p.add_argument("--context", type=Path)
        p.set_defaults(handler=lambda args, mode=name: run_controller(args, "rehearsal" if mode == "rehearse" else mode))
    p = sub.add_parser("accept")
    p.add_argument("--context", type=Path, required=True)
    p.add_argument("--workspace", type=Path, required=True)
    p.set_defaults(handler=accept)
    for name, handler in (("record", record), ("verify-record", verify_record)):
        p = sub.add_parser(name)
        p.add_argument("scope")
        p.add_argument("--output", type=Path, required=True)
        if name == "record":
            p.add_argument("--timeout", type=int, default=180)
            p.add_argument("--context", type=Path)
        p.set_defaults(handler=handler)
    p = sub.add_parser("dependencies")
    p.add_argument("kind", choices=("host", "android"))
    p.add_argument("--cache", type=Path)
    p.add_argument("--online", action="store_true")
    p.set_defaults(handler=dependencies)
    sub.add_parser("test-pins").set_defaults(handler=test_pins)
    p = sub.add_parser("supervise")
    p.add_argument("--context", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.set_defaults(handler=supervise)
    p = sub.add_parser("inventory")
    p.add_argument("--path", type=Path)
    p.set_defaults(handler=inventory)
    p = sub.add_parser("progress")
    p.add_argument("--journal", type=Path, required=True)
    p.add_argument("--iteration", required=True)
    p.add_argument("--remediate", action="store_true")
    p.set_defaults(handler=progress)
    p = sub.add_parser("push-engineering")
    p.add_argument("--authorization", type=Path, required=True)
    p.add_argument("--expected")
    p.add_argument("--workflows-sha256", required=True)
    p.add_argument("--dry-run", action="store_true")
    p.set_defaults(handler=push)
    p = sub.add_parser("ci-run")
    p.add_argument("--scope", required=True)
    p.add_argument("--candidate", required=True)
    p.add_argument("--workspace", type=Path, required=True)
    p.add_argument("--context", type=Path, required=True)
    p.add_argument("--timeout", type=int, default=180)
    p.add_argument("--retry-of", type=int)
    p.set_defaults(handler=ci_run)
    p = sub.add_parser("ci-recover")
    p.add_argument("--workspace", type=Path, required=True)
    p.add_argument("--trust", type=Path, required=True)
    p.add_argument("--handover", type=Path, required=True)
    p.set_defaults(handler=ci_recover)
    for command in ("observe-ci", "observe-supervision", "inspect-apks", "android-verify", "device-verify"):
        p = sub.add_parser(command)
        if command == "inspect-apks":
            p.add_argument("--historical", type=Path)
        p.set_defaults(handler=integrations)
    from .hosted import add_command
    add_command(sub)
    args = parser.parse_args(argv)
    try:
        return args.handler(args)
    except (OSError, KeyError, TypeError, Rejected) as exc:
        print(f"release guard rejected: {exc}", file=sys.stderr)
        return 1
