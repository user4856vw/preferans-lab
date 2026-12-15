"""Private byte storage and retrieval for hosted evidence. Git only carries digests."""
import math
import os
from pathlib import Path
import re
import shutil
import signal
import stat
import subprocess
import tarfile
import tempfile
import time

from .common import Rejected, canonical, digest, fields, file_sha, path_in, require, sha
from .hosted_journal import JournalCampaign, decode

MAX_RECEIPT_BYTES = 65536
MAX_MEMBERS = 10000


class PinnedService:
    """An operator-provisioned executable supplies narrow journal and binary-storage operations."""
    def __init__(self, executable, expected_sha, deadline, watch):
        self.executable, self.expected_sha = Path(executable), expected_sha
        self.deadline, self.watch = deadline, watch

    def call(self, operation, /, **request):
        self.watch()
        require(self.executable.is_file() and os.access(self.executable, os.X_OK)
                and file_sha(self.executable) == self.expected_sha, "private service executable differs from the permit")
        timeout = min(180 if operation in {"get", "put-once"} else 15, self.deadline - int(time.time()))
        require(timeout > 0, "private service deadline exhausted")
        # Bound regular-file output for the broker and its descendants, including downloads.
        max_bytes = max(MAX_RECEIPT_BYTES, int(request.get("byte_size", 0)))
        argv = ["prlimit", f"--fsize={max_bytes}:{max_bytes}", "--", str(self.executable), operation]
        env = {key: os.environ[key] for key in ("PATH", "HOME", "TMPDIR", "RUNNER_TEMP") if key in os.environ}
        end = time.monotonic() + timeout
        try:
            with tempfile.TemporaryFile() as args, tempfile.TemporaryFile() as response:
                args.write(canonical(request))
                args.seek(0)
                with subprocess.Popen(argv, stdin=args, stdout=response, stderr=subprocess.DEVNULL,
                                      env=env, start_new_session=True) as process:
                    try:
                        while process.poll() is None:
                            self.watch()
                            wait = end - time.monotonic()
                            require(wait > 0, f"private service {operation} timed out")
                            try:
                                process.wait(timeout=min(wait, 1))
                            except subprocess.TimeoutExpired:
                                continue
                    except (OSError, Rejected, KeyError, TypeError):
                        try:
                            os.killpg(process.pid, signal.SIGKILL)
                        except ProcessLookupError:
                            pass
                        process.wait()
                        raise
                    require(process.returncode == 0, f"private service could not perform {operation} ({process.returncode})")
                response.seek(0)
                raw = response.read(MAX_RECEIPT_BYTES + 1)
            require(len(raw) <= MAX_RECEIPT_BYTES, "oversized private service response")
            self.watch()
            return decode(raw)
        except OSError as exc:
            raise Rejected(f"private service unavailable for {operation}") from exc


def pack(source, archive, limit):
    files = sorted(source.rglob("*"))
    require(len(files) <= MAX_MEMBERS, "too many private evidence paths")
    content_bytes = 0
    with tarfile.open(archive, "w", format=tarfile.PAX_FORMAT) as tar:
        for path in files:
            mode = path.lstat().st_mode
            if stat.S_ISDIR(mode):
                continue
            require(stat.S_ISREG(mode), "private evidence may contain only regular files")
            relative = path.relative_to(source).as_posix()
            info = tarfile.TarInfo(relative)
            info.mode, info.size = 0o600, path.stat().st_size
            content_bytes += math.ceil(info.size / 512) * 512 + len(info.tobuf(format=tarfile.PAX_FORMAT))
            require(content_bytes + tarfile.RECORDSIZE + 1024 <= limit, "private evidence exceeds its byte budget")
            with path.open("rb") as content:
                tar.addfile(info, content)
    require(0 < archive.stat().st_size <= limit, "private evidence exceeds its byte budget")


def unpack(archive, destination, limit):
    destination.mkdir(mode=0o700)
    names = set()
    content_bytes = 0
    with tarfile.open(archive, "r:") as tar:
        for item in tar:
            require(item.isreg() and not item.issparse() and item.name not in names and len(names) < MAX_MEMBERS,
                    "unsafe or repeated private evidence member")
            names.add(item.name)
            content_bytes += item.size
            require(0 <= item.size <= content_bytes <= limit, "private evidence expansion exceeds its budget")
            path = path_in(destination, item.name)
            path.parent.mkdir(parents=True, exist_ok=True)
            with tar.extractfile(item) as source, path.open("xb") as target:
                shutil.copyfileobj(source, target)


class PrivateEvidence:
    def __init__(self, service, trust, binding, store, limit):
        self.service, self.trust, self.binding, self.store, self.limit = service, trust, binding, store, limit

    def transfer_id(self, identity):
        return sha(canonical({**self.binding, "identity": identity, "operation": "store-result"}))

    def validate(self, envelope, expected):
        manifest = self.trust.verify(envelope, "hosted-evidence-writer")
        fields(manifest, "version binding identity store file_id byte_size sha256 execution_sha256 operation", "private evidence")
        JournalCampaign.validate_identity(manifest["identity"])
        require(type(manifest["version"]) is int and manifest["version"] == 1
                and manifest["binding"] == self.binding and manifest["store"] == self.store
                and isinstance(manifest["file_id"], str) and re.fullmatch(r"[A-Za-z0-9_-]{1,256}", manifest["file_id"])
                and type(manifest["byte_size"]) is int and 0 < manifest["byte_size"] <= self.limit
                and digest(manifest["sha256"]) and digest(manifest["execution_sha256"])
                and manifest["operation"] == self.transfer_id(manifest["identity"])
                and all(manifest.get(key) == value for key, value in expected.items()),
                "invalid or substituted private evidence manifest")
        return manifest

    def retrieve(self, manifest, path):
        locator = {key: manifest[key] for key in ("file_id", "byte_size", "sha256")}
        answer = self.service.call("get", store=self.store, path=str(path), **locator)
        require(answer == locator and path.is_file() and not path.is_symlink()
                and path.stat().st_size == locator["byte_size"] and file_sha(path) == locator["sha256"],
                "private evidence readback differs from its exact locator and bytes")

    def store_result(self, location, identity, execution_sha, scratch, verify):
        require(file_sha(location / "execution.json") == execution_sha, "scope bytes differ from execution digest")
        with tempfile.TemporaryDirectory(prefix="private-evidence-", dir=scratch) as directory:
            work = Path(directory)
            archive = work / "evidence.tar"
            pack(location, archive, self.limit)
            expected = {"binding": self.binding, "identity": identity, "execution_sha256": execution_sha,
                        "store": self.store, "byte_size": archive.stat().st_size, "sha256": file_sha(archive),
                        "operation": self.transfer_id(identity)}
            require(shutil.disk_usage(scratch).free >= 2 * expected["byte_size"], "private readback workspace is full")
            response = self.service.call("put-once", path=str(archive), **expected)
            fields(response, "file_id", "new private object locator")
            expected.update(response)
            envelope = self.service.call("attest", manifest={"version": 1, **expected})
            manifest = self.validate(envelope, expected)
            archive.unlink()
            self.retrieve(manifest, archive)
            restored = work / "readback"
            unpack(archive, restored, self.limit)
            verify(restored, execution_sha)
            key = sha(canonical(envelope))
            require(self.service.call("index", store=self.store, key=key, envelope=envelope) == {"indexed": key},
                    "private evidence locator was not indexed")
            require(sha(canonical(self.service.call("resolve", store=self.store, key=key))) == key,
                    "failed to recover the exact private locator")
            return key

    def revalidate(self, key, identity, execution_sha, scratch, verify):
        require(digest(key), "invalid private manifest reference")
        envelope = self.service.call("resolve", store=self.store, key=key)
        require(sha(canonical(envelope)) == key, "substituted private evidence locator")
        manifest = self.validate(envelope, {"identity": identity, "execution_sha256": execution_sha})
        with tempfile.TemporaryDirectory(prefix="private-readback-", dir=scratch) as directory:
            work = Path(directory)
            archive = work / "evidence.tar"
            self.retrieve(manifest, archive)
            restored = work / "readback"
            unpack(archive, restored, self.limit)
            verify(restored, execution_sha)
