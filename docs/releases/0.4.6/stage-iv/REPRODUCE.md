# Reproduce OTK-SIV-IMPLEMENT-001

Use the verified pinned host dependencies, JDK 21, Linux JNI headers, CMake, GCC C++20 and Python 3.12. The local verification uses the existing offline cache. Set absolute locations for `HOST_VERIFICATION_DEPS_DIR` and `PREFERANS_JNI_HEADERS`. Use the source and evidence identities posted in issue #4. The code below uses new disposable worktrees and result directories.

```bash
candidate=b5c5f0d868362d9b5c24bc6963b5008e1666d8e1
start=11b07fae18e46b2cb345e220a2003007c09480fc
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
proof=$(mktemp -d)
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iii-otk-001 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$proof/final-clean" "$candidate"
git worktree add --detach "$proof/baseline" "$start"
git worktree add --detach "$proof/final-stage-ii" "$stage_ii"
git archive "$EVIDENCE_COMMIT" docs/releases/0.4.6/stage-iv | tar -xf - -C "$proof"
evidence="$proof/docs/releases/0.4.6/stage-iv"
(cd "$evidence" && sha256sum --strict -c SHA256SUMS)
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$proof/final-clean/tests/host-verification/dependencies.sha256")
cd "$proof/baseline"
python3 tools/verify_process.py start "$proof/baseline-process" --timeout 840 -- \
  bash release/atomic/verify-local.sh "$proof/baseline-results"
cd "$proof/final-clean"
python3 tools/verify_process.py start "$proof/final-full-process" --timeout 840 -- \
  bash release/atomic/verify-local.sh "$proof/final-local"
python3 tools/verify_process.py start "$proof/final-research-process" --timeout 480 -- \
  python3 tools/verify_stage_two_research.py "$proof/final-research"
```

Check each existing `tools/verify_process.py status` directory until it records a terminal exit. Keep the durable status and raw streams if the client disconnects. After exit 0 from the baseline, full and research commands, check their inventory and run the inherited supplemental checks.

```bash
python3 "$evidence/check-inventory.py" "$proof/final-clean" "$proof/baseline-results" \
  "$proof/final-local" "$proof/final-research"
python3 tools/verify_process.py start "$proof/final-supplemental-process" --timeout 720 -- \
  bash tests/verify_stage_three_qualification.sh "$proof/final-supplemental" \
  "$proof/final-stage-ii" "$proof/final-local/migration-local"
```

After exit 0, reuse those classes and libraries for the unchanged ОТК probe, the corrected Stage III crash sequence and the new batch journal process-kill sequence.

```bash
mkdir -p "$proof/retained-inputs/probe-source" "$proof/final-retained" "$proof/final-phase"
cp "$evidence/launchers/"* "$proof/retained-inputs/"
git show 2528df290ead35b5e9b4ce117e8e2174a935dbdf:review-probes/stage-iii/OtkStageThreeProbe.java \
  > "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java"
test "$(git hash-object "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java")" = 0b17d6c1a464ff99d4c94fd4a459e5ca9962fd97
ln -s "$proof/final-supplemental/build-java" "$proof/retained-inputs/host-build"
export JAVA_TOOL_OPTIONS="-Duser.home=$proof/reviewer-java"
python3 tools/verify_process.py start "$proof/final-retained-process" --timeout 1170 -- \
  bash "$proof/retained-inputs/run-retained.sh" "$proof"
python3 tools/verify_process.py start "$proof/final-phase-process" --timeout 120 -- \
  bash "$proof/retained-inputs/run-phases.sh" "$proof"
```

The evidence directory includes the complete small raw logs and digests for every recorded file. Generated CMake trees, Java classes, native binaries and rehearsal transport archives can be recreated with the commands above. The full regression entry point also compiles and discovers the Android instrumentation. Device execution and signed migration remain WP11 gates.
