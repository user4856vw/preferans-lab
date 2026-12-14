#!/usr/bin/env bash
set -euo pipefail
proof=/workspace/work/046-qualification
source_tests=/workspace/work/046-implementation/tests/host-verification
export HOST_VERIFICATION_DEPS_DIR=/workspace/work/release-baseline/deps
export HOST_VERIFICATION_WORK_DIR="$proof/original-java"
mkdir -p "$HOST_VERIFICATION_WORK_DIR"
deps="$HOST_VERIFICATION_DEPS_DIR"
printf -v qualifier_cp '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
java com.sun.tools.javac.Main -encoding UTF-8 \
  -cp "$HOST_VERIFICATION_WORK_DIR/classes:${qualifier_cp%:}" \
  -d "$HOST_VERIFICATION_WORK_DIR/classes" "$source_tests/StageThreeQualificationVerification.java"
bash tests/host-verification/run-host.sh org.preferanslab.StageThreeQualificationVerification
