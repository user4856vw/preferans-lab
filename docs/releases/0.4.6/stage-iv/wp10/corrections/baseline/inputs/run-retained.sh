#!/usr/bin/env bash
set -euo pipefail
base=$1
export HOST_VERIFICATION_WORK_DIR="$base/build"
export JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-} -Duser.home=$base/build/jvm-user -Djava.io.tmpdir=$base/build"
set -x
bash tests/host-verification/run-host.sh org.preferanslab.ArchiveBoundaryVerification
bash tests/host-verification/run-host.sh org.preferanslab.StageTenDataVerification
