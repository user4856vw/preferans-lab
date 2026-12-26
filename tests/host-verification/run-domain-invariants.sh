#!/usr/bin/env bash
# Run after the existing verified offline Java and JNI build.
set -euo pipefail
cd "$(dirname "$0")/../.."
scratch=$(realpath "${HOST_VERIFICATION_WORK_DIR:?Set path to compiled host classes and JNI}")
deps=$(realpath "${HOST_VERIFICATION_DEPS_DIR:?Set path to verified host dependency cache}")
java_cmd=${HOST_VERIFICATION_JAVA:-java}
for required in "$deps/downloads/android.jar" "$scratch/libpreferans_jni.so" "$scratch/classes"; do
    if [[ ! -e "$required" ]]; then echo "Missing verified host prerequisite: $required" >&2; exit 2; fi
done
printf -v classpath '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar "$scratch/classes"
"$java_cmd" com.sun.tools.javac.Main -encoding UTF-8 -cp "${classpath%:}" -d "$scratch/classes" \
    tests/host-verification/{HostTestRunner,DomainInvariantVerification}.java
"$java_cmd" --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$scratch" \
    -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps/host-sdk" \
    -cp "$scratch/classes:$deps/host-deps/*:$deps/downloads/android.jar:$deps/downloads/junit-4.13.2.jar:$deps/downloads/hamcrest-core-1.3.jar:$deps/downloads/core-1.13.1.jar:$deps/downloads/kotlin-stdlib.jar" \
    org.preferanslab.HostTestRunner org.preferanslab.DomainInvariantVerification
