#!/usr/bin/env bash
set -euo pipefail
base=${1:?Pass verification workspace}
classes=${HOST_VERIFICATION_WORK_DIR:?Pass isolated host classes directory}
bash tests/host-verification/compile-java.sh
test_exit=0
bash tests/host-verification/run-host.sh org.preferanslab.StageFourExperimentVerification \
    org.preferanslab.StageFourTriageVerification org.preferanslab.StageFourArchiveIntegrityVerification || test_exit=$?
printf '%s\n' "$test_exit" > "$base/targeted-final-results/host.exit"
probe_exit=0
bash "$base/launchers/run-archive-probe.sh" "$base" "$classes" "$base/corrected-probe-final" || probe_exit=$?
printf '%s\n' "$probe_exit" > "$base/targeted-final-results/immutable-probe.exit"
test "$test_exit" -eq 0 && test "$probe_exit" -eq 0
