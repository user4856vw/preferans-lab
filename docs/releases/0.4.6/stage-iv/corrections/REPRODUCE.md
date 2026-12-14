# Reproduce OTK-SIV-CORRECT-002

Use Git, Python 3.12, JDK 21, Linux JNI headers, GCC C++20 and CMake with the existing offline host cache. The recordings in [raw/process](raw/process) have the exact invocations, deadlines, process identities and durable exits. The source commit and tree were `19ec48086380358c2f767179fc9e5f70780184ff` and `b6f60e098f04b4ffcc1c1d22d534b4b6ae54e079`.

```bash
candidate=19ec48086380358c2f767179fc9e5f70780184ff
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
prior=ce97f2b6725518d16e3a8793ac4cbc0fb8d5e2f7
proof=$(mktemp -d)
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iii-otk-001 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$proof/final-clean" "$candidate"
git worktree add --detach "$proof/stage-ii" "$stage_ii"
prefix=docs/releases/0.4.6/stage-iv/corrections
git archive "$EVIDENCE_COMMIT" "$prefix" | tar -xf - -C "$proof"
evidence="$proof/$prefix"
(cd "$evidence" && sha256sum --strict -c SHA256SUMS)
python3 "$evidence/verify-corrections.py" "$evidence" > "$proof/verified.json"
cmp "$evidence/verification.json" "$proof/verified.json"
```

Set `HOST_VERIFICATION_DEPS_DIR` and `PREFERANS_JNI_HEADERS` to the verified dependency and JNI header directories. Execute from the detached source worktree.

```bash
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
export JAVA_TOOL_OPTIONS="-Duser.home=$proof/java-home"
cd "$proof/final-clean"
test "$(git rev-parse 'HEAD^{tree}')" = b6f60e098f04b4ffcc1c1d22d534b4b6ae54e079
test -z "$(git status --porcelain --ignored)"
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$proof/final-clean/tests/host-verification/dependencies.sha256")
python3 tools/verify_process.py start "$proof/final-full-process" --timeout 840 -- \
  bash release/atomic/verify-local.sh "$proof/final-local"
python3 tools/verify_process.py start "$proof/final-research-process" --timeout 480 -- \
  python3 tools/verify_stage_two_research.py "$proof/final-research"
```

Poll the existing status directories until exit. The full command runs the new correction tests in the existing research lane. After exit 0, build and run the inherited parity, numerical and mutation checks.

```bash
python3 tools/verify_process.py start "$proof/final-supplemental-process" --timeout 720 -- \
  bash tests/verify_stage_three_qualification.sh "$proof/final-supplemental" \
  "$proof/stage-ii" "$proof/final-local/migration-local"
```

Once supplemental verification exits 0, reuse those native and Java outputs for the exact reviewer probe and recovery sequences.

```bash
mkdir -p "$proof/retained-inputs/probe-source" "$proof/final-retained" "$proof/final-phase"
cp "$evidence/launchers/"* "$proof/retained-inputs/"
git show 2528df290ead35b5e9b4ce117e8e2174a935dbdf:review-probes/stage-iii/OtkStageThreeProbe.java \
  > "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java"
test "$(git hash-object "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java")" = 0b17d6c1a464ff99d4c94fd4a459e5ca9962fd97
ln -s "$proof/final-supplemental/build-java" "$proof/retained-inputs/host-build"
python3 tools/verify_process.py start "$proof/final-retained-process" --timeout 540 -- \
  bash "$proof/retained-inputs/run-retained.sh" "$proof"
python3 tools/verify_process.py start "$proof/final-phase-process" --timeout 120 -- \
  bash "$proof/retained-inputs/run-phases.sh" "$proof"
```

For the focused rerun, use the compiled `final-supplemental/build-java` directory as `HOST_VERIFICATION_WORK_DIR`. Set `ATOMIC_EVIDENCE_DIR` to a new result directory. Run the existing host harness with `org.preferanslab.StageFourExperimentVerification org.preferanslab.StageFourTriageVerification`. To reproduce the two negative controls, first copy that verified build to `$proof/targeted-build`, then execute `bash "$evidence/launchers/check-regression-detectors.sh" "$proof"`. The control compiles only disposable variants and expects each corresponding test to fail. The earlier WP8–WP9 evidence seal can be verified from `$prior` independently. Device execution and signing are outside this review correction.
