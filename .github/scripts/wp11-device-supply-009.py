"""Materialize the reviewed device-candidate supply in runner-local scratch."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import tarfile
import tempfile
from urllib.parse import urlsplit
from urllib.request import Request, urlopen
from xml.etree import ElementTree
import zipfile

from tools.release_engineering.common import Rejected, checked, digest, fields, file_sha, read_json, require, write_json
from tools.release_engineering.dependencies import verify_gradle_cache
from tools.release_engineering.evidence import Repository

LAYOUT = {
    "android-platform": "sdk/platforms/android-35",
    "build-tools": "sdk/build-tools/35.0.0",
    "build-tools-agp": "sdk/build-tools/34.0.0",
    "cmake": "sdk/cmake/3.22.1",
    "ndk": "sdk/ndk/27.2.12479018",
    "commandline-tools": "sdk/cmdline-tools/19.0",
    "platform-tools": "sdk/platform-tools",
    "emulator": "sdk/emulator",
    "system-image": "sdk/system-images/android-35/google_apis/x86_64",
    "gradle": "gradle",
    "jdk": "jdk",
}
LIMIT_BYTES = 4 * 1024**3
MAX_GENERATED_XML = 64 * 1024
SDK_METADATA_ROOTS = {
    "{http://schemas.android.com/repository/android/common/01}repository",
    "{http://schemas.android.com/repository/android/common/02}repository",
}
SUPPLY_PATH = re.compile(r"(?:sdk|jdk|gradle)/[A-Za-z0-9._+/-]{1,140}")
PRIVATE_PATH = re.compile(r"token|secret|password|credential|keystore|private|signed[-_]?url", re.IGNORECASE)
REQUIRED_FILES = {
    "jdk/release", "jdk/bin/java", "gradle/bin/gradle", "gradle/lib/gradle-launcher-8.9.jar",
    "sdk/cmdline-tools/19.0/bin/avdmanager", "sdk/platform-tools/adb", "sdk/platforms/android-35/android.jar",
    "sdk/build-tools/35.0.0/apksigner", "sdk/build-tools/35.0.0/aapt", "sdk/ndk/27.2.12479018/source.properties",
    "sdk/cmake/3.22.1/bin/cmake", "sdk/emulator/emulator", "sdk/system-images/android-35/google_apis/x86_64/system.img",
}


class AdmissionRejected(Rejected):
    def __init__(self, check, changes=None, private_detail=None):
        super().__init__(private_detail or f"reviewed supply check failed: {check}")
        self.receipt = {"check": check, "changes": changes}


def publisher_url(entry):
    url = urlsplit(entry["url"])
    require(url.scheme == "https" and not url.query and not url.fragment, "invalid publisher archive URL")
    if entry["id"] == "gradle":
        return url.netloc == "downloads.gradle.org" and url.path == "/distributions/gradle-8.9-bin.zip"
    if entry["id"] == "jdk":
        return url.netloc == "github.com" and url.path.startswith("/adoptium/temurin17-binaries/releases/download/")
    return url.netloc == "dl.google.com" and url.path.startswith("/android/repository/")


def load_inputs(lock_file, source, metadata, init_script):
    lock = read_json(lock_file)
    fields(lock, "version product build_inputs archives gradle_metadata_sha256 maven_inputs_sha256 resolver_sha256",
           "Android supply lock")
    repository = Repository(source)
    candidate = repository.candidate(lock["product"]["commit"])
    repository.checkout(candidate)
    require(type(lock["version"]) is int and lock["version"] == 1 and candidate == lock["product"],
            "Android supply lock is for another product or version")
    require(set(lock["build_inputs"]) == {"app/build.gradle", "build.gradle", "gradle.properties", "settings.gradle",
                                        "CMakeLists.txt"}
            and all(file_sha(source / path) == sha for path, sha in lock["build_inputs"].items()),
            "the product build inputs differ from the pinned Gradle supply")
    require(digest(lock["gradle_metadata_sha256"]) and file_sha(metadata) == lock["gradle_metadata_sha256"]
            and digest(lock["resolver_sha256"]) and file_sha(init_script) == lock["resolver_sha256"],
            "locked Gradle metadata or dependency resolver has changed")
    require(isinstance(lock["archives"], list) and len(lock["archives"]) == len(LAYOUT),
            "Android supply archive steps incomplete")
    require({entry["id"] for entry in lock["archives"]} == set(LAYOUT), "missing or duplicate Android input")
    for entry in lock["archives"]:
        fields(entry, "id package revision install url size sha256 publisher_sha1 prefix", "publisher archive")
        require(entry["install"] == LAYOUT[entry["id"]] and publisher_url(entry)
                and type(entry["size"]) is int and 0 < entry["size"] <= LIMIT_BYTES and digest(entry["sha256"])
                and (entry["publisher_sha1"] is None or re.fullmatch(r"[a-f0-9]{40}", entry["publisher_sha1"]))
                and (entry["prefix"] == "" or re.fullmatch(r"[A-Za-z0-9_.+-]+", entry["prefix"])),
                f"unapproved package or missing verified digest: {entry['id']}")
    require(sum(row["size"] for row in lock["archives"]) <= LIMIT_BYTES, "Android input size budget exceeded")
    index = lock_file.with_name("maven-inputs.tsv")
    require(digest(lock["maven_inputs_sha256"]) and file_sha(index) == lock["maven_inputs_sha256"],
            "publisher Maven input index differs from the reviewed lock")
    return lock


def download(entry, destination):
    expected_sha1 = entry["publisher_sha1"]
    sha256, sha1 = hashlib.sha256(), hashlib.sha1()
    count = 0
    request = Request(entry["url"], headers={"User-Agent": "Preferans-Lab-reviewed-device-supply"})
    with urlopen(request, timeout=35) as stream, destination.open("xb") as output:
        redirect = urlsplit(stream.geturl())
        require(redirect.scheme == "https", "publisher redirected outside HTTPS")
        while data := stream.read(1024**2):
            count += len(data)
            require(count <= entry["size"], "publisher returned excess data")
            sha256.update(data)
            sha1.update(data)
            output.write(data)
    require(count == entry["size"] and sha256.hexdigest() == entry["sha256"]
            and (expected_sha1 is None or sha1.hexdigest() == expected_sha1),
            f"publisher bytes differ from pin: {entry['id']}")


def member_path(name, root):
    path = PurePosixPath(name)
    require(name and path.parts and not path.is_absolute() and ".." not in path.parts and "\\" not in name
            and path.as_posix() == name.rstrip("/"), "unexpected archive member path")
    target = root.joinpath(*path.parts)
    require(target.resolve().is_relative_to(root), "archive member redirects outside its scratch")
    return target


def unpack_zip(archive, root):
    symlinks = []
    claimed = set()
    with zipfile.ZipFile(archive) as bundle:
        for item in bundle.infolist():
            path = member_path(item.filename, root)
            require(path not in claimed, "duplicate ZIP member")
            claimed.add(path)
            mode = item.external_attr >> 16
            if item.is_dir():
                path.mkdir(parents=True, exist_ok=True)
            elif stat.S_ISLNK(mode):
                link = bundle.read(item).decode()
                require(link and not PurePosixPath(link).is_absolute() and "\\" not in link
                        and (path.parent / link).resolve().is_relative_to(root), "unsafe publisher symlink")
                symlinks.append((path, link))
            else:
                require(stat.S_IFMT(mode) in (0, stat.S_IFREG), "unsupported publisher ZIP type")
                path.parent.mkdir(parents=True, exist_ok=True)
                with bundle.open(item) as source, path.open("xb") as target:
                    shutil.copyfileobj(source, target)
                path.chmod(0o700 if mode & 0o111 else 0o600)
    for path, target in symlinks:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.symlink_to(target)


def install(entry, root):
    with tempfile.TemporaryDirectory(prefix="wp11-download-", dir=root) as workspace:
        stage = Path(workspace)
        archive, unpacked = stage / "publisher-archive", stage / "unpacked"
        unpacked.mkdir()
        try:
            download(entry, archive)
        except OSError as error:
            # Endpoint response may carry a public time-limited redirect. Publish only its status.
            raise RuntimeError(f"input {entry['id']}: publisher download failed, "
                               f"status {getattr(error, 'code', 'transport-error')}") from None
        if entry["id"] == "jdk":
            with tarfile.open(archive, "r:gz") as bundle:
                bundle.extractall(unpacked, filter="data")
        else:
            unpack_zip(archive, unpacked)
        payload = unpacked / entry["prefix"]
        require(payload.is_dir() and (not entry["prefix"] or list(unpacked.iterdir()) == [payload]),
                f"publisher root directory differs: {entry['id']}")
        target = root / entry["install"]
        target.parent.mkdir(parents=True, exist_ok=True)
        payload.rename(target)
    print(f"WP11_ARCHIVE_VERIFIED {entry['id']} {entry['size']} {entry['sha256']}", flush=True)


def maven_inputs(index):
    origin = ("https://dl.google.com/dl/android/maven2/", "https://maven-central.storage-download.googleapis.com/maven2/")
    rows = {}
    for line in index.read_text().splitlines():
        group, module, version, name, value, size, url = line.split("\t")
        require(all(re.fullmatch(r"[a-zA-Z0-9_.+\\-]+", part) and part not in (".", "..")
                    for part in (group, module, version, name)) and all(group.split("."))
                and digest(value) and size.isdecimal() and 0 < int(size) <= 128 * 1024**2,
                "invalid Maven publisher record")
        relative = "/".join((*group.split("."), module, version, name))
        require(relative not in rows and url in {base + relative for base in origin},
                "duplicate or unauthorized Maven origin")
        rows[relative] = {"id": relative, "url": url, "size": int(size), "sha256": value, "publisher_sha1": None,
                          "seal": Path(group, module, version, value, name)}
    require(rows and sum(row["size"] for row in rows.values()) <= 512 * 1024**2, "Maven input size budget exceeded")
    return rows


def materialize_maven(state, rows, fetch=download):
    sealed = state / "module-seal/caches/modules-2/files-2.1"
    mirror = state / "maven"
    sealed.mkdir(parents=True)
    mirror.mkdir()

    def store(row):
        path = sealed / row["seal"]
        path.parent.mkdir(exist_ok=True, parents=True)
        try:
            fetch(row, path)
        except OSError as error:
            raise RuntimeError(f"Maven {row['id']}: publisher download failed, "
                               f"status {getattr(error, 'code', 'transport-error')}") from None
        require(path.is_file() and not path.is_symlink() and path.stat().st_size == row["size"]
                and file_sha(path) == row["sha256"], "Maven bytes differ from the sealed input")
        target = mirror / row["id"]
        target.parent.mkdir(exist_ok=True, parents=True)
        os.link(path, target)

    with ThreadPoolExecutor(max_workers=6) as pool:
        list(pool.map(store, rows.values()))
    print(f"WP11_MAVEN_VERIFIED {len(rows)}", flush=True)


def verify_maven(state, metadata, metadata_sha, rows):
    module_seal = state / "module-seal"
    check = "maven-cache-digests"
    try:
        ids = verify_gradle_cache(module_seal, metadata, metadata_sha)
        check = "maven-mirror-links"
        sealed = module_seal / "caches/modules-2/files-2.1"
        mirror = state / "maven"
        seen = set()
        for path in mirror.rglob("*"):
            require(not path.is_symlink(), "indirect sealed Maven repository input")
            if path.is_file():
                relative = path.relative_to(mirror).as_posix()
                require(relative in rows and path.samefile(sealed / rows[relative]["seal"]),
                        "Maven repository contains an extra or unsealed byte source")
                seen.add(relative)
        require(len(ids) == len(rows) and seen == rows.keys(), "Maven repository coverage differs from the sealed inputs")
    except (Rejected, OSError, ElementTree.ParseError) as error:
        raise AdmissionRejected(check, private_detail=str(error)) from error
    return ids


def executable_inventory(root, immutable=None):
    files = {}
    for prefix in LAYOUT.values():
        installation = root / prefix
        if immutable is not None and not installation.exists() and not installation.is_symlink():
            continue
        require(installation.is_dir() and installation.resolve() == installation,
                f"missing or indirect tool installation: {prefix}")
        for path in sorted(installation.rglob("*")):
            relative = path.relative_to(root).as_posix()
            if path.is_symlink():
                destination = path.resolve()
                require(destination.is_relative_to(installation), "installed link leaves pinned package")
                files[relative] = {"link": os.readlink(path)}
            elif path.is_file():
                files[relative] = {"sha256": file_sha(path)} if immutable is None or relative in immutable else {}
            else:
                require(path.is_dir(), "unexpected file type in installed toolchain")
    if immutable is None:
        require(REQUIRED_FILES <= files.keys(), "installed archive omits a required tool")
    return files


def generated_sdk_metadata(path, entry):
    if path.is_symlink() or not path.is_file():
        return False
    with path.open("rb") as stream:
        raw = stream.read(MAX_GENERATED_XML + 1)
    if len(raw) > MAX_GENERATED_XML or b"<!DOCTYPE" in raw or b"<!ENTITY" in raw:
        return False
    try:
        descriptor = ElementTree.fromstring(raw.decode("utf-8"))
    except (ElementTree.ParseError, UnicodeDecodeError):
        return False
    if descriptor.tag not in SDK_METADATA_ROOTS or any(
            child.tag not in ("license", "localPackage") for child in descriptor):
        return False
    packages = descriptor.findall("localPackage")
    if len(packages) != 1 or packages[0].get("path") != entry["package"]:
        return False
    revision = packages[0].find("revision")
    if revision is None:
        return False
    names = ("major", "minor", "micro")
    revision_tags = [child.tag for child in revision]
    if ("major" not in revision_tags or len(revision_tags) != len(set(revision_tags))
            or any(name not in names for name in revision_tags)):
        return False
    observed = [revision.findtext(name, "0") for name in names]
    expected = entry["revision"].split(".")
    return (len(expected) <= 3 and all(re.fullmatch(r"[0-9]{1,12}", value) for value in observed + expected)
            and list(map(int, observed)) == list(map(int, expected + ["0"] * (3 - len(expected)))))


def inventory_changes(changes):
    counts = {kind: len(names) for kind, names in changes.items()}
    samples = {
        kind: [name for name in sorted(names) if SUPPLY_PATH.fullmatch(name)
               and not PRIVATE_PATH.search(name) and all(part not in ("", ".", "..") for part in name.split("/"))][:6]
        for kind, names in changes.items()
    }
    return {"counts": counts, "paths": samples,
            "truncated": any(len(samples[kind]) != count for kind, count in counts.items())}


def verify_installed_toolchain(state, archives):
    try:
        immutable = read_json(state / "installed-toolchain.json")
        require(isinstance(immutable, dict) and REQUIRED_FILES <= immutable.keys(), "incomplete installed snapshot")
    except Rejected as error:
        raise AdmissionRejected("installed-toolchain-snapshot") from error
    root = state / "toolchain"
    try:
        actual = executable_inventory(root, immutable)
        added = actual.keys() - immutable
        # SDK discovery can create missing local descriptors alongside publisher files.
        generated = {
            entry["install"] + "/package.xml" for entry in archives
            if entry["install"].startswith("sdk/") and entry["install"] + "/source.properties" in immutable
            and entry["install"] + "/package.xml" in added
            and generated_sdk_metadata(root / entry["install"] / "package.xml", entry)
        }
    except (Rejected, OSError, RuntimeError) as error:
        raise AdmissionRejected("installed-toolchain-inspection") from error
    changes = {"added": added - generated, "removed": immutable.keys() - actual,
               "modified": {name for name in immutable.keys() & actual.keys() if immutable[name] != actual[name]}}
    if any(changes.values()):
        raise AdmissionRejected("immutable-toolchain-inventory", inventory_changes(changes))
    return immutable


def check_admission(state, lock_file, lock, metadata, rows):
    cache_ids = verify_maven(state, metadata, lock["gradle_metadata_sha256"], rows)
    toolchain = verify_installed_toolchain(state, lock["archives"])
    identity = {"product": lock["product"], "lock_sha256": file_sha(lock_file),
                "metadata_sha256": lock["gradle_metadata_sha256"],
                "installed_inventory_sha256": file_sha(state / "installed-toolchain.json"),
                "module_artifacts": len(cache_ids), "tool_files": len(toolchain),
                "publisher_archives": len(lock["archives"])}
    print("WP11_INPUTS_VERIFIED", identity["module_artifacts"], identity["tool_files"], flush=True)
    return identity


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("materialize", "admit", "recheck"))
    parser.add_argument("--state", required=True, type=Path)
    parser.add_argument("--lock", required=True, type=Path)
    parser.add_argument("--metadata", required=True, type=Path)
    parser.add_argument("--resolver", required=True, type=Path)
    args = parser.parse_args()
    source = Path.cwd().resolve()
    state = args.state.absolute()
    require(state.resolve() == state and state.is_dir() and not state.is_relative_to(source),
            "Android supply state must be an existing isolated scratch directory")
    try:
        lock = load_inputs(args.lock, source, args.metadata, args.resolver)
        rows = maven_inputs(args.lock.with_name("maven-inputs.tsv"))
    except (ValueError, KeyError, TypeError, OSError):
        if args.operation == "admit":
            write_json(state / "evidence/unsigned-supply-admission.json", AdmissionRejected("locked-inputs").receipt)
        raise
    if args.operation == "materialize":
        root = state / "toolchain"
        root.mkdir(mode=0o700)
        with ThreadPoolExecutor(max_workers=3) as pool:
            list(pool.map(lambda row: install(row, root), lock["archives"]))
        require("JAVA_VERSION=\"17" in (root / "jdk/release").read_text(), "reviewed Java 17 toolchain is unavailable")
        write_json(state / "installed-toolchain.json", executable_inventory(root))
        materialize_maven(state, rows)
        verify_maven(state, args.metadata, lock["gradle_metadata_sha256"], rows)
    else:
        try:
            actual = check_admission(state, args.lock, lock, args.metadata, rows)
        except AdmissionRejected as error:
            if args.operation == "admit":
                write_json(state / "evidence/unsigned-supply-admission.json", error.receipt)
            raise
        report = state / "evidence/supply-verification.json"
        if args.operation == "admit":
            write_json(report, actual)
        else:
            require(read_json(report) == actual, "build inputs differ from unsigned preparation")


if __name__ == "__main__":
    main()
