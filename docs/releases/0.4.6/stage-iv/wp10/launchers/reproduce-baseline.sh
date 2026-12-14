#!/usr/bin/env bash
# Run in the unchanged accepted WP8–WP9 source worktree.
set -euo pipefail
proof=$1
evidence=$2
bash "$evidence/launchers/build-pinned-host.sh" "$proof"
cp "$evidence/raw/controls/unchanged-candidate-probe.java" "$proof/StageTenCompatibilityVerification.java"
deps=$HOST_VERIFICATION_DEPS_DIR
printf -v jars '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${jars%:}:$proof/classes" -d "$proof/classes" \
    "$proof/StageTenCompatibilityVerification.java"
exec java --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$proof" -Drobolectric.offline=true \
    -Drobolectric.dependency.dir="$deps/host-sdk" -cp "$proof/classes:${jars%:}" \
    org.preferanslab.HostTestRunner org.preferanslab.StageTenCompatibilityVerification
