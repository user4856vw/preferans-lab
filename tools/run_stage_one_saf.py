"""Run the Stage I SAF checks on an authorized disposable Android emulator."""

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import time


APP = "org.preferanslab"
RUNNER = f"{APP}.test/{APP}.ApkProofRunner"
CONTROLLED = f"{APP}.StageOneSafControlledTest"
CASES = (
    (CONTROLLED, "providerWritesPersistedGrantAndReplaysImportedDeal"),
    (CONTROLLED, "collisionsAndAmbiguousResponsesPreserveForeignBytes"),
    (CONTROLLED, "unsupportedDescriptorsAndRevokedGrantsFailSafely"),
    (CONTROLLED, "interruptAppAtPublicationBoundary"),
    (CONTROLLED, "recoverStagingAfterProcessRestart"),
    (f"{APP}.StageOneSafPlatformTest", "downloadsPickerRoundTripsAcrossRotation"),
)


def run(args):
    args.output.mkdir(parents=True, exist_ok=False)
    adb = [args.adb, "-s", args.serial]

    def device(*command):
        return subprocess.check_output(adb + ["shell", *command], text=True, timeout=20).strip()

    if not any(device("getprop", prop) == "1" for prop in ("ro.kernel.qemu", "ro.boot.qemu")):
        raise ValueError("An explicitly selected disposable Android emulator is required")
    source = subprocess.check_output(["git", "show", "-s", "--format=%H %T"], text=True, timeout=10).split()
    plan = {
        "source_commit": source[0], "source_tree": source[1], "serial": args.serial,
        "sdk": device("getprop", "ro.build.version.sdk"), "fingerprint": device("getprop", "ro.build.fingerprint"),
        "candidate_apk_sha256": args.apk_sha256, "instrumentation_apk_sha256": args.test_apk_sha256,
        "instrumentation": [f"{group}#{method}" for group, method in CASES],
    }
    (args.output / "plan.json").write_text(json.dumps(plan, indent=2) + "\n")

    def verify_installations():
        for package, expected in ((APP, args.apk_sha256), (APP + ".test", args.test_apk_sha256)):
            path = device("pm", "path", package)
            if not re.fullmatch(r"package:/[a-zA-Z0-9/._~=+-]+\.apk", path):
                raise ValueError(f"Expected a single installed APK for {package}")
            actual = device("sha256sum", path.removeprefix("package:")).split()[0]
            if actual != expected:
                raise ValueError(f"Installed APK digest differs for {package}")

    verify_installations()
    for group, method in CASES:
        argv = adb + ["shell", "am", "instrument", "-w", "-r", "-e", "class", f"{group}#{method}", RUNNER]
        started = time.monotonic()
        stdout, stderr = (args.output / f"{method}.{suffix}" for suffix in ("out", "err"))
        record = {"command": argv, "result": "failed", "exit_status": None}
        try:
            with stdout.open("wb") as out, stderr.open("wb") as err:
                record["exit_status"] = subprocess.run(argv, stdout=out, stderr=err, timeout=180).returncode
            output = stdout.read_text(errors="replace")
            if method == "interruptAppAtPublicationBoundary":
                pid = re.search(r"^INSTRUMENTATION_STATUS: wp1_saf_pid=(\d+)\s*$", output, re.M)
                if (not pid or "INSTRUMENTATION_STATUS: wp1_saf_interruption=staged-and-held" not in output
                        or re.search(r"OK \(1 test\)", output)):
                    raise ValueError("Process termination did not produce the staged-device interruption record")
                processes = device("ps", "-A", "-o", "PID,NAME")
                if re.search(rf"^\s*{pid[1]}\s+{re.escape(APP)}\s*$", processes, re.M):
                    raise ValueError("The published interruption PID is still running")
                record.update(result="expected_process_termination", terminated_pid=int(pid[1]))
            elif record["exit_status"] != 0 or not re.search(r"^OK \(1 test\)\s*$", output, re.M):
                raise ValueError(f"Android test did not pass: {method}")
            else:
                record["result"] = "passed"
            verify_installations()
        except subprocess.TimeoutExpired:
            record["result"] = "timeout"
            raise
        except Exception:
            record["result"] = "failed"
            raise
        finally:
            record["seconds"] = round(time.monotonic() - started, 3)
            (args.output / f"{method}.json").write_text(json.dumps(record, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", default="adb")
    parser.add_argument("--serial", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--apk-sha256", required=True)
    parser.add_argument("--test-apk-sha256", required=True)
    args = parser.parse_args()
    if any(not re.fullmatch(r"[0-9a-f]{64}", digest) for digest in (args.apk_sha256, args.test_apk_sha256)):
        parser.error("APK digests must be lowercase SHA-256 values")
    try:
        run(args)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
