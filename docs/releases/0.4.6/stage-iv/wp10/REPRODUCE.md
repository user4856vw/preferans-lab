# Reproduce OTK-WP10-IMPLEMENT-001

Use the verified 54-file host cache, JDK 21, Linux JNI headers, GCC C++20, CMake, jq and Python. The dependency manifest and all dependency bytes remain compatible with the earlier offline transfer. Use a fresh writable output directory outside each checkout. The evidence ref is the commit containing this document. The actual implementation commands, PIDs, status and environment are in `raw/process`.

```bash
candidate=03f2d3c70e1a0f25a5eee8419a7ea16ab06a750a
tree=9ae9a291f76a1b07cc68bb9006d6b0d31a330a01
prior=7383607ef34966f0ca443397994eb20c5511c460
baseline=5ca6c4ee8cb6de816b492dcdc6607288f1646dd0
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
prefix=docs/releases/0.4.6/stage-iv/wp10
proof=$(mktemp -d)
# Omit fetch when the offline transfer already contains these objects and research refs.
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iii-otk-001 refs/heads/review/stage-iv-otk-002 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$proof/final-clean" "$candidate"
git worktree add --detach "$proof/baseline" "$baseline"
git worktree add --detach "$proof/stage-ii" "$stage_ii"
git archive "${EVIDENCE_COMMIT:?Set the evidence ref}" "$prefix" | tar -xf - -C "$proof"
evidence="$proof/$prefix"
(cd "$evidence" && sha256sum --strict -c SHA256SUMS)
test "$(git -C "$proof/final-clean" rev-parse 'HEAD^{tree}')" = "$tree"
test "$(git rev-parse "$EVIDENCE_COMMIT^")" = "$candidate"
git merge-base --is-ancestor "$prior" "$candidate"
test "$(git hash-object "$proof/final-clean/tests/host-verification/OtkStageFourArchiveProbe.java")" = a10b38a5f254f87fa4d5800f8ed8ee9127819b63
export JAVA_TOOL_OPTIONS="-Duser.home=$proof/java-home"
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
(cd "${HOST_VERIFICATION_DEPS_DIR:?Set the verified cache}" && sha256sum --strict -c "$proof/final-clean/tests/host-verification/dependencies.sha256")
```

The unchanged-candidate probe is expected to compile and exit 1 with the named assertion about continuation of an unidentified run. A compiler failure is a failed reproduction.

```bash
cd "$proof/baseline"
python3 tools/verify_process.py start "$proof/baseline-process" --timeout 240 -- \
  bash "$evidence/launchers/reproduce-baseline.sh" "$proof/baseline-build" "$evidence"
```

The final candidate is expected to pass the recorded fault, native, dependency, migration-local and source rehearsal scopes. The local launcher runs the existing scopes with host verification ahead of the source rehearsal to conserve disk space. The Android Java compilation and method discovery happen in migration-local.

```bash
cd "$proof/final-clean"
test -z "$(git status --porcelain --ignored)"
python3 tools/verify_process.py start "$proof/final-full-process" --timeout 1000 -- \
  bash "$evidence/launchers/verify-local-host-first.sh" "$proof/final-local"
python3 tools/verify_process.py start "$proof/final-research-process" --timeout 1000 -- \
  python3 tools/verify_stage_two_research.py "$proof/final-research"
python3 tools/verify_process.py status "$proof/final-full-process"
python3 tools/verify_process.py status "$proof/final-research-process"
```

After the local and research scopes report exit 0, compare their exact test and corpus sets. The supplemental suite uses the exact independently accepted Stage II checkpoint for byte comparisons.

```bash
python3 "$evidence/check-inventory.py" "$proof/final-clean" "$proof/final-local" "$proof/final-research" > "$proof/inventory.json"
python3 tools/verify_process.py start "$proof/final-supplemental-process" --timeout 1000 -- \
  bash tests/verify_stage_three_qualification.sh "$proof/final-supplemental" \
  "$proof/stage-ii" "$proof/final-local/migration-local"
```

After the supplemental scope passes, reuse its JNI and Java build for the retained external probes and process-kill tests. The five exact Stage IV reviewer probes are already in the registered host lane, so they are not added a second time to the reported denominator.

```bash
mkdir -p "$proof/retained-inputs/probe-source" "$proof/final-phase"
cp "$evidence/launchers/run-pinned-otk-probe.py" "$proof/retained-inputs/"
git show 2528df290ead35b5e9b4ce117e8e2174a935dbdf:review-probes/stage-iii/OtkStageThreeProbe.java \
  > "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java"
test "$(git hash-object "$proof/retained-inputs/probe-source/OtkStageThreeProbe.java")" = 0b17d6c1a464ff99d4c94fd4a459e5ca9962fd97
ln -s "$proof/final-supplemental/build-java" "$proof/retained-inputs/host-build"
python3 tools/verify_process.py start "$proof/final-retained-process" --timeout 540 -- \
  bash "$evidence/launchers/run-retained.sh" "$proof"
python3 tools/verify_process.py start "$proof/final-phase-process" --timeout 120 -- \
  bash "$evidence/launchers/run-phases.sh" "$proof"
```

Continue polling the existing status directory on an interface timeout. The source and test invocations are offline. Real Android execution, provider behavior, signing and genuine in-place upgrade are still WP11 release gates.

Measure archive overhead and decode the exported fixtures independently after the main suite succeeds.

```bash
python3 tools/verify_process.py start "$proof/performance-process" --timeout 120 -- \
  bash "$evidence/launchers/measure-recovery.sh" "$evidence" "$proof/final-supplemental/build-java" "$proof/performance"
python3 "$evidence/check-export.py" "$proof/final-local/migration-local"
```
