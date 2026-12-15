"""Verify objects, run exact test plans, and verify public-key attestations."""
import ast
import base64
import os
from pathlib import Path
import platform
import resource
import signal
import subprocess
import sys
import tempfile
import time

from .supervision import process_start
from .common import (Rejected, atomic_write, canonical, checked, digest, fields, oid,
                     read_json, reference, require, sha, verified_file, write_json)


ORIGIN = "https://github.com/user4856vw/preferans-lab.git"
BASELINE = "45a13e59ef95f81bd454591793e625fed57e1f34"
REPOSITORY_ID = "github.com/user4856vw/preferans-lab#1477926718"
OPERATIONS_BRANCH = "refs/heads/engineering/atomic-release-harness"


class Repository:
    def __init__(self, path, *, origin=ORIGIN, baseline=BASELINE, identity=REPOSITORY_ID):
        self.path = Path(path).resolve()
        self.origin, self.baseline, self.identity = origin, baseline, identity
        require(Path(self.git("rev-parse", "--show-toplevel").decode().strip()) == self.path,
                "run from the repository root")
        require(self.git("remote", "get-url", "origin").decode().strip() == origin,
                "wrong repository origin")
        require(self.git("rev-parse", "--is-shallow-repository") == b"false\n",
                "a complete Git checkout is required")

    def git(self, *args):
        env = {key: value for key, value in os.environ.items()
               if not key.startswith("GIT_") or key in {"GIT_TERMINAL_PROMPT", "GIT_SSL_CAINFO"}}
        return checked(["git", "--no-replace-objects", "-c", "core.hooksPath=/dev/null", *args],
                       cwd=self.path, env=env, timeout=60)

    def commit(self, revision):
        require(oid(revision), "expected a full immutable commit ID")
        try:
            actual = self.git("cat-file", "-t", revision)
        except Rejected as exc:
            raise Rejected(f"nonexistent claimed commit: {revision}") from exc
        require(actual == b"commit\n", "claimed object is not a commit")
        return revision

    def candidate(self, revision):
        self.commit(revision)
        self.commit(self.baseline)
        self.ancestor(self.baseline, revision)
        tree = self.git("show", "-s", "--format=%T", revision).decode().strip()
        require(oid(tree), "missing candidate tree")
        return {"repository": self.identity, "commit": revision, "tree": tree}

    def ancestor(self, previous, current):
        self.git("merge-base", "--is-ancestor", self.commit(previous), self.commit(current))

    def patch(self, base, revision):
        self.ancestor(base, revision)
        return self.git("-c", "diff.algorithm=myers", "-c", "core.quotePath=true", "diff",
                        "--full-index", "--binary", "--no-ext-diff", "--no-textconv", "--no-renames",
                        "--no-color", "--no-indent-heuristic", "--src-prefix=a/", "--dst-prefix=b/",
                        "--unified=3", base, revision, "--")

    def checkout(self, candidate):
        require(candidate == self.candidate(candidate["commit"]), "wrong repository or candidate tree")
        require(self.git("rev-parse", "HEAD").decode().strip() == candidate["commit"],
                "checkout HEAD differs from candidate")
        index = self.git("ls-files", "-v", "-z")
        require(all(entry.startswith(b"H ") for entry in index.split(b"\0") if entry),
                "verification requires a complete, unmodified Git index")
        require(not self.git("-c", "core.fsmonitor=false", "status", "--porcelain=v1",
                             "--untracked-files=all", "--ignored=matching"),
                "verification requires a clean checkout, including ignored files")

    def implementation(self, candidate):
        require(self.candidate(candidate["commit"]) == candidate, "claimed tree or repository mismatch")
        patch = self.patch(self.baseline, candidate["commit"])
        before = self.substantive(self.baseline)
        after = self.substantive(candidate["commit"])
        require(after != before, "candidate contains no substantive implementation progress")
        return {"candidate": candidate, "baseline": self.baseline,
                "patch_sha256": sha(patch), "implementation_sha256": after}

    def verify_implementation(self, candidate, record, patch):
        require(record == self.implementation(candidate), "implementation record does not match Git")
        require(patch == self.patch(record["baseline"], candidate["commit"]), "unrelated implementation patch")

    def substantive(self, revision):
        """Hash executable content and build inputs, excluding prose and Python comments."""
        records = []
        for raw in self.git("ls-tree", "-r", "-z", self.commit(revision)).split(b"\0"):
            if not raw:
                continue
            metadata, name = raw.split(b"\t", 1)
            mode, kind, object_id = metadata.decode().split()
            path = name.decode()
            if kind != "blob" or not substantive_path(path):
                continue
            if path.endswith(".py") and mode != "120000":
                source = self.git("cat-file", "blob", object_id)
                try:
                    parsed = ast.parse(source)
                    for node in ast.walk(parsed):
                        if isinstance(node, (ast.Module, ast.ClassDef, ast.FunctionDef, ast.AsyncFunctionDef)):
                            if ast.get_docstring(node) is not None:
                                del node.body[0]
                    object_id = sha(ast.dump(parsed).encode())
                except SyntaxError:
                    pass  # An invalid implementation change still needs to fail source tests.
            records.append([path, mode, object_id])
        return sha(canonical(records))


def substantive_path(path):
    if path == "CMakeLists.txt" or path.endswith((".gradle", ".cmake", ".properties")):
        return True
    if path.startswith((".github/workflows/", ".github/scripts/")):
        return path.endswith((".yml", ".yaml", ".sh", ".py", ".java"))
    return path.startswith(("app/src/", "src/", "tests/", "tools/", "release/atomic/")) and path.endswith(
        (".py", ".sh", ".java", ".kt", ".cpp", ".c", ".hpp", ".h", ".xml"))


def environment():
    return {
        "platform": platform.platform(),
        "machine": platform.machine(),
        "python": platform.python_version(),
        "git": checked(["git", "--version"]).decode().strip(),
        "node": platform.node(),
        "cpu_count": len(os.sched_getaffinity(0)),
    }


def wait_for_test(process, timeout, watch):
    if watch is None:
        return process.wait(timeout=timeout)
    end = time.monotonic() + timeout
    while True:
        watch()
        remaining = end - time.monotonic()
        if remaining <= 0:
            raise subprocess.TimeoutExpired(process.args, timeout)
        try:
            exit_status = process.wait(timeout=min(1, remaining))
        except subprocess.TimeoutExpired:
            continue
        watch()
        return exit_status


def run_test(repository, candidate, scope, command, expected, output, timeout, *, context=None, budget=None, watch=None):
    repository.checkout(candidate)
    output = Path(output).resolve()
    require(not output.is_relative_to(repository.path), "store evidence outside the checkout")
    output.mkdir(parents=True, exist_ok=False)
    result_path = output / "results.json"
    argv = [sys.executable if command[0] == "python3" else command[0], *command[1:]]
    env = {key: os.environ[key] for key in ("PATH", "JAVA_HOME", "ANDROID_HOME", "ANDROID_SDK_ROOT",
           "HTTP_PROXY", "HTTPS_PROXY", "NO_PROXY", "http_proxy", "https_proxy", "no_proxy",
           "SSL_CERT_FILE", "SSL_CERT_DIR", "HOST_VERIFICATION_DEPS_DIR", "PREFERANS_JNI_HEADERS", "GRADLE_USER_HOME")
           if key in os.environ}
    env.update(PYTHONDONTWRITEBYTECODE="1", LC_ALL="C.UTF-8", TZ="UTC", ATOMIC_SCOPE=scope,
               ATOMIC_REPORT_PATH=str(result_path), ATOMIC_EVIDENCE_DIR=str(output))
    if context is not None:
        context = Path(context).resolve()
        require(context.is_file() and not context.is_relative_to(repository.path),
                "scope context must be a file outside the source checkout")
        atomic_write(output / "context.json", context.read_bytes())
        env["ATOMIC_CONTEXT"] = str(output / "context.json")
    if budget is not None:
        write_json(output / "authorization.json", budget)
    started = time.time_ns()
    started_monotonic = time.monotonic_ns()
    usage_before = resource.getrusage(resource.RUSAGE_CHILDREN)
    identity = environment()
    if watch is not None:
        watch()
    with (output / "stdout.log").open("xb") as log, (output / "stderr.log").open("xb") as errors:
        try:
            process = subprocess.Popen(argv, cwd=repository.path, env=env,
                                       stdout=log, stderr=errors, start_new_session=True)
        except OSError as exc:
            log.write(f"test process unavailable: {exc}\n".encode())
            exit_code = 127
        else:
            process_id = {"pid": process.pid, "process_birth": process_start(process.pid),
                          "started_ns": started, "timeout_seconds": timeout}
            try:
                write_json(output / "process.json", {**process_id, "status": "running"})
                exit_code = wait_for_test(process, timeout, watch)
                state = "success" if exit_code == 0 else "process-timeout" if exit_code == 124 else "process-failed"
            except (subprocess.TimeoutExpired, Rejected, OSError, KeyError, TypeError) as exc:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()
                timed_out = isinstance(exc, subprocess.TimeoutExpired)
                errors.write(b"test execution exceeded its time budget\n" if timed_out else
                             f"authorized supervision failed: {exc}\n".encode())
                exit_code, state = (124, "process-timeout") if timed_out else (125, "supervision-failed")
            write_json(output / "process.json", {**process_id, "exit_status": exit_code, "status": state})
    usage_after = resource.getrusage(resource.RUSAGE_CHILDREN)
    result = {
        "version": 1, "candidate": candidate, "scope": scope, "command": command, "argv": argv,
        "inventory": sorted(expected), "environment": identity, "exit_status": exit_code,
        "started_ns": started, "elapsed_ns": time.monotonic_ns() - started_monotonic,
        "resources": {"user_us": round((usage_after.ru_utime - usage_before.ru_utime) * 1_000_000),
                      "system_us": round((usage_after.ru_stime - usage_before.ru_stime) * 1_000_000),
                      "child_high_water_kib": usage_after.ru_maxrss},
        "artifacts": [reference(output, path.relative_to(output).as_posix())
                      for path in sorted(output.rglob("*")) if path.is_file() and not path.is_symlink()],
    }
    write_json(output / "execution.json", result)
    repository.checkout(candidate)
    return result


def verify_execution(root, record, candidate, scope, command, expected, *, require_pass=True):
    fields(record, "version candidate scope command argv inventory environment exit_status started_ns elapsed_ns resources artifacts",
           "execution record")
    require(type(record["version"]) is int and record["version"] == 1, "unsupported execution version")
    require(record["candidate"] == candidate and record["scope"] == scope,
            "stale or unrelated execution evidence")
    require(record["command"] == command and record["inventory"] == sorted(expected),
            "test command or inventory mismatch")
    argv = record["argv"]
    require(isinstance(argv, list) and argv and all(isinstance(part, str) and part for part in argv)
            and argv[1:] == command[1:] and (argv[0] == command[0]
            or (command[0] == "python3" and Path(argv[0]).name.startswith("python3"))),
            "actual execution argv differs from test plan")
    info = record["environment"]
    fields(info, "platform machine python git node cpu_count", "execution environment")
    require(all(isinstance(info[k], str) and info[k] for k in ("platform", "machine", "python", "git", "node"))
            and type(info["cpu_count"]) is int and info["cpu_count"] > 0, "missing execution environment")
    require(type(record["exit_status"]) is int and type(record["started_ns"]) is int
            and type(record["elapsed_ns"]) is int and record["started_ns"] > 0 and record["elapsed_ns"] >= 0,
            "invalid execution timing or status")
    fields(record["resources"], "user_us system_us child_high_water_kib", "resource consumption")
    require(all(type(value) is int and value >= 0 for value in record["resources"].values()),
            "invalid execution resource observations")
    require(isinstance(record["artifacts"], list), "invalid execution artifact inventory")
    artifacts = {}
    for item in record["artifacts"]:
        path = verified_file(root, item)
        require(item["path"] not in artifacts, "duplicate execution artifact")
        artifacts[item["path"]] = path
    require("stdout.log" in artifacts and "results.json" in artifacts, "execution log or result missing")
    report = read_json(artifacts["results.json"])
    fields(report, "version tests", "test report")
    require(type(report["version"]) is int and report["version"] == 1, "unsupported report version")
    require(isinstance(report["tests"], dict) and set(report["tests"]) == set(expected), "incomplete test report")
    for result in report["tests"].values():
        fields(result, "status details", "test result")
        require(result["status"] in ("pass", "fail", "skip") and isinstance(result["details"], list)
                and result["details"] and all(isinstance(x, str) and x for x in result["details"]),
                "missing individual execution outcomes")
    if require_pass:
        require(record["exit_status"] == 0 and all(x["status"] == "pass" for x in report["tests"].values()),
                "verification failed or tests were skipped")
    return report


class Trust:
    """An independently provisioned set of public keys. Keys are never read from evidence."""
    def __init__(self, document):
        fields(document, "version contract_sha256 keys test_sources", "trust policy")
        require(document["version"] == 1 and digest(document["contract_sha256"]), "invalid trust policy")
        require(isinstance(document["keys"], dict), "invalid trust keys")
        self.contract_sha256 = document["contract_sha256"]
        self.keys = document["keys"]
        self.test_sources = document["test_sources"]
        require(isinstance(self.test_sources, dict) and all(isinstance(k, str) and digest(v)
                for k, v in self.test_sources.items()), "invalid independently pinned test implementations")
        material = set()
        for key in self.keys.values():
            fields(key, "role public_key", "trust key")
            require(isinstance(key["role"], str) and isinstance(key["public_key"], str), "invalid public key")
            der = self.public_der(key["public_key"])
            require(der.startswith(bytes.fromhex("302a300506032b6570032100")) and len(der) == 44,
                    "Ed25519 public key required")
            require(der not in material, "a public key may have only one trusted identity")
            material.add(der)

    @staticmethod
    def public_der(pem):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "public.pem"
            atomic_write(path, pem.encode())
            return checked(["openssl", "pkey", "-pubin", "-in", str(path), "-outform", "DER"])

    def verify(self, envelope, role):
        fields(envelope, "version key_id payload signature", "attestation")
        require(type(envelope["version"]) is int and envelope["version"] == 1, "unsupported attestation version")
        key_id = envelope["key_id"]
        key = self.keys.get(key_id) if isinstance(key_id, str) else None
        require(key is not None and key["role"] == role, f"untrusted attestation role: {role}")
        try:
            signature = base64.b64decode(envelope["signature"], validate=True)
        except (ValueError, TypeError) as exc:
            raise Rejected("malformed evidence signature") from exc
        require(len(signature) == 64, "invalid evidence signature length")
        message = canonical({"version": 1, "key_id": key_id, "payload": envelope["payload"]})
        with tempfile.TemporaryDirectory() as work:
            public, data, sig = (Path(work) / name for name in ("public.pem", "payload", "signature"))
            for path, content in ((public, key["public_key"].encode()), (data, message), (sig, signature)):
                atomic_write(path, content)
            try:
                checked(["openssl", "pkeyutl", "-verify", "-pubin", "-inkey", str(public),
                         "-rawin", "-in", str(data), "-sigfile", str(sig)])
            except Rejected as exc:
                raise Rejected("invalid evidence signature") from exc
        return envelope["payload"]
