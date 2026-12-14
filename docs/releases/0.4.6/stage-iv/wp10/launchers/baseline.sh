#!/usr/bin/env bash
set -euo pipefail
base=$1
source /workspace/work/otk-siv-archive-003/local-toolchain.sh
scratch=$base/baseline-probe
# Prior JNI libraries were built from this exact pinned source. Java is rebuilt from the baseline.
ln -sf /workspace/work/otk-siv-archive-003/final-supplemental/build-java/libpreferans_jni.so "$scratch/libpreferans_jni.so"
export HOST_VERIFICATION_WORK_DIR=$scratch
export JAVA_TOOL_OPTIONS="-Duser.home=$scratch/user"
bash tests/host-verification/compile-java.sh
deps=$HOST_VERIFICATION_DEPS_DIR
cp="$scratch/classes:$deps/host-deps/*:$deps/downloads/*"
printf -v compilecp "%s:" "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
set -x
java com.sun.tools.javac.Main -encoding UTF-8 -cp "$scratch/classes:${compilecp%:}" -d "$scratch/classes" tests/host-verification/HostTestRunner.java "$scratch/StageTenCompatibilityVerification.java"
java --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$scratch" -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps/host-sdk" -cp "$cp" org.preferanslab.HostTestRunner org.preferanslab.StageTenCompatibilityVerification
