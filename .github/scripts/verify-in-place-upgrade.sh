#!/usr/bin/env bash
set -euo pipefail
pkg=org.preferanslab
old=ui-proof/upgrade-baseline/app-debug.apk
new=app/build/outputs/apk/debug/app-debug.apk
code=$(awk '/^ *versionCode [0-9]+$/{print $2}' app/build.gradle)
[[ "$code" =~ ^[0-9]+$ ]] && ((code > 10)) || exit 1
{
  adb install "$old"
  adb shell dumpsys package "$pkg" | grep -m1 'versionCode=10 '
  adb shell "run-as $pkg mkdir -p shared_prefs"
  adb shell "run-as $pkg sh -c 'echo upgrade-preservation-044 > files-upgrade-sentinel'"
  adb shell "run-as $pkg sh -c 'echo \"<?xml version=\\\"1.0\\\" encoding=\\\"utf-8\\\" standalone=\\\"yes\\\" ?><map><int name=\\\"auto_advice_mode\\\" value=\\\"1\\\" /></map>\" > shared_prefs/table.xml'"
  adb shell "run-as $pkg cat shared_prefs/table.xml" > ui-proof/upgrade-preferences-before.xml
  adb install -r "$new"
  adb shell dumpsys package "$pkg" | grep -m1 "versionCode=$code "
  test "$(adb shell "run-as $pkg cat files-upgrade-sentinel" | tr -d '\r')" = upgrade-preservation-044
  adb shell "run-as $pkg cat shared_prefs/table.xml" > ui-proof/upgrade-preferences-after.xml
  cmp ui-proof/upgrade-preferences-before.xml ui-proof/upgrade-preferences-after.xml
  echo "PASS: same-package signed 0.4.3 replacement with the current candidate preserves app-private file and preferences"
} 2>&1 | tee ui-proof/upgrade-result.txt
