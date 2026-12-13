"""Offline-first dependency cache with pinned bytes and finite acquisition."""
from datetime import datetime, timezone
from email.utils import parsedate_to_datetime
from pathlib import Path
import os
import re
import subprocess
import tempfile
import time
from urllib.parse import urlsplit
from xml.etree import ElementTree
from zipfile import ZipFile

from .common import Rejected, Unavailable, atomic_write, digest, file_sha, lock, path_in, require, sha, sync_dir


TRANSIENT_CODES = {408, 425, 429, 500, 502, 503, 504}
TRANSIENT_CURL = {5, 6, 7, 18, 28, 52, 55, 56}


def checksums(path):
    result = {}
    for line in Path(path).read_text().splitlines():
        value, sep, name = line.partition("  ")
        require(sep and digest(value) and name and name not in result, "malformed dependency checksum inventory")
        result[name] = value
    require(result, "empty dependency inventory")
    return result


def sources(path):
    result = {}
    for line in Path(path).read_text().splitlines():
        name, sep, url = line.partition("\t")
        require(sep and name and name not in result, "malformed dependency source inventory")
        result[name] = url
    return result


def validate_cache(root, inventory):
    for name, value in inventory.items():
        path = path_in(root, name)
        require(path.is_file() and file_sha(path) == value, f"missing or corrupt cached dependency: {name}")
    return sorted(inventory)


def retry_after(text):
    values = re.findall(r"^Retry-After:\s*([^\r\n]+)", text, re.IGNORECASE | re.MULTILINE)
    if not values:
        return 0
    value = values[-1].strip()
    if value.isascii() and value.isdigit():
        return int(value)
    try:
        retry = parsedate_to_datetime(value)
        if retry.tzinfo is None:
            retry = retry.replace(tzinfo=timezone.utc)
        return max(0, (retry - datetime.now(timezone.utc)).total_seconds())
    except (ValueError, OverflowError):
        return 0


class Cache:
    def __init__(self, root, *, attempts=3, timeout=45, max_delay=15, allow_loopback=False, deadline=None):
        require(type(attempts) is int and 1 <= attempts <= 4 and type(timeout) is int and 1 <= timeout <= 120
                and type(max_delay) is int and 0 <= max_delay <= 60, "invalid dependency retry policy")
        self.root = Path(root).resolve()
        self.attempts, self.timeout, self.max_delay = attempts, timeout, max_delay
        self.allow_loopback, self.deadline = allow_loopback, deadline

    def get(self, name, value, url, *, online=False, report=print):
        require(digest(value), "dependency must have a pinned SHA-256")
        path = path_in(self.root, name)
        path.parent.mkdir(parents=True, exist_ok=True)
        with lock(path.with_name(path.name + ".lock")):
            if path.is_file() and file_sha(path) == value:
                report(f"{name}: verified cache hit {value}")
                return path
            if not online:
                raise Unavailable(f"offline cache unavailable or corrupt: {name}; provide the pinned dependency")
            self.fetch(path, name, value, url, report)
        return path

    def fetch(self, path, name, value, url, report):
        parsed = urlsplit(url)
        loopback = self.allow_loopback and parsed.scheme == "http" and parsed.hostname == "127.0.0.1"
        require((parsed.scheme == "https" or loopback) and parsed.hostname and not parsed.username
                and not parsed.password and not parsed.fragment, "invalid dependency origin")
        with tempfile.TemporaryDirectory(prefix=".download-", dir=path.parent) as scratch:
            body, headers = Path(scratch) / "body", Path(scratch) / "headers"
            for attempt in range(1, self.attempts + 1):
                headers.unlink(missing_ok=True)
                remaining = self.timeout if self.deadline is None else self.deadline - time.monotonic()
                if remaining <= 1:
                    raise Unavailable(f"dependency acquisition budget exhausted before {name}")
                protocol = "=http" if loopback else "=https"
                process = subprocess.run(
                    ["curl", "--silent", "--show-error", "--location", "--max-redirs", "3",
                     "--proto", protocol, "--proto-redir", protocol, "--connect-timeout", "10",
                     "--max-time", str(min(self.timeout, int(remaining))), "--max-filesize", str(512 * 1024**2),
                     "--dump-header", str(headers), "--output", str(body), "--write-out", "%{http_code}", "--", url],
                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
                )
                status = int(process.stdout) if process.stdout.isdigit() else 0
                report(f"{name}: acquisition attempt {attempt}/{self.attempts}, HTTP {status}, curl {process.returncode}")
                if process.returncode == 0 and status == 200:
                    require(file_sha(body) == value, f"dependency SHA-256 mismatch: {name}")
                    with body.open("rb") as stream:
                        os.fsync(stream.fileno())
                    body.replace(path)
                    sync_dir(path.parent)
                    return
                if status not in TRANSIENT_CODES and process.returncode not in TRANSIENT_CURL:
                    raise Unavailable(f"dependency acquisition refused: {name}; HTTP {status}, curl {process.returncode}")
                if attempt < self.attempts:
                    delay = max(min(2 ** (attempt - 1), self.max_delay),
                                retry_after(headers.read_text(errors="replace")) if headers.exists() else 0)
                    if delay > self.max_delay or (self.deadline is not None and time.monotonic() + delay >= self.deadline):
                        raise Unavailable(f"dependency retry deferred: {name}; Retry-After {delay:g}s exceeds the budget")
                    time.sleep(delay)
            raise Unavailable(f"dependency retries exhausted: {name}; {self.attempts} attempts, HTTP {status}, "
                              f"curl {process.returncode}; prime the cache from a verified mirror")


def prepare_host(checkout, root, *, online=False, report=print, deadline=None):
    harness = Path(checkout) / "tests/host-verification"
    inventory = checksums(harness / "dependencies.sha256")
    urls = sources(harness / "dependency-downloads.tsv")
    derived = {name: name[:-4] + ".aar" for name in inventory if name.endswith(".jar")
               and name[:-4] + ".aar" in inventory}
    require(urls.keys() == inventory.keys() - derived.keys(), "dependency URLs and pinned inventory differ")
    cache = Cache(root, deadline=deadline)
    for name, url in urls.items():
        cache.get(name, inventory[name], url, online=online, report=report)
    for name, archive in derived.items():
        target = path_in(root, name)
        with lock(target.with_name(target.name + ".lock")):
            if target.is_file() and file_sha(target) == inventory[name]:
                continue
            with ZipFile(path_in(root, archive)) as bundle:
                data = bundle.read("classes.jar")
            require(sha(data) == inventory[name], f"derived runtime SHA-256 mismatch: {name}")
            atomic_write(target, data)
    return validate_cache(root, inventory)


def verify_gradle_cache(cache, metadata, metadata_sha):
    """Validate a preprovisioned, scope-specific cache against strict Gradle SHA-256 metadata."""
    require(digest(metadata_sha) and file_sha(metadata) == metadata_sha, "Android verification metadata SHA-256 mismatch")
    root = ElementTree.parse(metadata).getroot()
    ns = {"m": root.tag.partition("}")[0].removeprefix("{")}
    checks = root.find("m:configuration", ns)
    require(checks is not None, "Gradle verification metadata is missing configuration")
    require({x.tag.split("}")[-1]: x.text for x in checks} ==
            {"verify-metadata": "true", "verify-signatures": "false"},
            "Gradle metadata must verify metadata using pinned hashes without trust exceptions")
    require(not any(x.tag.split("}")[-1] in {"trusted-artifacts", "trusted-keys", "ignored-keys", "trust"}
                    for x in root.iter()), "Gradle metadata contains trust bypasses")
    base = Path(cache).resolve() / "caches/modules-2/files-2.1"
    inventory = {}
    for component in root.findall("m:components/m:component", ns):
        identity = tuple(component.get(name) for name in ("group", "name", "version"))
        require(all(name and re.fullmatch(r"[a-zA-Z0-9_.+\-]+", name) and name not in (".", "..")
                    for name in identity), "invalid Gradle component coordinate")
        for artifact in component:
            name = artifact.get("name")
            require(name and re.fullmatch(r"[a-zA-Z0-9_.+\-]+", name) and name not in (".", ".."),
                    "invalid Gradle artifact name")
            allowed = {entry.get("value") for entry in artifact if entry.tag.split("}")[-1] == "sha256"}
            require(allowed and all(digest(x) for x in allowed), "Gradle artifact is missing pinned digests")
            require((*identity, name) not in inventory, "duplicate Gradle artifact")
            inventory[(*identity, name)] = allowed
    require(inventory and base.is_dir(), "Android dependency cache or pinned inventory is missing")
    observed = set()
    for path in base.rglob("*"):
        require(not path.is_symlink(), "indirect Gradle cache entry")
        if path.is_file():
            parts = path.relative_to(base).parts
            require(len(parts) == 5, "invalid Gradle cache layout")
            entry = (*parts[:3], parts[4])
            require(file_sha(path) in inventory.get(entry, ()), f"unverified Android dependency: {'/'.join(parts)}")
            observed.add(entry)
    require(observed == inventory.keys(), "Gradle cache is missing pinned artifacts")
    return sorted("/".join(parts) for parts in observed)
