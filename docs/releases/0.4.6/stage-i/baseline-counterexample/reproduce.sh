#!/usr/bin/env bash
set -euo pipefail
evidence=${1:?provide an external evidence directory}
test_source=${2:?provide the unchanged settings regression source}
mkdir -p "$evidence"
export ATOMIC_EVIDENCE_DIR="$evidence"
export HOST_VERIFICATION_WORK_DIR="$evidence/compiled"
sha256sum "$test_source"
bash tests/host-verification/compile-java.sh
printf -v classpath '%s:' "$HOST_VERIFICATION_WORK_DIR/classes" "$HOST_VERIFICATION_DEPS_DIR"/host-deps/*.jar \
  "$HOST_VERIFICATION_DEPS_DIR"/downloads/*.jar
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${classpath%:}" -d "$HOST_VERIFICATION_WORK_DIR/classes" \
  tests/host-verification/HostTestRunner.java "$test_source"
java -Drobolectric.offline=true -Drobolectric.dependency.dir="$HOST_VERIFICATION_DEPS_DIR/host-sdk" \
  -cp "${classpath%:}" org.preferanslab.HostTestRunner org.preferanslab.StageOneSettingsRendering
