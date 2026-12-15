#!/usr/bin/env bash
set -euo pipefail
base=$1
jni=$2
deps=$HOST_VERIFICATION_DEPS_DIR
scratch="$base/build"
mkdir -p "$scratch"
export WP10_INTERIM_RESULTS="$base/results"
export HOST_VERIFICATION_WORK_DIR="$scratch"
export JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-} -Duser.home=$scratch/jvm-user -Djava.io.tmpdir=$scratch"
(cd "$deps" && sha256sum --strict -c "$OLDPWD/tests/host-verification/dependencies.sha256") > "$base/dependencies.log"
sha256sum "$jni" "$base/inputs/OtkWp10InterimBaselineProbe.java"
ln -sf "$jni" "$scratch/libpreferans_jni.so"
bash tests/host-verification/compile-java.sh
printf -v jars '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
set -x
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${jars%:}:$scratch/classes" -d "$scratch/classes" \
    tests/host-verification/HostTestRunner.java "$base/inputs/OtkWp10InterimBaselineProbe.java"
exec java --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$scratch" \
    -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps/host-sdk" -cp "$scratch/classes:${jars%:}" \
    org.preferanslab.HostTestRunner org.preferanslab.OtkWp10InterimBaselineProbe
