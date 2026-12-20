#!/usr/bin/env bash
# Standard SDK and emulator action. Reuse the v14 application and rebuild only its instrumentation.
set -euo pipefail
umask 077
export PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH="$GITHUB_WORKSPACE/candidate"
state="$RUNNER_TEMP/wp11-recovery"
caller="$GITHUB_WORKSPACE/caller"
source=1d0909f9a2c73527a2cf33719bdc32d8d257330f
parent=4d4036ef51357056db4e7593023c5c500cd38cb5
parent_tree=7eb6a05df9edda7a4cee1ef409975d443b1fb05f
tree=4ba4a5f906eac90241fc7098b74242360c42f522
export WP11_STATE="$state"
cd "$GITHUB_WORKSPACE/candidate"
case "$1" in
pair)
  mkdir -p "$state/original" "$state/predecessors" "$state/evidence" "$state/diagnostics"
  timeout --kill-after=8s 120 gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/17357771010/zip" > "$state/original.zip"
  printf '%s  %s\n' 99783e5e28e5ea5058ed82ec53d958d0f80aa88433ac45571273b1cb3de21f2f "$state/original.zip" | sha256sum --strict -c
  unzip -q "$state/original.zip" -d "$state/original"
  cd "$state/original"
  sha256sum --strict -c SHA256SUMS
  test "$(du -sb . | cut -f1)" -le 31457280
  jq -e '.candidate.commit == "1d0909f9a2c73527a2cf33719bdc32d8d257330f" and .provider_run == "50605023993" and .app.sha256 == "0491ffcf4cf8c78b3637bbd4b25fb3163467fc9d8cbf9b80e3a0cd5028573909" and .instrumentation.sha256 == "407c7256653fb98a8175822e60ca69efeb98e3218ca407fc5b011977f17a0ce4"' manifest.json
  ;;
prepare)
  test "$(git rev-parse HEAD)" = "$source"
  test "$(git rev-parse HEAD^{tree})" = "$tree"
  test "$(git rev-parse HEAD^)" = "$parent"
  test "$(git rev-parse HEAD^^{tree})" = "$parent_tree"
  diff -u <(printf '%s\n' app/build.gradle app/src/main/java/org/preferanslab/TableActivity.java) <(git diff --name-only "$parent" "$source" | LC_ALL=C sort)
  git remote set-url origin https://github.com/user4856vw/preferans-lab.git
  mkdir -p "$state/evidence" "$state/predecessors"
  python3 "$caller/.github/scripts/test_wp11_recovery.py" -v
  git worktree add --detach "$state/build-source" "$source"
  cd "$state/build-source"
  mkdir -p gradle
  cp "$caller/.github/wp11-device-supply-009/verification-metadata.xml" gradle/verification-metadata.xml
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build --parallel 2 --target packed-study
  build/packed-study app/src/main/assets
  ;;
predecessors)
  retrieve() {
    local id="$1" zip_hash="$2" apk_hash="$3" version="$4"
    local zip="$state/predecessors/$version.zip"
    echo "Retrieving predecessor $version (artifact $id)"
    timeout --kill-after=8s 120 gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$id/zip" > "$zip"
    printf '%s  %s\n' "$zip_hash" "$zip" | sha256sum --strict -c
    unzip -p "$zip" app-debug.apk > "$state/predecessors/$version.apk"
    printf '%s  %s\n' "$apk_hash" "$state/predecessors/$version.apk" | sha256sum --strict -c
    rm "$zip"
  }
  retrieve 16493277044 dc3f2c40b1b4cdeb424954091fe3e8b110531815e2f9fddebd6542a03b0b57db 8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf 043
  retrieve 16566287722 95e053b9af3148cc1e2673eb9acf1c1e9ca2c60193eb8aab5dce2d43fdf0ded8 8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71 044
  retrieve 16678323715 ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0 ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca 045
  ;;
build-instrumentation)
  cd "$state/build-source"
  # The application source and all build declarations remain pinned. Use only
  # the reviewed androidTest sources in this isolated build tree.
  tests=(
    app/src/androidTest/java/org/preferanslab/DeviceChecks.java
    app/src/androidTest/java/org/preferanslab/MigrationSessionTest.java
    app/src/androidTest/java/org/preferanslab/PortableSafDevice.java
    app/src/androidTest/java/org/preferanslab/PortableSafFixtureProvider.java
    app/src/androidTest/java/org/preferanslab/StageOneSafControlledTest.java
    app/src/androidTest/java/org/preferanslab/StageOneSafPlatformTest.java
    app/src/androidTest/java/org/preferanslab/StageOneSettingsTest.java
    app/src/androidTest/java/org/preferanslab/StageTwoTrainingTest.java
    app/src/androidTest/java/org/preferanslab/StageFourDeviceTest.java
    app/src/androidTest/java/org/preferanslab/TableSmokeTest.java
  )
  for path in "${tests[@]}"; do cp "$caller/$path" "$path"; done
  # Include the new helper in both pre-build and post-build Git comparisons.
  git add -N -- app/src/androidTest/java/org/preferanslab/DeviceChecks.java
  diff -u <(printf '%s\n' "${tests[@]}" | LC_ALL=C sort) <(git diff --name-only | LC_ALL=C sort)
  python3 - <<'PY'
import json, re
from pathlib import Path
inventory = set(json.loads(Path("docs/releases/0.4.6/stage-iv/wp11/preparation/ANDROID-INVENTORY.json").read_text())["compiled_and_discovered"])
methods = {f"org.preferanslab.{p.stem}#{name}" for p in Path("app/src/androidTest/java/org/preferanslab").glob("*.java")
           for name in re.findall(r"@Test\s+public\s+void\s+(\w+)\s*\(", p.read_text())}
assert len(inventory) == 52 and methods == inventory, (sorted(inventory - methods), sorted(methods - inventory))
print("All 52 pinned Android test methods retained")
PY
  key="$state/permanent.p12"
  trap 'rm -f -- "$key"' EXIT
  printf '%s' "$ANDROID_KEYSTORE_BASE64" | base64 --decode > "$key"
  unset ANDROID_KEYSTORE_BASE64
  export PREFERANS_KEYSTORE="$key" PREFERANS_PERMANENT_SIGNING=1
  java .github/scripts/VerifySigningKey.java
  # Gradle may compile target classes required by androidTest; no newly built
  # application APK is copied, used on the emulator, or published.
  GITHUB_SHA="$source" PREFERANS_CENTRAL_ENDPOINT=mirror gradle --no-daemon --dependency-verification strict --max-workers 3 \
    :app:assembleDebugAndroidTest
  rm -f -- "$key"
  unset ANDROID_KEYSTORE_PASSWORD ANDROID_KEY_ALIAS PREFERANS_KEYSTORE PREFERANS_PERMANENT_SIGNING
  diff -u <(printf '%s\n' "${tests[@]}" | LC_ALL=C sort) <(git diff --name-only | LC_ALL=C sort)
  # Check the emitted class, not an assumed AGP intermediate directory layout.
  mapfile -t compiled < <(find app/build -name MigrationSessionTest.class -type f)
  test "${#compiled[@]}" -ge 1
  for classfile in "${compiled[@]}"; do
    javap -p -s "$classfile" > "$state/migration-signatures.txt"
    grep -F 'prepare044UpgradeData()' "$state/migration-signatures.txt"
    if grep -Fq 'org/preferanslab/DealArchive' "$state/migration-signatures.txt"; then
      echo "Predecessor-incompatible method signature remains in MigrationSessionTest"
      exit 1
    fi
  done
  echo "Compiled migration class has no DealArchive method or field descriptor"
  mkdir "$state/pair"
  cp "$state/original/app.apk" "$state/pair/app.apk"
  cp "$state/original/manifest.json" "$state/pair/original-manifest.json"
  cp app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk "$state/pair/instrumentation.apk"
  cd "$GITHUB_WORKSPACE/candidate"
  python3 - "${tests[@]}" <<'PY'
import os, sys
from pathlib import Path
from tools.release_engineering.artifact import APPLICATION_ID, CERTIFICATE, apk_identity, expected_product, verify_identity
from tools.release_engineering.common import file_sha, read_json, write_json
from tools.release_engineering.evidence import Repository

state = Path(os.environ["WP11_STATE"])
caller = Path(os.environ["GITHUB_WORKSPACE"]) / "caller"
repo = Repository(Path.cwd())
source = repo.candidate(repo.git("rev-parse", "HEAD").decode().strip())
repo.checkout(source)
original = read_json(state / "original/manifest.json")
assert original["candidate"] == source and original["provider_run"] == "50605023993"
assert original["app"]["sha256"] == "0491ffcf4cf8c78b3637bbd4b25fb3163467fc9d8cbf9b80e3a0cd5028573909"
assert original["instrumentation"]["sha256"] == "407c7256653fb98a8175822e60ca69efeb98e3218ca407fc5b011977f17a0ce4"
app = verify_identity(apk_identity(state / "pair/app.apk"), expected_product(repo, source))
assert app == original["app"]
old_test = verify_identity(apk_identity(state / "original/instrumentation.apk", instrumentation=True),
                          {"application_id": APPLICATION_ID + ".test", "certificate": CERTIFICATE})
assert old_test == original["instrumentation"]
instrument = verify_identity(apk_identity(state / "pair/instrumentation.apk", instrumentation=True),
                             {"application_id": APPLICATION_ID + ".test", "certificate": CERTIFICATE})
assert instrument["sha256"] != old_test["sha256"]
hashes = {path: file_sha(caller / path) for path in sys.argv[1:]}
assert all(file_sha(state / "build-source" / path) == value for path, value in hashes.items())
write_json(state / "pair/manifest.json", {"version": 1, "candidate": source, "app": app, "instrumentation": instrument,
           "workflow_commit": os.environ["GITHUB_WORKFLOW_SHA"], "provider_run": os.environ["GITHUB_RUN_ID"],
           "scope": "device_candidate_only", "independent_acceptance": False})
write_json(state / "pair/instrumentation-provenance.json", {
    "app_original_build_run": "50454505075", "retained_pair_run": original["provider_run"],
    "app_retained_artifact": 17357771010,
    "app_retained_archive_sha256": "99783e5e28e5ea5058ed82ec53d958d0f80aa88433ac45571273b1cb3de21f2f",
    "app_sha256": app["sha256"], "original_instrumentation_sha256": old_test["sha256"],
    "corrected_instrumentation_sha256": instrument["sha256"],
    "test_source_sha256": hashes, "instrumentation_build_run": os.environ["GITHUB_RUN_ID"],
    "instrumentation_workflow_commit": os.environ["GITHUB_WORKFLOW_SHA"]})
print("Original application SHA-256:", app["sha256"])
print("Corrected instrumentation SHA-256:", instrument["sha256"])
PY
  cd "$state/pair"
  printf '%s\n' 'Original signed app; rebuilt test-only instrumentation. NOT qualified for installation until the device evidence and owner acceptance are complete.' > HANDOFF.txt
  sha256sum app.apk instrumentation.apk manifest.json original-manifest.json instrumentation-provenance.json HANDOFF.txt > SHA256SUMS
  sha256sum --strict -c SHA256SUMS
  test "$(du -sb . | cut -f1)" -le 31457280
  echo "WP11_PAIR_READY=1" >> "$GITHUB_ENV"
  ;;
device)
  unset GH_TOKEN GITHUB_TOKEN ACTIONS_RUNTIME_TOKEN
  export ANDROID_SERIAL=emulator-5554
  test "$(adb -s "$ANDROID_SERIAL" shell getprop ro.build.version.sdk | tr -d '\r')" = 35
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  entries=(fixture-setup:900 compatibility:1080 probe-home:300 probe-revoke:300 probe-auto:300 probe-ui:300 probe-saf:300 stability:1200 migration:5400 ui:2100 saf-wp10:2700)
  failed=0
  targeted_failed=0
  for entry in "${entries[@]}"; do
    label="${entry%:*}"
    seconds="${entry#*:}"
    # Keep the independent targeted checks and the existing broad-suite admission rule.
    # Still attempt the other independent targeted checks after compatibility failure.
    if [[ "$targeted_failed" == 1 && ( "$label" == migration || "$label" == ui || "$label" == saf-wp10 ) ]]; then
      echo "::notice::Skipping $label: targeted checks did not all pass"
      continue
    fi
    echo "::group::Android $label"
    rc=0
    timeout --kill-after=20s "$seconds" python3 -u "$caller/.github/scripts/wp11-device-008.py" --stage "$label" --state "$state" || rc=$?
    python3 - "$label" "$rc" <<'PY'
import os, sys
from pathlib import Path
from tools.release_engineering.common import write_json
from tools.release_engineering.evidence import Repository
repo = Repository(Path.cwd())
candidate = repo.candidate(repo.git("rev-parse", "HEAD").decode().strip())
code = int(sys.argv[2])
write_json(Path(os.environ["WP11_STATE"]) / "evidence" / (sys.argv[1] + "-process.json"),
           {"candidate": candidate, "state": "success" if code == 0 else "process-timeout" if code == 124 else "process-failed", "exit_status": code})
PY
    echo "::endgroup::"
    if (( rc != 0 )); then
      echo "::error::Android $label failed (exit $rc)"
      # Each broad stage reloads its own snapshot and rechecks the installed pair.
      # Keep the failure fatal while collecting results from independent stages.
      failed=1
      case "$label" in
        fixture-setup) exit "$rc" ;;
        compatibility|probe-*|stability) targeted_failed=1 ;;
      esac
    fi
  done
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  exit "$failed"
  ;;
diagnostic-report)
  # Report stage outcomes including failures, without exporting raw persistence/hidden cards.
  mkdir -p "$state/diagnostics"
  python3 - <<'PY'
import os
from pathlib import Path
from tools.release_engineering.common import read_json, write_json
state = Path(os.environ["WP11_STATE"])
stages = {}
for name in ("fixture-setup", "compatibility", "probe-home", "probe-revoke", "probe-auto", "probe-ui", "probe-saf", "stability", "migration", "ui", "saf-wp10"):
    path = state / "evidence" / (name + "-process.json")
    stages[name] = read_json(path) if path.is_file() else {"state": "not-observed"}
pair = read_json(state / "pair/manifest.json")
write_json(state / "diagnostics/outcomes.json", {"scope": "diagnostic-only", "release_qualified": False,
           "candidate": pair["candidate"], "app_sha256": pair["app"]["sha256"],
           "instrumentation_sha256": pair["instrumentation"]["sha256"], "stages": stages})
PY
  cd "$state/diagnostics"
  find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
  sha256sum --strict -c SHA256SUMS
  test "$(du -sb . | cut -f1)" -le 33554432
  ;;
report)
  python3 "$caller/.github/scripts/wp11-device-evidence-009.py" --state "$state"
  cd "$state/public-evidence"
  sha256sum --strict -c SHA256SUMS
  bytes=$(stat -c %s device-observations.json SHA256SUMS | awk '{n+=$1} END{print n}')
  test "$bytes" -le 1048576
  echo "WP11_REPORT_READY=1" >> "$GITHUB_ENV"
  jq -e '.review_ready == true' device-observations.json
  ;;
*) exit 2 ;;
esac
