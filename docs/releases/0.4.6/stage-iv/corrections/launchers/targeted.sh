#!/usr/bin/env bash
set -euo pipefail
bash tests/host-verification/compile-java.sh
bash tests/host-verification/run-host.sh org.preferanslab.StageFourExperimentVerification org.preferanslab.StageFourTriageVerification
