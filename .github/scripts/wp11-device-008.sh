#!/usr/bin/env bash
# Proposed manually supervised device-candidate job. No release acceptance is emitted.
set -euo pipefail
umask 077

source_commit=4d4036ef51357056db4e7593023c5c500cd38cb5
source_tree=7eb6a05df9edda7a4cee1ef409975d443b1fb05f
provider_repo=user4856vw/preferans-lab
branch=engineering/0.4.6-wp11-device-candidate-008
state=$RUNNER_TEMP/wp11-device-008
caller=$GITHUB_WORKSPACE/caller
driver=$caller/.github/scripts/wp11-device-008.py
evidence=$state/evidence

require_invocation() {
  [[ "$GITHUB_REPOSITORY" == "$provider_repo" && "$GITHUB_REPOSITORY_ID" == 1477926718 ]]
  [[ "$GITHUB_EVENT_NAME" == workflow_dispatch && "$GITHUB_REF" == "refs/heads/$branch" ]]
  [[ "$GITHUB_ACTOR" == user4856vw && "$GITHUB_TRIGGERING_ACTOR" == user4856vw ]]
  [[ "$GITHUB_RUN_ATTEMPT" == 1 && "$RUNNER_ENVIRONMENT" == github-hosted && "$RUNNER_OS" == Linux ]]
  [[ "$RUNNER_ARCH" == X64 && "$ImageOS" == ubuntu24 && "$GITHUB_SHA" == "$WP11_CALLER_PIN" ]]
  [[ "$GITHUB_WORKFLOW_SHA" == "$WP11_CALLER_PIN" && "$WP11_REQUESTED_SOURCE" == "$source_commit" ]]
  [[ "$GITHUB_JOB" == wp11-device-candidate && "$WP11_ZERO_CHARGE_PIN" == "$WP11_CALLER_PIN" ]]
  [[ "$(git -C "$caller" rev-parse HEAD)" == "$WP11_CALLER_PIN" ]]
  [[ "$(git rev-parse HEAD)" == "$source_commit" && "$(git rev-parse HEAD^{tree})" == "$source_tree" ]]
}

retrieve_predecessor() {
  local artifact=$1 zip_digest=$2 apk_digest=$3 name=$4
  local zip=$state/predecessors/$name.zip apk=$state/predecessors/$name.apk
  timeout --kill-after=8s 120 gh api "repos/$provider_repo/actions/artifacts/$artifact/zip" > "$zip"
  printf '%s  %s\n' "$zip_digest" "$zip" | sha256sum --strict -c
  unzip -p "$zip" app-debug.apk > "$apk"
  printf '%s  %s\n' "$apk_digest" "$apk" | sha256sum --strict -c
  rm -- "$zip"
}

load_tools() {
  # The preflight writes only validated absolute paths and a whitelisted Central selector.
  source "$state/tool-env"
  export PATH="$JAVA_HOME/bin:$GRADLE_HOME/bin:$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$ANDROID_HOME/build-tools/35.0.0:$ANDROID_HOME/cmake/3.22.1/bin:$PATH"
  export ANDROID_SDK_ROOT="$ANDROID_HOME" PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PWD"
}

qualify_inputs() {
  require_invocation
  git remote set-url origin "https://github.com/$provider_repo.git"
  test -z "$(git status --porcelain --ignored)"
  mkdir -m 700 "$state" "$evidence" "$state/predecessors"
  [[ "$WP11_SETUP_URL" == https://* && "$WP11_SETUP_SHA" =~ ^[0-9a-f]{64}$ ]]
  [[ "$WP11_INPUTS_SHA" =~ ^[0-9a-f]{64}$ ]]
  expected_run="$GITHUB_RUN_ID"
  timeout --kill-after=5s 30 gh api \
    "repos/$provider_repo/actions/workflows/436102236/runs?branch=$branch&event=workflow_dispatch&per_page=100" \
    > "$evidence/dispatch-inventory.json"
  jq -e --argjson run "$expected_run" --arg sha "$WP11_CALLER_PIN" \
    '.total_count == 1 and .workflow_runs[0].id == $run and .workflow_runs[0].head_sha == $sha and
     .workflow_runs[0].run_attempt == 1 and .workflow_runs[0].event == "workflow_dispatch"' \
    "$evidence/dispatch-inventory.json" > /dev/null

  curl --disable --fail --silent --show-error --proto '=https' --max-time 25 --max-filesize 1048576 \
    --output "$state/approved-supply.sh" -- "$WP11_SETUP_URL"
  printf '%s  %s\n' "$WP11_SETUP_SHA" "$state/approved-supply.sh" | sha256sum --strict -c
  # This reviewed setup only makes the pinned toolchain and read-only Gradle cache available.
  env -u GH_TOKEN timeout --kill-after=15s 16m bash "$state/approved-supply.sh" \
    --lane device-candidate --context "$state/inputs.json"
  printf '%s  %s\n' "$WP11_INPUTS_SHA" "$state/inputs.json" | sha256sum --strict -c

  export WP11_STATE="$state"
  PYTHONDONTWRITEBYTECODE=1 python3 - <<'PY'
from pathlib import Path
import os
import shlex
from tools.release_engineering.common import fields, file_sha, read_json, require, write_json
from tools.release_engineering.dependencies import checksums, validate_cache, verify_gradle_cache

state = Path(os.environ["WP11_STATE"])
supply = read_json(state / "inputs.json")
fields(supply, "jdk gradle sdk cache metadata metadata_sha inventories central", "device-candidate inputs")
roots = {}
for key in ("jdk", "gradle", "sdk", "cache", "metadata"):
    path = Path(supply[key])
    require(path.is_absolute() and path.resolve() == path and not path.is_relative_to(Path.cwd()),
            f"unapproved {key} input location")
    roots[key] = path
require(supply["central"] in ("primary", "alternate", "mirror"), "unknown reviewed Central endpoint")
fields(supply["inventories"], "jdk gradle sdk", "installed toolchain inventories")
verified = {}
for key, paths in supply["inventories"].items():
    fields(paths, "manifest sha256", "toolchain manifest")
    require(file_sha(paths["manifest"]) == paths["sha256"], "toolchain inventory differs from reviewed pin")
    inventory = checksums(paths["manifest"])
    verified[key] = validate_cache(roots[key], inventory)
    required = {
        "jdk": {"bin/java", "release"},
        "gradle": {"bin/gradle", "lib/gradle-launcher-8.9.jar"},
        "sdk": {"platform-tools/adb", "emulator/emulator", "build-tools/35.0.0/apksigner",
                "build-tools/35.0.0/aapt", "platforms/android-35/android.jar",
                "ndk/27.2.12479018/source.properties", "cmake/3.22.1/bin/cmake",
                "system-images/android-35/google_apis/x86_64/system.img"},
    }[key]
    require(required <= inventory.keys(), f"unverified required {key} inputs")
    if key == "sdk":
        tools = list(roots[key].glob("cmdline-tools/*/bin/avdmanager"))
        tools = [p for p in tools if p.relative_to(roots[key]).as_posix() in inventory]
        require(len(tools) == 1, "one pinned avdmanager is required")
gradle = verify_gradle_cache(roots["cache"], roots["metadata"], supply["metadata_sha"])
# The JDK release file is part of the reviewed JDK inventory. java -version writes to stderr.
require("JAVA_VERSION=\"17" in (roots["jdk"] / "release").read_text(), "JDK 17 is required")
require((roots["gradle"] / "lib/gradle-launcher-8.9.jar").is_file(), "Gradle 8.9 is required")
environment = dict(JAVA_HOME=roots["jdk"], GRADLE_HOME=roots["gradle"], GRADLE_USER_HOME=roots["cache"],
                   ANDROID_HOME=roots["sdk"], WP11_GRADLE_METADATA=roots["metadata"],
                   WP11_AVDMANAGER=tools[0], PREFERANS_CENTRAL_ENDPOINT=supply["central"])
(state / "tool-env").write_text("".join(f"export {key}={shlex.quote(str(value))}\n" for key, value in environment.items()))
write_json(state / "evidence/supply-verification.json", {"inputs_sha256": file_sha(state / "inputs.json"),
           "metadata_sha256": supply["metadata_sha"], "android_and_tool_hash_records": verified,
           "gradle_modules": gradle, "scope": "device_candidate_only"})
PY
  load_tools
  test -r /dev/kvm && test -w /dev/kvm
  timeout --kill-after=5s 30 emulator -accel-check
  (( $(nproc) >= 4 ))
  (( $(df -PB1 "$RUNNER_TEMP" | awk 'NR==2 {print $4}') >= 20 * 1024 * 1024 * 1024 ))
  {
    uname -smr
    nproc
    free -mh
    df -h "$RUNNER_TEMP"
    java -version
    gradle --offline --version
    adb version
    emulator -version
  } > "$evidence/environment.log" 2>&1

  retrieve_predecessor 16493277044 \
    dc3f2c40b1b4cdeb424954091fe3e8b110531815e2f9fddebd6542a03b0b57db \
    8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf 043
  retrieve_predecessor 16566287722 \
    95e053b9af3148cc1e2673eb9acf1c1e9ca2c60193eb8aab5dce2d43fdf0ded8 \
    8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71 044
  retrieve_predecessor 16678323715 \
    ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0 \
    ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca 045
  python3 - <<'PY'
import os
from pathlib import Path
from tools.release_engineering.artifact import APPLICATION_ID, CERTIFICATE, PREDECESSORS, apk_identity, verify_identity
from tools.release_engineering.common import write_json
from tools.wp11_045_upgrade import DELIVERED_045

state = Path(os.environ["WP11_STATE"])
identities = {"0.4.5": DELIVERED_045}
for version_code, (digest, name) in PREDECESSORS.items():
    identities[name] = {"sha256": digest, "application_id": APPLICATION_ID, "version_code": version_code,
                        "version_name": name, "certificate": CERTIFICATE}
for name, identity in identities.items():
    verify_identity(apk_identity(state / "predecessors" / (name.replace(".", "") + ".apk")), identity)
write_json(state / "evidence/predecessors.json", identities)
PY
  git worktree add --detach "$state/build-source" "$source_commit"
  cd "$state/build-source"
  timeout --kill-after=10s 3m cmake -S . -B build -DCMAKE_BUILD_TYPE=Release > "$evidence/assets.log" 2>&1
  timeout --kill-after=10s 6m cmake --build build --parallel 2 --target packed-study >> "$evidence/assets.log" 2>&1
  timeout --kill-after=10s 4m build/packed-study app/src/main/assets >> "$evidence/assets.log" 2>&1
}

build_pair() {
  require_invocation
  load_tools
  test -z "$(git status --porcelain --ignored)"
  cd "$state/build-source"
  [[ "$(git rev-parse HEAD)" == "$source_commit" && "$(git rev-parse HEAD^{tree})" == "$source_tree" ]]
  git diff --exit-code
  test -s "$evidence/supply-verification.json" && test -s "$evidence/predecessors.json"
  [[ -n "$ANDROID_KEYSTORE_BASE64" && -n "$ANDROID_KEYSTORE_PASSWORD" && -n "$ANDROID_KEY_ALIAS" ]]
  mkdir -m 700 "$state/pair"
  test ! -e gradle/verification-metadata.xml
  key=$state/permanent.p12
  trap 'rm -f -- "$key" gradle/verification-metadata.xml' EXIT
  printf '%s' "$ANDROID_KEYSTORE_BASE64" | base64 --decode > "$key"
  unset ANDROID_KEYSTORE_BASE64
  PREFERANS_KEYSTORE="$key" java .github/scripts/VerifySigningKey.java > "$evidence/signing-validation.log"
  mkdir -p gradle
  cp -- "$WP11_GRADLE_METADATA" gradle/verification-metadata.xml
  env GITHUB_SHA="$source_commit" PREFERANS_PERMANENT_SIGNING=1 PREFERANS_KEYSTORE="$key" \
    timeout --kill-after=20s 15m gradle --offline --no-daemon --dependency-verification strict \
      :app:testDebugUnitTest :app:assembleDebug :app:assembleDebugAndroidTest > "$evidence/build.log" 2>&1
  rm -f -- "$key" gradle/verification-metadata.xml
  unset ANDROID_KEYSTORE_PASSWORD ANDROID_KEY_ALIAS
  git diff --exit-code
  grep -F "SOURCE_REVISION = \"$source_commit\"" app/build/generated/source/buildConfig/debug/org/preferanslab/BuildConfig.java \
    > "$evidence/build-source.log"
  cp -- app/build/outputs/apk/debug/app-debug.apk "$state/pair/app.apk"
  cp -- app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk "$state/pair/instrumentation.apk"
  test -d app/build/test-results/testDebugUnitTest
  mkdir -p "$evidence/gradle-unit-tests"
  cp -- app/build/test-results/testDebugUnitTest/TEST-*.xml "$evidence/gradle-unit-tests/"
  export WP11_STATE="$state"
  python3 - <<'PY'
import os
from pathlib import Path
from tools.release_engineering.artifact import APPLICATION_ID, CERTIFICATE, apk_identity, expected_product, verify_identity
from tools.release_engineering.common import write_json
from tools.release_engineering.evidence import Repository

state = Path(os.environ["WP11_STATE"])
repository = Repository(Path.cwd())
source = repository.candidate(repository.git("rev-parse", "HEAD").decode().strip())
app = verify_identity(apk_identity(state / "pair/app.apk"), expected_product(repository, source))
tests = verify_identity(apk_identity(state / "pair/instrumentation.apk", instrumentation=True),
                        {"application_id": APPLICATION_ID + ".test", "certificate": CERTIFICATE})
write_json(state / "pair/manifest.json", {"version": 1, "candidate": source, "app": app,
           "instrumentation": tests, "workflow_commit": os.environ["GITHUB_WORKFLOW_SHA"],
           "provider_run": os.environ["GITHUB_RUN_ID"], "scope": "device_candidate_only",
           "independent_acceptance": False})
PY
  (cd "$state/pair" && sha256sum app.apk instrumentation.apk manifest.json > SHA256SUMS)
  cp -- "$state/pair/manifest.json" "$evidence/built-pair.json"
}

run_device() {
  require_invocation
  load_tools
  test -z "$(git status --porcelain --ignored)"
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  export ANDROID_AVD_HOME="$state/avd"
  mkdir -m 700 "$ANDROID_AVD_HOME"
  timeout --kill-after=8s 180 "$WP11_AVDMANAGER" create avd -n wp11-008 -k 'system-images;android-35;google_apis;x86_64' \
    -d pixel_6 <<< 'no'
  emulator -avd wp11-008 -port 5554 -no-window -gpu swiftshader_indirect -noaudio -no-boot-anim -no-snapshot-load \
    > "$evidence/emulator.log" 2>&1 &
  emulator_pid=$!
  printf '%s\n' "$emulator_pid" > "$evidence/emulator.pid"
  trap 'adb -s emulator-5554 emu kill >/dev/null 2>&1 || true; kill "$emulator_pid" 2>/dev/null || true; wait "$emulator_pid" || true' EXIT
  export ANDROID_SERIAL=emulator-5554
  timeout --kill-after=8s 6m bash -c \
    'adb wait-for-device; while [[ "$(adb shell getprop sys.boot_completed | tr -d "\r")" != 1 ]]; do sleep 2; done'
  adb shell input keyevent 82 || true
  for key in ro.build.version.sdk ro.build.fingerprint ro.product.cpu.abilist; do
    adb shell getprop "$key"
  done > "$evidence/device-profile.log"
  adb shell wm size >> "$evidence/device-profile.log"
  adb shell wm density >> "$evidence/device-profile.log"
  [[ "$(adb shell getprop ro.build.version.sdk | tr -d '\r')" == 35 ]]
  mkdir -m 700 "$evidence/processes"
  for entry in migration:5400 compatibility:1080 ui:2100 saf-wp10:2700; do
    label=${entry%:*}
    seconds=${entry#*:}
    python3 tools/verify_process.py start "$state/process-$label" --timeout "$seconds" -- \
      python3 "$driver" --stage "$label" --state "$state" > /dev/null
    while :; do
      python3 tools/verify_process.py status "$state/process-$label" | tee "$evidence/$label-process.json"
      current=$(jq -r .state "$evidence/$label-process.json")
      case "$current" in
        success|process-failed|process-timeout|monitor-failed|monitor-missing) break ;;
      esac
      sleep 15
    done
    mkdir -m 700 "$evidence/processes/$label"
    for diagnostic in plan.json status.json stdout.log stderr.log supervisor.log; do
      src="$state/process-$label/$diagnostic"
      if [[ -f "$src" ]]; then cp -- "$src" "$evidence/processes/$label/"; fi
    done
    [[ "$current" == success ]]
  done
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  test "$(jq -r '.executed_count' "$evidence/inventory-result.json")" = 52
  printf '%s\n' 'Device acceptance candidate observations complete. Independent decision pending.' \
    > "$state/pair/HANDOFF.txt"
}

case "$1" in
  qualify) qualify_inputs ;;
  build) build_pair ;;
  device) run_device ;;
  *) exit 2 ;;
esac
