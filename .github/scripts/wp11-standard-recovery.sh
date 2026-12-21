#!/usr/bin/env bash
# Standard SDK and emulator action. Execute the exact #112 application and instrumentation pair.
set -euo pipefail
umask 077
export PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH="$GITHUB_WORKSPACE/candidate"
state="$RUNNER_TEMP/wp11-recovery"
caller="$GITHUB_WORKSPACE/caller"
source=1d0909f9a2c73527a2cf33719bdc32d8d257330f
parent=4d4036ef51357056db4e7593023c5c500cd38cb5
parent_tree=7eb6a05df9edda7a4cee1ef409975d443b1fb05f
tree=4ba4a5f906eac90241fc7098b74242360c42f522
export WP11_STATE="$state"
cd "$GITHUB_WORKSPACE/candidate"
case "$1" in
pair)
  mkdir -p "$state/pair" "$state/diagnostic112" "$state/predecessors" "$state/evidence" "$state/diagnostics"
  timeout --kill-after=8s 120 gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/17391431753/zip" > "$state/pair.zip"
  printf '%s  %s\n' 56302ab9b81ccad7028e31203d14ec4fedfae30a83cb7cbea2841bcde368c2a0 "$state/pair.zip" | sha256sum --strict -c
  unzip -q "$state/pair.zip" -d "$state/pair"
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  test "$(du -sb "$state/pair" | cut -f1)" -le 31457280
  timeout --kill-after=8s 120 gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/17391597124/zip" > "$state/diagnostic112.zip"
  printf '%s  %s\n' 95c172598aa87ce563d38dfd5507262838b839e276550c2baa1991da2f04f690 "$state/diagnostic112.zip" | sha256sum --strict -c
  unzip -q "$state/diagnostic112.zip" -d "$state/diagnostic112"
  (cd "$state/diagnostic112" && sha256sum --strict -c SHA256SUMS)
  jq -e '.candidate.commit == "1d0909f9a2c73527a2cf33719bdc32d8d257330f" and .provider_run == "50688074864" and .workflow_commit == "7955eba0b19bcf89c66717beb597761aee78b689" and .app.sha256 == "0491ffcf4cf8c78b3637bbd4b25fb3163467fc9d8cbf9b80e3a0cd5028573909" and .instrumentation.sha256 == "703f598d098490e97747e9dbd470eade937fd19298e0763d58a4c4872714f283"' "$state/pair/manifest.json"
  jq -e '.targeted_pass == true and .release_qualified == false and .verified_invocation_count == 21 and .required_invocation_count == 21' "$state/diagnostic112/targeted-results.json"
  echo "WP11_PAIR_READY=1" >> "$GITHUB_ENV"
  ;;
prepare)
  test "$(git rev-parse HEAD)" = "$source"
  test "$(git rev-parse HEAD^{tree})" = "$tree"
  test "$(git rev-parse HEAD^)" = "$parent"
  test "$(git rev-parse HEAD^^{tree})" = "$parent_tree"
  diff -u <(printf '%s\n' app/build.gradle app/src/main/java/org/preferanslab/TableActivity.java) <(git diff --name-only "$parent" "$source" | LC_ALL=C sort)
  git remote set-url origin https://github.com/user4856vw/preferans-lab.git
  mkdir -p "$state/evidence" "$state/predecessors"
  python3 "$caller/.github/scripts/test_wp11_recovery.py" -v
  # No application build, instrumentation build, or signing on this runner.
  # The manifest and approved_pair bind the ten overlaid sources, while the
  # remaining instrumentation files must match the pinned candidate.
  python3 - <<'PY'
import json, re, hashlib, os
from pathlib import Path
root = Path(os.environ["GITHUB_WORKSPACE"])
source, caller = root / "candidate", root / "caller"
sub = Path("app/src/androidTest/java/org/preferanslab")
state = Path(os.environ["WP11_STATE"])
provenance = json.loads((state / "pair/instrumentation-provenance.json").read_text())
verified = provenance["test_source_sha256"]
base = {p.relative_to(source).as_posix() for p in (source / sub).glob("*.java")}
files = {p.relative_to(caller).as_posix() for p in (caller / sub).glob("*.java")}
assert files == base | verified.keys() and len(files) == 14
assert all(hashlib.sha256((caller / path).read_bytes()).hexdigest() == digest for path, digest in verified.items())
assert all((caller / path).read_bytes() == (source / path).read_bytes() for path in files - verified.keys())
expected = set(json.loads((source / "docs/releases/0.4.6/stage-iv/wp11/preparation/ANDROID-INVENTORY.json").read_text())["compiled_and_discovered"])
actual = {f"org.preferanslab.{Path(path).stem}#{method}" for path in files
          for method in re.findall(r"@Test\s+public\s+void\s+(\w+)\s*\(", (caller / path).read_text())}
assert actual == expected and len(actual) == 52
print("All 14 exact instrumentation sources and 52 test identities retained; no build")
PY
  ;;
predecessors)
  retrieve() {
    local id="$1" zip_hash="$2" apk_hash="$3" version="$4"
    local zip="$state/predecessors/$version.zip"
    echo "Retrieving predecessor $version (artifact $id)"
    timeout --kill-after=8s 120 gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$id/zip" > "$zip"
    printf '%s  %s\n' "$zip_hash" "$zip" | sha256sum --strict -c
    unzip -p "$zip" app-debug.apk > "$state/predecessors/$version.apk"
    printf '%s  %s\n' "$apk_hash" "$state/predecessors/$version.apk" | sha256sum --strict -c
    rm "$zip"
  }
  retrieve 16493277044 dc3f2c40b1b4cdeb424954091fe3e8b110531815e2f9fddebd6542a03b0b57db 8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf 043
  retrieve 16566287722 95e053b9af3148cc1e2673eb9acf1c1e9ca2c60193eb8aab5dce2d43fdf0ded8 8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71 044
  retrieve 16678323715 ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0 ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca 045
  ;;
device)
  unset GH_TOKEN GITHUB_TOKEN ACTIONS_RUNTIME_TOKEN
  export ANDROID_SERIAL=emulator-5554
  test "$(adb -s "$ANDROID_SERIAL" shell getprop ro.build.version.sdk | tr -d '\r')" = 35
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  entries=(fixture-setup:900 compatibility:1080 probe-home:300 probe-revoke:300 probe-auto:300 probe-ui:300 probe-saf:300 stability:1500 migration:5400 ui:2100 saf-wp10:2700)
  failed=0
  targeted_failed=0
  for entry in "${entries[@]}"; do
    label="${entry%:*}"
    seconds="${entry#*:}"
    # Keep the independent targeted checks and the existing broad-suite admission rule.
    # Still attempt the other independent targeted checks after compatibility failure.
    if [[ "$targeted_failed" == 1 && ( "$label" == migration || "$label" == ui || "$label" == saf-wp10 ) ]]; then
      echo "::notice::Skipping $label: targeted checks did not all pass"
      continue
    fi
    echo "::group::Android $label"
    rc=0
    timeout --kill-after=20s "$seconds" python3 -u "$caller/.github/scripts/wp11-device-008.py" --stage "$label" --state "$state" || rc=$?
    python3 - "$label" "$rc" <<'PY'
import os, sys
from pathlib import Path
from tools.release_engineering.common import write_json
from tools.release_engineering.evidence import Repository
repo = Repository(Path.cwd())
candidate = repo.candidate(repo.git("rev-parse", "HEAD").decode().strip())
code = int(sys.argv[2])
write_json(Path(os.environ["WP11_STATE"]) / "evidence" / (sys.argv[1] + "-process.json"),
           {"candidate": candidate, "state": "success" if code == 0 else "process-timeout" if code == 124 else "process-failed", "exit_status": code})
PY
    echo "::endgroup::"
    if (( rc != 0 )); then
      echo "::error::Android $label failed (exit $rc)"
      # Each broad stage reloads its own snapshot and rechecks the installed pair.
      # Keep the failure fatal while collecting results from independent stages.
      failed=1
      case "$label" in
        fixture-setup) exit "$rc" ;;
        compatibility|probe-*|stability) targeted_failed=1 ;;
      esac
    fi
  done
  (cd "$state/pair" && sha256sum --strict -c SHA256SUMS)
  exit "$failed"
  ;;
diagnostic-report)
  # Report stage outcomes including failures, without exporting raw persistence/hidden cards.
  mkdir -p "$state/diagnostics"
  python3 - <<'PY'
import os
from pathlib import Path
from tools.release_engineering.common import read_json, write_json
state = Path(os.environ["WP11_STATE"])
stages = {}
for name in ("fixture-setup", "compatibility", "probe-home", "probe-revoke", "probe-auto", "probe-ui", "probe-saf", "stability", "migration", "ui", "saf-wp10"):
    path = state / "evidence" / (name + "-process.json")
    stages[name] = read_json(path) if path.is_file() else {"state": "not-observed"}
pair = read_json(state / "pair/manifest.json")
write_json(state / "diagnostics/outcomes.json", {"scope": "diagnostic-only", "release_qualified": False,
           "candidate": pair["candidate"], "app_sha256": pair["app"]["sha256"],
           "instrumentation_sha256": pair["instrumentation"]["sha256"], "stages": stages})
PY
  cp "$state/diagnostic112/targeted-results.json" "$state/diagnostics/prior-run-112-admission.json"
  cd "$state/diagnostics"
  find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS
  sha256sum --strict -c SHA256SUMS
  test "$(du -sb . | cut -f1)" -le 33554432
  ;;
report)
  python3 "$caller/.github/scripts/wp11-device-evidence-009.py" --state "$state"
  cd "$state/public-evidence"
  sha256sum --strict -c SHA256SUMS
  bytes=$(stat -c %s device-observations.json SHA256SUMS | awk '{n+=$1} END{print n}')
  test "$bytes" -le 1048576
  echo "WP11_REPORT_READY=1" >> "$GITHUB_ENV"
  jq -e '.review_ready == true' device-observations.json
  ;;
*) exit 2 ;;
esac
