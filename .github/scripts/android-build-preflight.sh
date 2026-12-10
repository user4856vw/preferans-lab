#!/usr/bin/env bash
set -euo pipefail
mkdir -p ui-proof
for attempt in 1 2 3; do
  log="ui-proof/build-attempt-$attempt.txt"
  if gradle --no-daemon :app:assembleDebug :app:assembleDebugAndroidTest 2>&1 | tee "$log"; then
    sha256sum app/build/outputs/apk/debug/app-debug.apk > ui-proof/prebuilt-apk.sha256
    exit 0
  fi
  if ! grep -Eq 'Received status code (429|500|502|503|504) from server' "$log"; then
    echo "::error::Build failed without recognized transient HTTP status"
    exit 1
  fi
  if [[ "$attempt" == 3 ]]; then
    echo "::error::Transient dependency failure persisted after three attempts"
    exit 1
  fi
  delay=$((60 * attempt))
  echo "Transient HTTP failure; retrying after $delay seconds"
  sleep "$delay"
done
