#!/usr/bin/env bash
# Supplemental Stage III checks. Run after the registered local suite in a clean checkout.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
root=$(pwd -P)
out=$(realpath -m "${1:?Supply external evidence directory}")
baseline=$(realpath "${2:?Supply the detached accepted Stage II checkout}")
host=$(realpath "${3:?Supply the migration-local evidence directory from the same checkout}")
deps="${HOST_VERIFICATION_DEPS_DIR:?Supply the pinned host cache}"
includes="${PREFERANS_JNI_HEADERS:-${JAVA_HOME:?Set JAVA_HOME or PREFERANS_JNI_HEADERS}/include}"
case "$out/" in "$root/"*) printf '%s\n' 'Use an output directory outside the checkout.' >&2; exit 2;; esac
test -z "$(git status --porcelain)"
test "$(git -C "$baseline" rev-parse HEAD)" = 21a5030cb7e8811a2f7a2dcf9102aad16268abaf
test -z "$(git -C "$baseline" status --porcelain)"
mkdir -p "$out"/{history,build-java}
run() {
    local label=$1
    shift
    printf '%s\n' "$label"
    {
        printf 'Command'
        printf ' %q' "$@"
        printf '\n'
        local start=$SECONDS rc=0
        "$@" || rc=$?
        printf 'Exit status %s\nDuration seconds %s\n' "$rc" "$((SECONDS-start))"
        return "$rc"
    } > "$out/$label.log" 2>&1
}
run source git show -s --format='%H %T %P' HEAD
run compiler c++ --version
run java java -version
run platform uname -a
run cmake cmake --version
run configure cmake -S . -B "$out/build" -DCMAKE_BUILD_TYPE=Release
run build cmake --build "$out/build" --parallel 2 --target preferans-lab paired-tests
run probe c++ -DQUALIFICATION_START_CHECK -std=c++20 -O2 -pthread -I src tests/stage_three_probe.cpp \
    "$out/build/libpref.a" "$out/build/libupstream.a" -o "$out/probe"
run native-oracles python3 tests/stage_three_oracle.py "$out/probe" "$out/native-oracles.json"
run aggregation python3 tests/stage_three_records.py aggregation "$host" "$out/probe"
run baseline-configure cmake -S "$baseline" -B "$out/baseline-build" -DCMAKE_BUILD_TYPE=Release
run baseline-build cmake --build "$out/baseline-build" --parallel 2 --target preferans-lab
run history python3 tests/stage_three_records.py history "$out/baseline-build/preferans-lab" \
    "$out/build/preferans-lab" "$out/probe" "$out/history"
run performance python3 tests/stage_three_performance.py "$out/probe" "$out/performance"
export HOST_VERIFICATION_WORK_DIR="$out/build-java"
run mutation-jni c++ -std=c++20 -O3 -fPIC -shared -pthread -DCONSOLE -DFINAL_RELEASE \
    -I src -I vendor/solver -I "$includes" -I "$includes/linux" \
    src/android.cpp src/training_position_android.cpp src/table_android.cpp src/competitive_android.cpp src/pickup_advice_android.cpp src/device_android.cpp \
    "$out/build/libpref.a" "$out/build/libupstream.a" -o "$HOST_VERIFICATION_WORK_DIR/libpreferans_jni.so"
run mutation-java bash tests/host-verification/compile-java.sh
run mutation-controls bash tests/host-verification/run-host.sh org.preferanslab.StageThreeQualificationVerification
run mutations python3 tests/stage_three_mutations.py "$root" "$out/build" "$out/probe" \
    "$HOST_VERIFICATION_WORK_DIR/classes" "$deps" "$out/mutations"
