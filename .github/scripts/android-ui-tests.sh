#!/usr/bin/env bash
# Keep independent exit statuses and reports. The emulator action launches
# this script in one shell, rather than one subshell per YAML script line.
set -u
mkdir -p ui-proof test-evidence/resources test-evidence/gameplay test-evidence/diagnostics
adb shell rm -rf /data/local/tmp/preferans-ui-proof
# Android first-use immersive education intercepts actual touch events on
# fresh emulators. Acknowledge it in the test fixture, not production.
adb shell settings put secure immersive_mode_confirmations confirmed || exit 1
adb shell settings get secure immersive_mode_confirmations | tee ui-proof/immersive-confirmation.txt
gradle --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.DeviceResourceTest
resource_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/resources/ || true
rm -rf app/build/outputs/androidTest-results/connected
gradle --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.TableSmokeTest
gameplay_rc=$?
# Failure listener captures the actual orientation before this reset.
adb shell settings put system user_rotation 0
adb shell settings put system accelerometer_rotation 1
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/gameplay/ || true
rm -rf app/build/outputs/androidTest-results/connected
gradle --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.EngineDiagnosticsTest
diagnostics_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/diagnostics/ || true
rm -rf app/build/outputs/androidTest-results/connected
mkdir -p test-evidence/mascot
gradle --no-daemon :app:connectedDebugAndroidTest -Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.MascotTest
mascot_rc=$?
cp -R app/build/outputs/androidTest-results/connected/. test-evidence/mascot/ || true
# Verify the real home and table navigation again with enlarged system fonts.
# Preserve and restore the emulator setting even on test failure.
original_font_scale=$(adb shell settings get system font_scale | tr -d '\r')
adb shell settings put system font_scale 1.3
mkdir -p test-evidence/large-text
rm -rf app/build/outputs/androidTest-results/connected
gradle --no-daemon :app:connectedDebugAndroidTest '-Pandroid.testInstrumentationRunnerArguments.class=org.preferanslab.TableSmokeTest#homeMenuTextFits,org.preferanslab.TableSmokeTest#tableHeaderLiveBothModes,org.preferanslab.TableSmokeTest#completedReviewReadOnlyAndUnplayedPolicy,org.preferanslab.TableSmokeTest#poolClosureAndViews'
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
