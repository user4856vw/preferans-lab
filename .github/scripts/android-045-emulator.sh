#!/usr/bin/env bash
# One emulator and one signed build, with separate outcomes for upgrade and UI regression.
set -uo pipefail
mkdir -p test-evidence/migration ui-proof
sha256sum -c ui-proof/prebuilt-apk.sha256 || exit 1
export PYTHONDONTWRITEBYTECODE=1
timeout --kill-after=20s 72m python3 .github/scripts/android-045-migration.py 2>&1 | tee test-evidence/migration.log
migration_rc=${PIPESTATUS[0]}
# The snapshot must be reset before running the pre-existing in-place and UI suite.
if (( migration_rc != 0 )); then
    adb uninstall org.preferanslab.test >/dev/null 2>&1 || true
    adb uninstall org.preferanslab >/dev/null 2>&1 || true
fi
timeout --kill-after=20s 4m bash .github/scripts/verify-in-place-upgrade.sh || exit 1
timeout --kill-after=20s 28m python3 .github/scripts/android-045-migration.py --regression 2>&1 | tee test-evidence/android-ui.log
ui_rc=${PIPESTATUS[0]}
adb pull /data/local/tmp/preferans-ui-proof/. ui-proof/ > ui-proof/proof-extraction.txt 2>&1 || true
printf 'migration=%s android_ui=%s\n' "$migration_rc" "$ui_rc" | tee ui-proof/candidate-exit-status.txt
(( migration_rc == 0 && ui_rc == 0 )) || exit 1
sha256sum -c ui-proof/prebuilt-apk.sha256 || exit 1
mkdir -p verified-apk
cp app/build/outputs/apk/debug/app-debug.apk verified-apk/app-debug.apk || exit 1
(cd verified-apk && sha256sum app-debug.apk > SHA256SUMS && sha256sum -c SHA256SUMS) || exit 1
printf '%s\n' "$GITHUB_SHA" > verified-apk/SOURCE_REVISION
cp ui-proof/prebuilt-signing-certificate.txt verified-apk/
python3 - <<'PY'
import json
from pathlib import Path
proof = json.loads(Path("test-evidence/migration/execution.json").read_text())
with Path("verified-apk/manifest.json").open("w") as f:
    json.dump(proof, f, sort_keys=True, indent=2)
    f.write("\n")
PY
