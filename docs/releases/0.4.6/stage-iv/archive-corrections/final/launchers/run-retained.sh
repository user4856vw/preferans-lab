#!/usr/bin/env bash
set -u -o pipefail
base="${1:?Pass the verification root}"
out="$base/final-retained"
input="$base/retained-inputs"
deps="${HOST_VERIFICATION_DEPS_DIR:?Pass verified host cache}"
source=docs/releases/0.4.6/stage-iii/qualification
deadline=$((SECONDS+740))
while ! test -f "$base/final-supplemental/mutation-controls.log"; do
  if ! test "$SECONDS" -lt "$deadline"; then exit 124; fi
  state=$(jq -r '.state' "$base/final-supplemental-process/status.json")
  case "$state" in failed|timed_out|interrupted) printf 'Predecessor %s\n' "$state"; exit 1;; esac
  sleep 2
done
mkdir -p "$out/java-tmp"
export JAVA_TOOL_OPTIONS="$JAVA_TOOL_OPTIONS -Djava.io.tmpdir=$out/java-tmp"
work="$input/host-build"
printf -v jars '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${jars%:}:$work/classes" -d "$work/classes" tests/host-verification/HostTestRunner.java
compile=$?
printf '%s\n' "$compile" > "$out/retained-runner-compile.exit"
if test "$compile" -ne 0; then exit "$compile"; fi
run() {
  local name=$1
  shift
  local code=0
  printf '%s\n' "$name"
  "$@" > "$out/$name.stdout" 2> "$out/$name.stderr" || code=$?
  printf '%s\n' "$code" > "$out/$name.exit"
  return "$code"
}
failed=0
run readiness-controls python3 "$source/test-crash-readiness.py" "$out/readiness-controls" || failed=1
run batch-crash python3 tests/verify_stage_four_recovery.py "$work/classes" "$deps" "$out/batch-crash" || failed=1
run reviewed-probe python3 "$input/run-pinned-otk-probe.py" "$input" "$out" || failed=1
run qualification-crash python3 "$source/check-crash-recovery.py" "$work/classes" "$deps" "$out/qualification-crash" --attempts 10 || failed=1
exit "$failed"
