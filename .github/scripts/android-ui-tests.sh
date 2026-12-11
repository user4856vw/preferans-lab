#!/usr/bin/env bash
# Keep independent exit statuses and reports. The emulator action launches
# this script in one shell, rather than one subshell per YAML script line.
set -u
export PREFERANS_CENTRAL_ENDPOINT="$(cat ui-proof/central-endpoint.txt)" || exit 1
sha256sum -c ui-proof/prebuilt-apk.sha256 || exit 1
mkdir -p ui-proof test-evidence/resources test-evidence/gameplay test-evidence/diagnostics
adb shell rm -rf /data/local/tmp/preferans-ui-proof
# Capture the APK identity reported by the running instrumentation process,
# rather than inferring it from a Gradle build or a Git revision.
adb logcat -c || exit 1
adb logcat -v raw -s PreferansApkProof:I '*:S' > ui-proof/installed-apk-hashes.txt &
proof_pid=$!
trap 'kill "$proof_pid" 2>/dev/null || true; wait "$proof_pid" 2>/dev/null || true' EXIT
# Android first-use immersive education intercepts actual touch events on
# fresh emulators. Acknowledge it in the test fixture, not production.
adb shell settings put secure immersive_mode_confirmations confirmed || exit 1
adb shell settings get secure immersive_mode_confirmations | tee ui-proof/immersive-confirmation.txt
gradle --offline --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.DeviceResourceTest
resource_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/resources/ || true
rm -rf app/build/outputs/androidTest-results/connected
gradle --offline --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.TableSmokeTest
gameplay_rc=$?
# Failure listener captures the actual orientation before this reset.
adb shell settings put system user_rotation 0
adb shell settings put system accelerometer_rotation 1
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/gameplay/ || true
rm -rf app/build/outputs/androidTest-results/connected
gradle --offline --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.EngineDiagnosticsTest
diagnostics_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/diagnostics/ || true
rm -rf app/build/outputs/androidTest-results/connected
mkdir -p test-evidence/mascot
gradle --offline --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.MascotTest
mascot_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/mascot/ || true
# Verify the real home and table navigation again with enlarged system fonts.
# Preserve and restore the emulator setting even on test failure.
original_font_scale=$(adb shell settings get system font_scale | tr -d '\r')
adb shell settings put system font_scale 1.3
mkdir -p test-evidence/large-text
rm -rf app/build/outputs/androidTest-results/connected
gradle --offline --no-daemon :app:connectedDebugAndroidTest '-Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.TableSmokeTest#homeMenuTextFits,org.preferanslab.TableSmokeTest#tableHeaderLiveBothModes,org.preferanslab.TableSmokeTest#completedReviewReadOnlyAndUnplayedPolicy'
font_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/large-text/ || true
adb shell cp /data/local/tmp/preferans-ui-proof/00-home-menu.png /data/local/tmp/preferans-ui-proof/00-home-menu-large-text.png || true
if [[ "$original_font_scale" == "null" ]]; then adb shell settings delete system font_scale; else adb shell settings put system font_scale "$original_font_scale"; fi
adb pull /data/local/tmp/preferans-ui-proof/. ui-proof/ || true
adb logcat -d > ui-proof/logcat.txt || true
printf 'Resource discovery exit: %s\nGameplay exit: %s\n' "$resource_rc" "$gameplay_rc" | tee ui-proof/test-status.txt
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  printf '## Android verification\n\n- Device resource discovery: exit %s\n- Gameplay and information boundaries: exit %s\n' "$resource_rc" "$gameplay_rc" >> "$GITHUB_STEP_SUMMARY"
fi
printf "Large-text layout exit: %s\n" "$font_rc" | tee -a ui-proof/test-status.txt
printf "Engine diagnostics exit: %s\n" "$diagnostics_rc" | tee -a ui-proof/test-status.txt
if [ "$resource_rc" -ne 0 ] || [ "$gameplay_rc" -ne 0 ] || [ "$font_rc" -ne 0 ] || [ "$diagnostics_rc" -ne 0 ] || [ "$mascot_rc" -ne 0 ]; then exit 1; fi
# All five instrumentation invocations must have tested the same binary.
# APK proof is generated inside the target process from ApplicationInfo.sourceDir.
kill "$proof_pid" 2>/dev/null || true
wait "$proof_pid" 2>/dev/null || true
apk=app/build/outputs/apk/debug/app-debug.apk
test -f "$apk" || exit 1
sha256sum -c ui-proof/prebuilt-apk.sha256 || exit 1
expected=$(sha256sum "$apk" | awk '{print $1}') || exit 1
count=$(grep -c '^installed-sha256=' ui-proof/installed-apk-hashes.txt || true)
if [ "$count" -ne 5 ] || grep '^installed-sha256=' ui-proof/installed-apk-hashes.txt | grep -Fxv "installed-sha256=$expected"; then
  echo "APK identity verification failed: expected five invocations of $expected; got $count" >&2
  cat ui-proof/installed-apk-hashes.txt >&2
  exit 1
fi
if [[ "${PREFERANS_PERMANENT_SIGNING:-0}" == 1 ]]; then
  signer=$(find "$ANDROID_HOME/build-tools" -name apksigner -type f | sort -V | tail -1)
  test -x "$signer" || exit 1
  "$signer" verify --print-certs "$apk" > ui-proof/signing-certificate.txt || exit 1
  fingerprint=$(sed -n 's/^Signer #1 certificate SHA-256 digest: //p' ui-proof/signing-certificate.txt | tr -d ':' | tr '[:lower:]' '[:upper:]')
  [[ "$fingerprint" == AC5CF8ECDF5E6078E1C3628739F2268A59D447298235E9C410200FA32BC0DBE0 ]] || exit 1
fi
mkdir -p verified-apk
cp "$apk" verified-apk/app-debug.apk || exit 1
(cd verified-apk && sha256sum app-debug.apk > SHA256SUMS && sha256sum -c SHA256SUMS) || exit 1
printf '%s\n' "${GITHUB_SHA:-local-unidentified}" > verified-apk/SOURCE_REVISION
cp ui-proof/installed-apk-hashes.txt verified-apk/
if [[ "${PREFERANS_PERMANENT_SIGNING:-0}" == 1 ]]; then cp ui-proof/signing-certificate.txt verified-apk/ || exit 1; fi
printf 'Verified installed APK SHA-256: %s (%s instrumentation invocations)\n' "$expected" "$count" | tee -a ui-proof/test-status.txt
