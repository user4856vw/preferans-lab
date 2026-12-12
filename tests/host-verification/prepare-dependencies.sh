#!/usr/bin/env bash
set -euo pipefail
harness_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
cd -- "$harness_dir/../.."
exec env PYTHONDONTWRITEBYTECODE=1 python3 tools/release_guard.py dependencies host "$@"
