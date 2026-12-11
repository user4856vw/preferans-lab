#!/usr/bin/env bash
set -euo pipefail
mkdir -p ui-proof
tasks=(:app:testDebugUnitTest :app:assembleDebug :app:assembleDebugAndroidTest)
# Prefer the restored cache; a cache miss is not a reason to start an emulator.
if gradle --offline --no-daemon "${tasks[@]}" 2>&1 | tee ui-proof/build-offline.txt; then
  echo primary > ui-proof/central-endpoint.txt
else
  if ! grep -Eqi 'no cached version|not available for offline mode|no cached resource|offline mode' ui-proof/build-offline.txt; then
    echo "::error::Offline build failed without evidence of missing dependencies"
    exit 1
  fi
  endpoint=primary
  for attempt in 1 2 3; do
    log="ui-proof/build-attempt-$attempt.txt"
    if PREFERANS_CENTRAL_ENDPOINT="$endpoint" gradle --no-daemon "${tasks[@]}" 2>&1 | tee "$log"; then
      printf '%s\n' "$endpoint" > ui-proof/central-endpoint.txt
      break
    fi
    if ! grep -Eq 'Received status code (429|500|502|503|504) from server' "$log"; then
      echo "::error::Non-transient build failure"
      exit 1
    fi
    if [[ "$attempt" == 3 ]]; then
      echo "::error::Dependency acquisition exhausted"
      exit 1
    fi
    if grep -Eq 'https://repo.maven.apache.org/maven2/.*Received status code (429|500|502|503|504)' "$log"; then
      endpoint=alternate
    fi
    sleep "$((60 * attempt))"
  done
fi
# Confirm the exact task graph can run without the network.
export PREFERANS_CENTRAL_ENDPOINT="$(cat ui-proof/central-endpoint.txt)"
gradle --offline --no-daemon "${tasks[@]}"
sha256sum app/build/outputs/apk/debug/app-debug.apk > ui-proof/prebuilt-apk.sha256
if [[ "${PREFERANS_PERMANENT_SIGNING:-0}" == 1 ]]; then
  bash .github/scripts/verify-apk-certificate.sh app/build/outputs/apk/debug/app-debug.apk ui-proof/prebuilt-signing-certificate.txt
fi
