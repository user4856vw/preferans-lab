#!/usr/bin/env bash
set -euxo pipefail
work="$1"
deps="$HOST_VERIFICATION_DEPS_DIR"
includes="$PREFERANS_JNI_HEADERS"
export HOST_VERIFICATION_WORK_DIR="$work"
export PYTHONDONTWRITEBYTECODE=1
cmake -S . -B "$work/native" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel 2 --target pref upstream
c++ -std=c++20 -O3 -fPIC -shared -pthread -DCONSOLE -DFINAL_RELEASE \
  -I src -I vendor/solver -I "$includes" -I "$includes/linux" \
  src/android.cpp src/training_position_android.cpp src/table_android.cpp src/competitive_android.cpp \
  src/pickup_advice_android.cpp src/device_android.cpp \
  "$work/native/libpref.a" "$work/native/libupstream.a" -o "$work/libpreferans_jni.so"
bash tests/host-verification/compile-java.sh
printf -v classpath '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/android.jar \
  "$deps"/downloads/junit-4.13.2.jar "$deps"/downloads/hamcrest-core-1.3.jar
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${classpath%:}:$work/classes" -d "$work/classes" \
  tests/host-verification/HostTestRunner.java tests/host-verification/StageThreeQualificationVerification.java
