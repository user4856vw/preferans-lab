# Reproduce OTK-WP10-CORRECT-002

Use the existing pinned offline dependency cache, JDK 21, Linux JNI headers, GCC C++20, CMake, jq and Python. Set `HOST_VERIFICATION_DEPS_DIR` and `PREFERANS_JNI_HEADERS` to absolute paths. The original source probe and launcher are sealed byte for byte in the first corrective checkpoint. The final evidence has its own seal, exact process plans and child exit records.

```bash
candidate=44ffadc1e81047adb1861de376a842869851b926
tree=b0e555cc92feec4912de29b6a10f554ce96be93c
baseline=03f2d3c70e1a0f25a5eee8419a7ea16ab06a750a
baseline_evidence=58c026adc6bb70dee14e0798121ec250bf5cbf24
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
prefix=docs/releases/0.4.6/stage-iv/wp10/corrections
proof=$(mktemp -d)
# Skip fetch when the offline transfer already contains the required refs.
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iii-otk-001 refs/heads/review/stage-iv-otk-002 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$proof/final-clean" "$candidate"
git worktree add --detach "$proof/original" "$baseline"
git worktree add --detach "$proof/stage-ii" "$stage_ii"
git archive "${EVIDENCE_COMMIT:?Set the corrective evidence ref}" "$prefix" | tar -xf - -C "$proof"
original="$proof/$prefix/baseline"
results="$proof/$prefix/final"
(cd "$original" && sha256sum --strict -c SHA256SUMS)
(cd "$results" && sha256sum --strict -c SHA256SUMS)
test "$(git rev-parse "$EVIDENCE_COMMIT^")" = "$candidate"
test "$(git rev-parse "$candidate^{tree}")" = "$tree"
git merge-base --is-ancestor "$baseline_evidence" "$candidate"
git show "$baseline_evidence:$prefix/baseline/inputs/OtkWp10InterimBaselineProbe.java" |
  sha256sum -c <(printf '%s  -\n' ca5a3c904733307f2438b5fbbd2491907025199efde6de9c2cd4927b6a2f37cb)
test "$(git hash-object "$proof/final-clean/tests/host-verification/OtkStageFourArchiveProbe.java")" = a10b38a5f254f87fa4d5800f8ed8ee9127819b63
export JAVA_TOOL_OPTIONS="-Duser.home=$proof/java-home"
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$proof/final-clean/tests/host-verification/dependencies.sha256")
```

The baseline probe discovers five cases and has three intended failures. The same probe on the correction passes all three R02 cases. Its two legacy R01 assertions still expect the retired row in the current-only count. The permanent R01 tests check both active and retired counts.

```bash
mkdir -p "$proof/probe-original/inputs" "$proof/probe-original/results" \
         "$proof/probe-corrected/inputs" "$proof/probe-corrected/results"
cp "$original/inputs/"{OtkWp10InterimBaselineProbe.java,run-probe.sh} "$proof/probe-original/inputs/"
cp "$original/inputs/"{OtkWp10InterimBaselineProbe.java,run-probe.sh} "$proof/probe-corrected/inputs/"
cd "$proof/original"
bash "$results/launchers/build-pinned-host.sh" "$proof/jni"
python3 tools/verify_process.py start "$proof/original-process" --timeout 150 -- \
  bash "$proof/probe-original/inputs/run-probe.sh" "$proof/probe-original" "$proof/jni/libpreferans_jni.so"
cd "$proof/final-clean"
python3 tools/verify_process.py start "$proof/corrected-original-probe-process" --timeout 150 -- \
  bash "$proof/probe-corrected/inputs/run-probe.sh" "$proof/probe-corrected" "$proof/jni/libpreferans_jni.so"
```

The native sources and toolchain inputs are unchanged from the baseline. The original-probe rerun can reuse that JNI build. Run the required clean-scope and supplemental checks on the final source.

```bash
cd "$proof/final-clean"
test -z "$(git status --porcelain --ignored)"
python3 tools/verify_process.py start "$proof/final-local-process" --timeout 1000 -- \
  bash "$results/launchers/verify-local-host-first.sh" "$proof/final-local"
python3 tools/verify_process.py start "$proof/final-research-process" --timeout 1000 -- \
  python3 tools/verify_stage_two_research.py "$proof/final-research"
```

After successful local and research execution, reconcile the exact inventories and run the paired and corpus qualification controls.

```bash
python3 "$results/check-inventory.py" "$proof/final-clean" "$proof/final-local" "$proof/final-research" > "$proof/inventory.json"
python3 tools/verify_process.py start "$proof/final-supplemental-process" --timeout 1000 -- \
  bash tests/verify_stage_three_qualification.sh "$proof/final-supplemental" \
  "$proof/stage-ii" "$proof/final-local/migration-local"
```

After the supplemental scope succeeds, use its exact candidate JNI and host classes. The recorded successful retirement run reused the compiled final targeted host classes and the unchanged JNI library. Both inputs are identified by their source executions. The retirement campaign runs close and reset each across two verified writer interruptions and two fresh recoveries. Run it with an idle host or one active JVM processor for reliable cold-start readiness.

```bash
mkdir -p "$proof/retained-inputs/probe-source" "$proof/final-phase"
cp "$results/launchers/run-pinned-otk-probe.py" "$proof/retained-inputs/"
git show 2528df290ead35b5e9b4ce117e8e2174a935dbdf:review-probes/stage-iii/OtkStageThreeProbe.java \
  > "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java"
ln -s "$proof/final-supplemental/build-java" "$proof/retained-inputs/host-build"
python3 tools/verify_process.py start "$proof/retained-process" --timeout 540 -- \
  bash "$results/launchers/run-retained.sh" "$proof"
python3 tools/verify_process.py start "$proof/phase-process" --timeout 120 -- \
  bash "$results/launchers/run-phases.sh" "$proof"
JAVA_TOOL_OPTIONS="$JAVA_TOOL_OPTIONS -XX:ActiveProcessorCount=1" \
  python3 tools/verify_process.py start "$proof/retirement-process" --timeout 220 -- \
  python3 tests/verify_wp10_retirement_recovery.py "$proof/final-supplemental/build-java/classes" \
  "$HOST_VERIFICATION_DEPS_DIR" "$proof/retirement-crash"
```

After successful retirement recovery, run the XML reader on the captured disposable test files. Receipt hashes differ between runs because each retired pool gets a new identity.

```bash
python3 "$results/verify-retirement-files.py" "$proof/retirement-crash" > "$proof/retirement-file-comparison.json"
```

Poll the existing status directory after an interface timeout. The final evidence reader checks recorded exits, case inventory and actual artifacts.

```bash
python3 tools/verify_process.py status "$proof/final-local-process"
python3 "$results/verify-corrections.py" "$results" "$original" > "$proof/verified.json"
cmp "$results/verification.json" "$proof/verified.json"
```
