#!/usr/bin/env bash
set -euo pipefail
mkdir -p ui-proof
rm -f ui-proof/central-endpoint.txt
tasks=(:app:testDebugUnitTest :app:assembleDebug :app:assembleDebugAndroidTest)
case "${PREFERANS_INITIAL_CENTRAL:-primary}" in
  primary) endpoints=(primary alternate mirror) ;;
  mirror) endpoints=(mirror primary alternate) ;;
  *) printf '%s\n' 'Unknown initial Maven Central endpoint.' >&2; exit 2 ;;
esac
run_gradle() {
  local endpoint=$1
  shift
  printf 'Maven Central source %s\n' "$endpoint"
  PREFERANS_CENTRAL_ENDPOINT="$endpoint" timeout --kill-after=20s 6m gradle --no-daemon "$@" "${tasks[@]}"
}
selected=
for endpoint in "${endpoints[@]}"; do
  log="ui-proof/build-offline-$endpoint.txt"
  if run_gradle "$endpoint" --offline 2>&1 | tee "$log"; then
    selected=$endpoint
    break
  fi
  if ! grep -Eqi 'no cached version|not available for offline mode|no cached resource|offline mode' "$log"; then
    printf '%s\n' '::error::Offline build failed without evidence of missing dependencies.'
    exit 1
  fi
done
if [[ -z "$selected" ]]; then
  for endpoint in "${endpoints[@]}"; do
    log="ui-proof/build-online-$endpoint.txt"
    if run_gradle "$endpoint" 2>&1 | tee "$log"; then
      selected=$endpoint
      break
    fi
    if ! grep -Eqi 'Received status code (429|500|502|503|504) from server|Read timed out|Connection reset|Connect timed out' "$log"; then
      printf '%s\n' '::error::Build failed before a recoverable Maven repository response.'
      exit 1
    fi
  done
  if [[ -z "$selected" ]]; then
    printf '%s\n' '::error::Dependency acquisition exhausted all qualified Maven Central endpoints.'
    exit 1
  fi
  run_gradle "$selected" --offline 2>&1 | tee ui-proof/build-verified-offline.txt
fi
printf '%s\n' "$selected" > ui-proof/central-endpoint.txt
sha256sum app/build/outputs/apk/debug/app-debug.apk > ui-proof/prebuilt-apk.sha256
if [[ "${PREFERANS_PERMANENT_SIGNING:-0}" == 1 ]]; then
  bash .github/scripts/verify-apk-certificate.sh app/build/outputs/apk/debug/app-debug.apk ui-proof/prebuilt-signing-certificate.txt
fi
