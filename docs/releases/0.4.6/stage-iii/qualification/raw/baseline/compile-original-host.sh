#!/usr/bin/env bash
set -euo pipefail
proof=/workspace/work/046-qualification
source_tests=/workspace/work/046-implementation/tests/host-verification
export HOST_VERIFICATION_DEPS_DIR=/workspace/work/release-baseline/deps
export HOST_VERIFICATION_WORK_DIR="$proof/original-java"
mkdir -p "$HOST_VERIFICATION_WORK_DIR"
includes=/workspace/work/release-toolchain/jni
c++ -std=c++20 -O3 -fPIC -shared -pthread -DCONSOLE -DFINAL_RELEASE \
  -I src -I vendor/solver -I "$includes" -I "$includes/linux" \
  src/android.cpp src/training_position_android.cpp src/table_android.cpp src/competitive_android.cpp src/pickup_advice_android.cpp src/device_android.cpp \
  "$proof/original-build/libpref.a" "$proof/original-build/libupstream.a" -o "$HOST_VERIFICATION_WORK_DIR/libpreferans_jni.so"
bash tests/host-verification/compile-java.sh
deps="$HOST_VERIFICATION_DEPS_DIR"
java com.sun.tools.javac.Main -encoding UTF-8 \
  -cp "$HOST_VERIFICATION_WORK_DIR/classes:$deps/host-deps/*:$deps/downloads/*" \
  -d "$HOST_VERIFICATION_WORK_DIR/classes" "$source_tests/StageThreeQualificationVerification.java"
bash tests/host-verification/run-host.sh org.preferanslab.StageThreeQualificationVerification
