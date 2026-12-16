#!/usr/bin/env bash
# Proposed manually supervised device-candidate job. No release acceptance is emitted.
set -euo pipefail
umask 077

source_commit=4d4036ef51357056db4e7593023c5c500cd38cb5
source_tree=7eb6a05df9edda7a4cee1ef409975d443b1fb05f
provider_repo=user4856vw/preferans-lab
branch=engineering/0.4.6-wp11-device-candidate-016
state=$RUNNER_TEMP/wp11-device-008
caller=$GITHUB_WORKSPACE/caller
driver=$caller/.github/scripts/wp11-device-008.py
evidence=$state/evidence
supply_dir=$caller/.github/wp11-device-supply-009
supply=$caller/.github/scripts/wp11-device-supply-009.py
public_report=$caller/.github/scripts/wp11-device-evidence-009.py
resolver=$caller/.github/scripts/wp11-device-dependencies.init.gradle
metadata=$supply_dir/verification-metadata.xml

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
  begin_gate_phase "predecessor-$name-download"
  timeout --kill-after=8s 120 gh api "repos/$provider_repo/actions/artifacts/$artifact/zip" > "$zip"
  begin_gate_phase "predecessor-$name-archive"
  printf '%s  %s\n' "$zip_digest" "$zip" | sha256sum --strict -c
  begin_gate_phase "predecessor-$name-apk"
  unzip -p "$zip" app-debug.apk > "$apk"
  printf '%s  %s\n' "$apk_digest" "$apk" | sha256sum --strict -c
  rm -- "$zip"
}

load_tools() {
  # All executable roots have fixed locations under this attempt's verified scratch.
  unset GRADLE_OPTS JAVA_TOOL_OPTIONS JDK_JAVA_OPTIONS _JAVA_OPTIONS
  export JAVA_HOME="$state/toolchain/jdk" GRADLE_HOME="$state/toolchain/gradle"
  export ANDROID_HOME="$state/toolchain/sdk" ANDROID_SDK_ROOT="$state/toolchain/sdk"
  export GRADLE_USER_HOME="$state/dependency-home" WP11_PINNED_MAVEN="$state/maven"
  export ANDROID_USER_HOME="$state/android-user"
  mkdir -p "$ANDROID_USER_HOME" "$state/java-user"
  export JAVA_TOOL_OPTIONS="-Duser.home=$state/java-user"
  export WP11_AVDMANAGER="$ANDROID_HOME/cmdline-tools/19.0/bin/avdmanager"
  export PATH="$JAVA_HOME/bin:$GRADLE_HOME/bin:$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$ANDROID_HOME/build-tools/35.0.0:$ANDROID_HOME/cmake/3.22.1/bin:$PATH"
  export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$GITHUB_WORKSPACE/candidate"
}

supply_step() {
  env -u GH_TOKEN python3 "$supply" "$1" --state "$state" --lock "$supply_dir/supply.json" \
    --metadata "$metadata" --resolver "$resolver"
}

record_gate() {
  local state_value=$1 status=$2
  printf '{"phase":"%s","state":"%s","exit_status":%s}\n' "$phase" "$state_value" "$status" \
    > "$evidence/$gate.pending"
  mv -- "$evidence/$gate.pending" "$evidence/$gate.json"
}

begin_gate_phase() {
  phase=$1
  record_gate active null
}

finish_gate() {
  local code=$1 outcome=passed
  if (( code != 0 )); then outcome=failed; fi
  record_gate "$outcome" "$code"
}

run_unsigned() {
  local command=$1 code=0 outcome=passed
  local receipt="$evidence/unsigned-$command.json"
  shift
  printf '{"state":"active","exit_status":null}\n' > "$receipt.pending"
  mv -- "$receipt.pending" "$receipt"
  "$@" || code=$?
  if (( code != 0 )); then outcome=failed; fi
  printf '{"state":"%s","exit_status":%s}\n' "$outcome" "$code" > "$receipt.pending"
  mv -- "$receipt.pending" "$receipt"
  return "$code"
}

qualify_unsigned_graph() (
  unset GH_TOKEN GITHUB_TOKEN ACTIONS_RUNTIME_TOKEN ANDROID_KEYSTORE_BASE64 ANDROID_KEYSTORE_PASSWORD \
    ANDROID_KEY_ALIAS PREFERANS_KEYSTORE PREFERANS_PERMANENT_SIGNING
  run_unsigned build-checkout git worktree add --detach "$state/build-source" "$source_commit" \
    > "$evidence/build-checkout.log" 2>&1
  (
    run_unsigned build-directory cd "$state/build-source" > "$evidence/build-directory.log" 2>&1
    run_unsigned metadata-absent test ! -e gradle/verification-metadata.xml > "$evidence/metadata-absent.log" 2>&1
    run_unsigned metadata-directory mkdir -p gradle > "$evidence/metadata-directory.log" 2>&1
    run_unsigned metadata-copy cp -- "$metadata" gradle/verification-metadata.xml > "$evidence/metadata-copy.log" 2>&1
    run_unsigned dependency-offline env -u GH_TOKEN timeout --kill-after=15s 3m gradle --offline --no-daemon --max-workers 3 \
      --dependency-verification strict -Pandroid.builder.sdkDownload=false -I "$resolver" \
      :app:wp11ResolveExternalInputs > "$evidence/dependency-offline.log" 2>&1
    run_unsigned unsigned-build-graph env -u GH_TOKEN timeout --kill-after=15s 2m gradle --offline --no-daemon --dry-run \
      --dependency-verification strict -Pandroid.builder.sdkDownload=false -I "$resolver" \
      :app:testDebugUnitTest :app:assembleDebug :app:assembleDebugAndroidTest \
      > "$evidence/unsigned-build-graph.log" 2>&1
  )
  run_unsigned supply-gate supply_step admit > "$evidence/supply-gate.log" 2>&1
)

qualify_inputs() {
  require_invocation
  git remote set-url origin "https://github.com/$provider_repo.git"
  test -z "$(git status --porcelain --ignored)"
  mkdir -m 700 "$state" "$evidence" "$state/predecessors"
  export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PWD"
  gate=qualification
  begin_gate_phase runner-resources
  trap 'finish_gate "$?"' EXIT
  test -r /dev/kvm && test -w /dev/kvm
  (( $(nproc) >= 4 ))
  (( $(df -PB1 "$RUNNER_TEMP" | awk 'NR==2 {print $4}') >= 20 * 1024 * 1024 * 1024 ))
  begin_gate_phase dispatch-identity
  expected_run="$GITHUB_RUN_ID"
  timeout --kill-after=5s 30 gh api \
    "repos/$provider_repo/actions/workflows/436102236/runs?branch=$branch&event=workflow_dispatch&per_page=100" \
    > "$evidence/dispatch-inventory.json"
  jq -e --argjson run "$expected_run" --arg sha "$WP11_CALLER_PIN" \
    '.total_count == 1 and .workflow_runs[0].id == $run and .workflow_runs[0].head_sha == $sha and
     .workflow_runs[0].run_attempt == 1 and .workflow_runs[0].event == "workflow_dispatch"' \
    "$evidence/dispatch-inventory.json" > /dev/null

  begin_gate_phase publisher-inputs
  timeout --kill-after=15s 18m env -u GH_TOKEN -u GITHUB_TOKEN -u ACTIONS_RUNTIME_TOKEN python3 "$supply" materialize \
    --state "$state" --lock "$supply_dir/supply.json" --metadata "$metadata" --resolver "$resolver" \
    > "$evidence/supply-materialize.log" 2>&1
  load_tools
  # The reviewed producer checkout stays clean. Gradle writes only to disposable attempt state.
  begin_gate_phase unsigned-dependency-and-build-graph
  qualify_unsigned_graph
  export WP11_STATE="$state"

  retrieve_predecessor 16493277044 \
    dc3f2c40b1b4cdeb424954091fe3e8b110531815e2f9fddebd6542a03b0b57db \
    8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf 043 > "$evidence/predecessor-043.log" 2>&1
  retrieve_predecessor 16566287722 \
    95e053b9af3148cc1e2673eb9acf1c1e9ca2c60193eb8aab5dce2d43fdf0ded8 \
    8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71 044 > "$evidence/predecessor-044.log" 2>&1
  retrieve_predecessor 16678323715 \
    ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0 \
    ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca 045 > "$evidence/predecessor-045.log" 2>&1
  begin_gate_phase predecessor-identity
  env -u GH_TOKEN python3 - > "$evidence/predecessor-identity.log" 2>&1 <<'PY'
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
  unset GH_TOKEN GITHUB_TOKEN ACTIONS_RUNTIME_TOKEN
  cd "$state/build-source"
  begin_gate_phase native-configure
  timeout --kill-after=10s 3m cmake -S . -B build -DCMAKE_BUILD_TYPE=Release > "$evidence/native-configure.log" 2>&1
  begin_gate_phase native-compile
  timeout --kill-after=10s 6m cmake --build build --parallel 2 --target packed-study > "$evidence/native-compile.log" 2>&1
  begin_gate_phase native-assets
  timeout --kill-after=10s 4m build/packed-study app/src/main/assets > "$evidence/native-assets.log" 2>&1
}

build_pair() {
  require_invocation
  load_tools
  test -z "$(git status --porcelain --ignored)"
  gate=build
  begin_gate_phase supply-recheck
  key=$state/permanent.p12
  trap 'code=$?; rm -f -- "$key"; finish_gate "$code"' EXIT
  supply_step recheck > "$evidence/supply-pre-signing.log" 2>&1
  cd "$state/build-source"
  [[ "$(git rev-parse HEAD)" == "$source_commit" && "$(git rev-parse HEAD^{tree})" == "$source_tree" ]]
  git diff --exit-code
  test -s "$evidence/supply-verification.json" && test -s "$evidence/predecessors.json"
  begin_gate_phase permanent-certificate
  [[ -n "$ANDROID_KEYSTORE_BASE64" && -n "$ANDROID_KEYSTORE_PASSWORD" && -n "$ANDROID_KEY_ALIAS" ]]
  mkdir -m 700 "$state/pair"
  cmp -- "$metadata" gradle/verification-metadata.xml
  printf '%s' "$ANDROID_KEYSTORE_BASE64" | base64 --decode > "$key"
  unset ANDROID_KEYSTORE_BASE64
  PREFERANS_KEYSTORE="$key" java .github/scripts/VerifySigningKey.java > "$evidence/signing-validation.log" 2>&1
  begin_gate_phase signed-build
  env GITHUB_SHA="$source_commit" PREFERANS_PERMANENT_SIGNING=1 PREFERANS_KEYSTORE="$key" \
    timeout --kill-after=20s 15m gradle --offline --no-daemon --dependency-verification strict \
      -Pandroid.builder.sdkDownload=false -I "$resolver" :app:testDebugUnitTest \
      :app:assembleDebug :app:assembleDebugAndroidTest > "$evidence/build.log" 2>&1
  rm -f -- "$key"
  unset ANDROID_KEYSTORE_PASSWORD ANDROID_KEY_ALIAS
  git diff --exit-code
  grep -F "SOURCE_REVISION = \"$source_commit\"" app/build/generated/source/buildConfig/debug/org/preferanslab/BuildConfig.java \
    > "$evidence/build-source.log"
  begin_gate_phase pair-identity
  cp -- app/build/outputs/apk/debug/app-debug.apk "$state/pair/app.apk"
  cp -- app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk "$state/pair/instrumentation.apk"
  test -d app/build/test-results/testDebugUnitTest
  mkdir -p "$evidence/gradle-unit-tests"
  cp -- app/build/test-results/testDebugUnitTest/TEST-*.xml "$evidence/gradle-unit-tests/"
  export WP11_STATE="$state"
  python3 - > "$evidence/pair-identity.log" 2>&1 <<'PY'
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

wait_for_emulator() {
  local pid=$1 deadline=$((SECONDS + $2)) boot
  while (( SECONDS < deadline )); do
    if ! kill -0 "$pid" 2>/dev/null; then
      wait "$pid" || return "$?"
      return 1
    fi
    boot=$(timeout --kill-after=2s 5s adb shell getprop sys.boot_completed 2>/dev/null) || boot=
    if [[ "${boot//$'\r'/}" == 1 ]] && kill -0 "$pid" 2>/dev/null; then
      return 0
    fi
    sleep 2
  done
  return 124
}

finish_device() {
  local code=$1
  finish_gate "$code"
  if [[ -n "${emulator_pid:-}" ]]; then
    timeout --kill-after=2s 8s adb -s emulator-5554 emu kill >/dev/null 2>&1 || true
    kill -KILL "$emulator_pid" 2>/dev/null || true
    wait "$emulator_pid" 2>/dev/null || true
  fi
}

run_device() {
  require_invocation
  load_tools
  test -z "$(git status --porcelain --ignored)"
  unset GH_TOKEN GITHUB_TOKEN ACTIONS_RUNTIME_TOKEN
  gate=device
  begin_gate_phase device-pair
  trap 'finish_device "$?"' EXIT
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  begin_gate_phase device-avd
  export ANDROID_AVD_HOME="$state/avd"
  mkdir -m 700 "$ANDROID_AVD_HOME"
  timeout --kill-after=8s 180 "$WP11_AVDMANAGER" create avd -n wp11-008 -k 'system-images;android-35;google_apis;x86_64' \
    -d pixel_6 > "$evidence/device-avd.log" 2>&1 <<< 'no'
  begin_gate_phase emulator-boot
  export ANDROID_SERIAL=emulator-5554
  "$ANDROID_HOME/emulator/emulator" -avd wp11-008 -port 5554 -no-window -gpu swiftshader_indirect -noaudio -no-boot-anim -no-snapshot-load \
    > "$evidence/emulator.log" 2>&1 &
  emulator_pid=$!
  printf '%s\n' "$emulator_pid" > "$evidence/emulator.pid"
  wait_for_emulator "$emulator_pid" 360
  begin_gate_phase device-profile
  adb shell input keyevent 82 || true
  timeout --kill-after=2s 5s adb shell getprop ro.build.version.sdk > "$evidence/device-profile.log" 2>&1
  [[ "$(tr -d '\r' < "$evidence/device-profile.log")" == 35 ]]
  mkdir -m 700 "$evidence/processes"
  for entry in migration:5400 compatibility:1080 ui:2100 saf-wp10:2700; do
    label=${entry%:*}
    seconds=${entry#*:}
    begin_gate_phase "$label"
    python3 tools/verify_process.py start "$state/process-$label" --timeout "$seconds" -- \
      python3 "$driver" --stage "$label" --state "$state" > /dev/null
    while :; do
      python3 tools/verify_process.py status "$state/process-$label" > "$evidence/$label-process.json"
      jq -c '{state,elapsed_ns,exit_status}' "$evidence/$label-process.json"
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
  begin_gate_phase device-pair-recheck
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
}

case "$1" in
  qualify) qualify_inputs ;;
  build) build_pair ;;
  device) run_device ;;
  redact)
    require_invocation
    export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PWD"
    if [[ -d "$state" ]]; then
      if [[ "${WP11_DEVICE_COMPLETE:-0}" == 1 ]]; then
        env -u GH_TOKEN python3 "$public_report" --state "$state" --require-complete
        printf '%s\n' 'Device acceptance candidate observations complete. Independent decision pending.' \
          > "$state/pair/HANDOFF.txt"
      else
        env -u GH_TOKEN python3 "$public_report" --state "$state"
      fi
    fi
    ;;
  *) exit 2 ;;
esac
