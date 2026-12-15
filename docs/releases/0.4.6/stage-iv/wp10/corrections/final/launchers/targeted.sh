#!/usr/bin/env bash
set -euo pipefail
scratch=$1
shift
source /workspace/work/otk-siv-archive-003/local-toolchain.sh
mkdir -p "$scratch"
export HOST_VERIFICATION_WORK_DIR="$scratch"
export JAVA_TOOL_OPTIONS="-Duser.home=$scratch/user -Djava.io.tmpdir=$scratch"
ln -sf /workspace/work/otk-wp10-implement-001/final-supplemental/build-java/libpreferans_jni.so "$scratch/libpreferans_jni.so"
export PREFERANS_WP10_CORRECT_EVIDENCE="$scratch"
set -x
bash tests/host-verification/compile-java.sh
bash tests/host-verification/run-host.sh "$@"
