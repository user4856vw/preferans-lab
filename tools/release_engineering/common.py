"""Small, strict primitives shared by the release controller and verifier."""
import contextlib
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


class Rejected(ValueError):
    """Invalid or inconsistent engineering input."""


class Unavailable(Rejected):
    """The execution environment cannot perform an authorized operation."""


def require(condition, message):
    if not condition:
        raise Rejected(message)


def canonical(data):
    return json.dumps(data, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate JSON key {key}")
        result[key] = value
    return result


def read_json(path):
    try:
        return json.loads(Path(path).read_bytes(), object_pairs_hook=unique_object,
                          parse_constant=lambda value: require(False, f"invalid JSON number {value}"))
    except (OSError, ValueError) as exc:
        raise Rejected(f"invalid or unavailable JSON {path}: {exc}") from exc


def sha(data):
    return hashlib.sha256(data).hexdigest()


def file_sha(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def digest(value):
    return isinstance(value, str) and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def oid(value):
    return isinstance(value, str) and re.fullmatch(r"[a-f0-9]{40}", value) is not None


def fields(record, names, context):
    require(isinstance(record, dict) and record.keys() == set(names.split()), f"invalid {context} fields")


def path_in(root, name):
    require(isinstance(name, str) and name and "\\" not in name, "invalid artifact path")
    path = Path(name)
    root = Path(root).resolve()
    target = root / path
    require(not path.is_absolute() and ".." not in path.parts and path.as_posix() == name,
            f"unsafe path {name}")
    require(target.resolve() == target and target.is_relative_to(root), f"indirect path {name}")
    return target


def sync_dir(path):
    descriptor = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(descriptor)
    finally:
        os.close(descriptor)


def atomic_write(path, data, *, before_replace=None):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, name = tempfile.mkstemp(prefix=".pending-", dir=path.parent)
    try:
        with os.fdopen(descriptor, "wb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        if before_replace is not None:
            before_replace()
        os.replace(name, path)
        sync_dir(path.parent)
    finally:
        Path(name).unlink(missing_ok=True)


def write_json(path, data, *, before_replace=None):
    atomic_write(path, canonical(data) + b"\n", before_replace=before_replace)


@contextlib.contextmanager
def lock(path, *, nonblocking=False):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a+b") as stream:
        try:
            fcntl.flock(stream, fcntl.LOCK_EX | (fcntl.LOCK_NB if nonblocking else 0))
        except BlockingIOError as exc:
            raise Rejected(f"operation already in progress: {path.name}") from exc
        yield


def checked(argv, *, cwd=None, timeout=30, env=None):
    try:
        result = subprocess.run(argv, cwd=cwd, env=env, capture_output=True, timeout=timeout, check=False)
    except (FileNotFoundError, subprocess.TimeoutExpired) as exc:
        raise Unavailable(f"{argv[0]} unavailable or timed out: {exc}") from exc
    if result.returncode:
        message = (result.stdout + b"\n" + result.stderr).decode(errors="replace").strip()
        raise Rejected(f"{argv[0]} exited {result.returncode}: {message[-2000:]}")
    return result.stdout


def reference(root, name):
    target = path_in(root, name)
    require(target.is_file(), f"missing result artifact: {name}")
    return {"path": name, "sha256": file_sha(target), "size": target.stat().st_size}


def verified_file(root, item):
    fields(item, "path sha256 size", "artifact reference")
    require(digest(item["sha256"]) and type(item["size"]) is int and item["size"] >= 0,
            "invalid artifact digest or size")
    require(reference(root, item["path"]) == item, f"substituted artifact: {item['path']}")
    return path_in(root, item["path"])
