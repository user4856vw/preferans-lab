#!/usr/bin/env bash
set -euo pipefail
evidence=$1
work=$2
output=$3
deps=${HOST_VERIFICATION_DEPS_DIR:?Pass verified host cache}
mkdir -p "$output/classes" "$output/java-tmp"
export JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-} -Djava.io.tmpdir=$output/java-tmp"
printf -v jars '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
set -x
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${jars%:}:$work/classes" -d "$output/classes" \
    "$evidence/StageTenRecoveryMeasurement.java"
exec python3 "$evidence/launchers/measure-child.py" java --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$work" \
    -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps/host-sdk" \
    -cp "$output/classes:$work/classes:${jars%:}" \
    org.preferanslab.HostTestRunner org.preferanslab.StageTenRecoveryMeasurement
