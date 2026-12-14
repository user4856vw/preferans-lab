#!/usr/bin/env bash
# Run from a clean checkout with an external result directory.
set -uo pipefail
out=$(realpath -m "${1:?Provide an evidence directory outside the checkout}")
case "$out/" in "$PWD/"*) printf '%s\n' 'Evidence must be stored outside the checkout.' >&2; exit 2;; esac
export PYTHONDONTWRITEBYTECODE=1
guard=(python3 tools/release_guard.py)
mkdir -p "$out"
results=0
run() {
    local label=$1
    shift
    printf '%s\n' "$label"
    {
        printf 'Command'
        printf ' %q' "$@"
        printf '\n'
        "$@"
        rc=$?
        printf 'Exit status %s\n' "$rc"
        return "$rc"
    } >> "$out/$label.log" 2>&1
}
run source "${guard[@]}" inventory || results=1
run faults "${guard[@]}" record fault --output "$out/fault" || results=1
run native "${guard[@]}" record native --output "$out/native" || results=1
run dependencies "${guard[@]}" record host-dependencies --output "$out/host-dependencies" || results=1
run host "${guard[@]}" record migration-local --timeout 360 --output "$out/migration-local" || results=1
run rehearsal "${guard[@]}" record rehearsal --output "$out/rehearsal" || results=1
for scope in fault native rehearsal host-dependencies migration-local; do
    run "verify-$scope" "${guard[@]}" verify-record "$scope" --output "$out/$scope" || results=1
done
exit "$results"
