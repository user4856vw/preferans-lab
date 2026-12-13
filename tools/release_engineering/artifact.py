"""Public certificate and exact APK identity checks. No signing or publishing commands."""
from pathlib import Path
import os
import re
import shutil

from .common import Unavailable, checked, fields, file_sha, require, verified_file


CERTIFICATE = "AC5CF8ECDF5E6078E1C3628739F2268A59D447298235E9C410200FA32BC0DBE0"
APPLICATION_ID = "org.preferanslab"
BASELINE_VERSION_CODE = 10
BASELINE_APK_SHA256 = "8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf"


def build_tool(name):
    explicit = shutil.which(name)
    if explicit:
        return explicit
    sdk = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if sdk:
        matching = sorted((Path(sdk) / "build-tools").glob(f"*/{name}"), reverse=True)
        for option in matching:
            if option.is_file() and os.access(option, os.X_OK):
                return str(option)
    raise Unavailable(f"Android build tool missing: {name}")


def package_metadata(badging, *, instrumentation=False):
    match = re.search(r"^package: name='([^']+)' versionCode='([0-9]*)' versionName='([^']*)'",
                      badging, re.M)
    require(match is not None, "unable to read APK package or version")
    application_id, code, name = match.groups()
    if instrumentation:
        require(application_id == APPLICATION_ID + ".test", "unexpected instrumentation package")
    else:
        require(bool(code and name), "release APK must declare versionCode and versionName")
    return {"application_id": application_id, "version_code": int(code) if code else None, "version_name": name}


def apk_identity(path, *, signer=None, aapt=None, instrumentation=False):
    """Use the Android SDK's independent signature verifier and package parser."""
    path = Path(path).resolve()
    verified = checked([signer or build_tool("apksigner"), "verify", "--print-certs", str(path)]).decode()
    signer_rows = re.findall(r"^Signer #(\d+) certificate SHA-256 digest: ([0-9A-Fa-f:]+)$", verified, re.M)
    if signer_rows:
        require({n for n, _ in signer_rows} == {"1"}, "APK must have exactly one signer")
        require(len(signer_rows) == 1, "ambiguous APK signing certificate")
        certificate = signer_rows[0][1].replace(":", "").upper()
    else:
        fallback = set(re.findall(r"^V\d+ Signer:? certificate SHA-256 digest: ([0-9A-Fa-f:]+)$", verified, re.M))
        require(len(fallback) == 1, "APK missing a single verified signing certificate")
        certificate = fallback.pop().replace(":", "").upper()
    require(re.fullmatch(r"[A-F0-9]{64}", certificate), "malformed signing certificate digest")
    badging = checked([aapt or build_tool("aapt"), "dump", "badging", str(path)]).decode()
    return {"sha256": file_sha(path), **package_metadata(badging, instrumentation=instrumentation),
            "certificate": certificate}


def expected_product(repository, candidate):
    gradle = repository.git("show", f"{candidate['commit']}:app/build.gradle").decode()
    package, code, name = (re.findall(pattern, gradle, re.M) for pattern in (
        r"^\s*applicationId '([^']+)'\s*$", r"^\s*versionCode ([0-9]+)\s*$",
        r"^\s*versionName '([^']+)'\s*$"))
    require(len(package) == len(code) == len(name) == 1 and package[0] == APPLICATION_ID,
            "invalid or changed source package/version declaration")
    for path in (".github/scripts/verify-apk-certificate.sh", ".github/scripts/VerifySigningKey.java"):
        content = repository.git("show", f"{candidate['commit']}:{path}")
        require(CERTIFICATE.encode() in content, "established signing certificate differs from repository configuration")
    return {"application_id": package[0], "version_code": int(code[0]),
            "version_name": name[0], "certificate": CERTIFICATE}


def verify_identity(actual, expected):
    require(actual["certificate"] == expected["certificate"], "unexpected APK signing certificate")
    require(all(actual.get(key) == value for key, value in expected.items()), "APK identity or bytes do not match")
    return actual


PREDECESSORS = {
    10: (BASELINE_APK_SHA256, "0.4.3"),
    11: ("8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71", "0.4.4"),
}


def pair(previous, current, expected=None, *, predecessor_code=BASELINE_VERSION_CODE):
    require(predecessor_code in PREDECESSORS, "unsupported predecessor APK")
    checksum, version = PREDECESSORS[predecessor_code]
    verify_identity(previous, {"sha256": checksum, "application_id": APPLICATION_ID, "certificate": CERTIFICATE,
                               "version_code": predecessor_code, "version_name": version})
    verify_identity(current, expected or {"application_id": APPLICATION_ID, "certificate": CERTIFICATE})
    require(current["version_code"] > previous["version_code"], "APK versionCode did not increase")
    return previous, current


def verify_manifest(repository, candidate, root, envelope, trust, *, inspect=apk_identity):
    record = trust.verify(envelope, "builder")
    fields(record, "version candidate apk identity", "APK manifest")
    require(type(record["version"]) is int and record["version"] == 1 and record["candidate"] == candidate,
            "APK manifest is stale or for another candidate")
    apk = verified_file(root, record["apk"])
    actual = inspect(apk)
    verify_identity(actual, expected_product(repository, candidate))
    require(record["identity"] == actual and record["apk"]["sha256"] == actual["sha256"],
            "APK manifest identity differs from verified APK")
    return actual, apk


def verify_tested_apk(actual, tested_hashes):
    require(isinstance(tested_hashes, list) and tested_hashes, "missing installed APK measurements")
    require(all(value == actual["sha256"] for value in tested_hashes), "tested APK differs from delivery bytes")
