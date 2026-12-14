#!/usr/bin/env bash
set -euo pipefail
status="${1:?Pass predecessor status path}"
max="${2:?Pass wait deadline seconds}"
shift 2
deadline=$((SECONDS+max))
while test "$SECONDS" -lt "$deadline"; do
  if test -f "$status"; then
    state=$(jq -r '.state' "$status")
    case "$state" in
      success)
        test "$(jq -r '.exit_status' "$status")" = 0
        exec "$@"
        ;;
      starting|running) ;;
      *) printf 'Predecessor %s finished with state %s\n' "$status" "$state" >&2
         exit 1 ;;
    esac
  fi
  sleep 2
done
printf 'Timed out awaiting predecessor status %s\n' "$status" >&2
exit 124
