#!/usr/bin/env bash
set -euo pipefail
base=${1:?Pass verification workspace}
classes="$base/final-supplemental/build-java"
"$BASH" "$base/launchers/run-archive-probe.sh" "$base" "$classes" "$base/final-archive-probe"
"$BASH" "$base/retained-inputs/run-retained.sh" "$base"
