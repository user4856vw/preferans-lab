# Reproduce OTK-SIV-ARCHIVE-003

Use the existing checksum-verified offline host cache, JDK 21, Linux JNI headers, GCC C++20, CMake and Python. Set absolute paths for `HOST_VERIFICATION_DEPS_DIR` and `PREFERANS_JNI_HEADERS`. The process plans record the original command and environment. The exact reviewer source is `f70f3951549dcda4b9b2a3c13cb88ae0be29c6e5`, blob `a10b38a5f254f87fa4d5800f8ed8ee9127819b63`. [Reviewer input](https://github.com/user4856vw/preferans-lab/blob/f70f3951549dcda4b9b2a3c13cb88ae0be29c6e5/review-probes/stage-iv/OtkStageFourArchiveProbe.java)

```bash
candidate=5ca6c4ee8cb6de816b492dcdc6607288f1646dd0
baseline=19ec48086380358c2f767179fc9e5f70780184ff
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
reviewer=f70f3951549dcda4b9b2a3c13cb88ae0be29c6e5
proof=$(mktemp -d)
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iv-otk-002 refs/heads/review/stage-iii-otk-001 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$proof/baseline" "$baseline"
git worktree add --detach "$proof/final-clean" "$candidate"
git worktree add --detach "$proof/stage-ii" "$stage_ii"
prefix=docs/releases/0.4.6/stage-iv/archive-corrections/final
git archive "$EVIDENCE_COMMIT" "$prefix" | tar -xf - -C "$proof"
evidence="$proof/$prefix"
(cd "$evidence" && sha256sum --strict -c SHA256SUMS)
python3 "$evidence/verify-archive-corrections.py" "$evidence" > "$proof/verified.json"
cmp "$evidence/verification.json" "$proof/verified.json"
mkdir -p "$proof/probe-source"
git show "$reviewer:review-probes/stage-iv/OtkStageFourArchiveProbe.java" > "$proof/probe-source/OtkStageFourArchiveProbe.java"
test "$(git hash-object "$proof/probe-source/OtkStageFourArchiveProbe.java")" = a10b38a5f254f87fa4d5800f8ed8ee9127819b63
export JAVA_TOOL_OPTIONS="-Duser.home=$proof/java-home"
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$proof/final-clean/tests/host-verification/dependencies.sha256")
```

Reproduce the baseline first. The exact probe is expected to compile, execute five cases and exit 1. Each failed case has a named assertion identifying one of the reviewed defects.

```bash
cd "$proof/baseline"
python3 tools/verify_process.py start "$proof/baseline-process" --timeout 240 -- bash -c '
  set -euo pipefail
  bash "$2/launchers/build-pinned-host.sh" "$1/baseline-build"
  bash "$2/launchers/run-archive-probe.sh" "$1" "$1/baseline-build" "$1/baseline-probe"
' run-unchanged-candidate "$proof" "$evidence"
```

Poll the existing status directory until it reports the terminal exit. Use the clean corrected source for all positive verification. The local verification launcher runs the existing recorded scopes with the host scope ahead of rehearsal to keep disk headroom.

```bash
cd "$proof/final-clean"
test "$(git rev-parse 'HEAD^{tree}')" = a28b347dcaa322d89447bea34ff1a68c874179c6
test -z "$(git status --porcelain --ignored)"
python3 tools/verify_process.py start "$proof/final-full-process" --timeout 840 -- \
  bash "$evidence/launchers/verify-local-host-first.sh" "$proof/final-local"
```

After the local scope succeeds, run research and supplemental comparisons against the same source.

```bash
python3 tools/verify_process.py start "$proof/final-research-process" --timeout 480 -- \
  python3 tools/verify_stage_two_research.py "$proof/final-research"
python3 tools/verify_process.py start "$proof/final-supplemental-process" --timeout 720 -- \
  bash tests/verify_stage_three_qualification.sh "$proof/final-supplemental" \
  "$proof/stage-ii" "$proof/final-local/migration-local"
```

After supplemental verification exits 0, reuse those compiled classes and the existing corrected readiness harness.

```bash
mkdir -p "$proof/retained-inputs/probe-source" "$proof/final-retained" "$proof/final-phase" "$proof/launchers"
cp "$evidence/launchers/"* "$proof/retained-inputs/"
cp "$evidence/launchers/run-archive-probe.sh" "$proof/launchers/"
git show 2528df290ead35b5e9b4ce117e8e2174a935dbdf:review-probes/stage-iii/OtkStageThreeProbe.java \
  > "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java"
test "$(git hash-object "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java")" = 0b17d6c1a464ff99d4c94fd4a459e5ca9962fd97
ln -s "$proof/final-supplemental/build-java" "$proof/retained-inputs/host-build"
python3 tools/verify_process.py start "$proof/final-retained-process" --timeout 540 -- \
  bash "$proof/retained-inputs/run-final-retained.sh" "$proof"
python3 tools/verify_process.py start "$proof/final-phase-process" --timeout 120 -- \
  bash "$proof/retained-inputs/run-phases.sh" "$proof"
```

The corrected reviewer probe must compile and pass all five original methods. The retained sequence includes the batch process-kill test and all ten corrected Stage III sequences. The scope is local host and native verification. Real device execution, signing and upgrade remain separately gated.
