#!/usr/bin/env bash
# Standard SDK and emulator action. Reuse the existing device checks and exact APK pair.
set -euo pipefail
umask 077
export PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH="$GITHUB_WORKSPACE/candidate"
state="$RUNNER_TEMP/wp11-recovery"
caller="$GITHUB_WORKSPACE/caller"
source=4d4036ef51357056db4e7593023c5c500cd38cb5
tree=7eb6a05df9edda7a4cee1ef409975d443b1fb05f
export WP11_STATE="$state"
cd "$GITHUB_WORKSPACE/candidate"
case "$1" in
prepare)
  test "$(git rev-parse HEAD)" = "$source"
  test "$(git rev-parse HEAD^{tree})" = "$tree"
  git remote set-url origin https://github.com/user4856vw/preferans-lab.git
  mkdir -p "$state/evidence" "$state/predecessors"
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
build)
  cd "$state/build-source"
  key="$state/permanent.p12"
  trap 'rm -f -- "$key"' EXIT
  printf '%s' "$ANDROID_KEYSTORE_BASE64" | base64 --decode > "$key"
  unset ANDROID_KEYSTORE_BASE64
  export PREFERANS_KEYSTORE="$key" PREFERANS_PERMANENT_SIGNING=1
  java .github/scripts/VerifySigningKey.java
  # Standard Gradle repository resolution, with the reviewed verification metadata.
  GITHUB_SHA="$source" PREFERANS_CENTRAL_ENDPOINT=mirror gradle --no-daemon --dependency-verification strict --max-workers 3 \
    :app:testDebugUnitTest :app:assembleDebug :app:assembleDebugAndroidTest
  rm -f -- "$key"
  unset ANDROID_KEYSTORE_PASSWORD ANDROID_KEY_ALIAS PREFERANS_KEYSTORE PREFERANS_PERMANENT_SIGNING
  git diff --exit-code
  grep -F "SOURCE_REVISION = \"$source\"" app/build/generated/source/buildConfig/debug/org/preferanslab/BuildConfig.java
  mkdir "$state/pair"
  cp app/build/outputs/apk/debug/app-debug.apk "$state/pair/app.apk"
  cp app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk "$state/pair/instrumentation.apk"
  cd "$GITHUB_WORKSPACE/candidate"
  python3 - <<'PY'
import os
from pathlib import Path
from tools.release_engineering.artifact import APPLICATION_ID, CERTIFICATE, apk_identity, expected_product, verify_identity
from tools.release_engineering.common import write_json
from tools.release_engineering.evidence import Repository

state = Path(os.environ["WP11_STATE"])
repo = Repository(Path.cwd())
source = repo.candidate(repo.git("rev-parse", "HEAD").decode().strip())
repo.checkout(source)
app = verify_identity(apk_identity(state / "pair/app.apk"), expected_product(repo, source))
instrument = verify_identity(apk_identity(state / "pair/instrumentation.apk", instrumentation=True),
                             {"application_id": APPLICATION_ID + ".test", "certificate": CERTIFICATE})
write_json(state / "pair/manifest.json", {"version": 1, "candidate": source, "app": app, "instrumentation": instrument,
           "workflow_commit": os.environ["GITHUB_WORKFLOW_SHA"], "provider_run": os.environ["GITHUB_RUN_ID"],
           "scope": "device_candidate_only", "independent_acceptance": False})
PY
  cd "$state/pair"
  printf '%s\n' 'Built with permanent certificate; NOT qualified for installation until the matching device report passes and the owner accepts it.' > HANDOFF.txt
  sha256sum app.apk instrumentation.apk manifest.json HANDOFF.txt > SHA256SUMS
  sha256sum --strict -c SHA256SUMS
  # Reserve 1 MiB of the combined 64 MiB ceiling for the public device report.
  bytes=$(stat -c %s app.apk instrumentation.apk manifest.json HANDOFF.txt SHA256SUMS | awk '{n+=$1} END{print n}')
  test "$bytes" -le 66060288
  echo "WP11_PAIR_READY=1" >> "$GITHUB_ENV"
  ;;
device|remaining)
  unset GH_TOKEN GITHUB_TOKEN ACTIONS_RUNTIME_TOKEN
  export ANDROID_SERIAL=emulator-5554
  test "$(adb -s "$ANDROID_SERIAL" shell getprop ro.build.version.sdk | tr -d '\r')" = 35
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  entries=(migration:5400 compatibility:1080 ui:2100 saf-wp10:2700)
  failed=0
  if [[ "$1" == remaining ]]; then
    export WP11_REMAINING_ONLY=1
    entries=(fixture-setup:900 compatibility:1080 ui:2100 saf-wp10:2700)
  fi
  for entry in "${entries[@]}"; do
    label="${entry%:*}"
    seconds="${entry#*:}"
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
      if [[ "$1" != remaining ]]; then exit "$rc"; fi
      failed=1
    fi
  done
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  exit "$failed"
  ;;
report)
  python3 "$caller/.github/scripts/wp11-device-evidence-009.py" --state "$state"
  cd "$state/public-evidence"
  sha256sum --strict -c SHA256SUMS
  bytes=$(stat -c %s device-observations.json SHA256SUMS | awk '{n+=$1} END{print n}')
  test "$bytes" -le 1048576
  echo "WP11_REPORT_READY=1" >> "$GITHUB_ENV"
  if [[ "${WP11_REMAINING_ONLY:-0}" == 1 ]]; then
    jq -e '.remaining_regressions_passed == true and .review_ready == false' device-observations.json
  elif [[ "$WP11_DEVICE_COMPLETE" == 1 ]]; then
    jq -e '.review_ready == true' device-observations.json
  fi
  ;;
*) exit 2 ;;
esac
