# Reproduce Stage III qualification

Use a detached worktree at the source identity in [verification.json](verification.json). The accepted Stage II numerical reference is `21a5030cb7e8811a2f7a2dcf9102aad16268abaf` with tree `b180b29da5659b10b9ce20e7bdbb686838e085c8`. Keep the original host dependency cache and use CMake, GCC or a compatible C++20 compiler, OpenJDK with JNI headers and Python 3.12. All commands are local.

```bash
git fetch --no-tags origin engineering/0.4.6-implementation \
  'refs/heads/research/*:refs/remotes/origin/research/*'
proof=$(mktemp -d /tmp/preferans-qualification.XXXXXX)
source=$(python3 -c 'import json; print(json.load(open("docs/releases/0.4.6/stage-iii/qualification/verification.json"))["candidate"]["commit"])')
git worktree add --detach "$proof/source" "$source"
git worktree add --detach "$proof/research" "$source"
git worktree add --detach "$proof/reverse" "$source"
git worktree add --detach "$proof/baseline" 21a5030cb7e8811a2f7a2dcf9102aad16268abaf
export PYTHONDONTWRITEBYTECODE=1
cd "$proof/source"
git rev-parse HEAD 'HEAD^{tree}'
git status --porcelain --ignored
python3 tools/verify_process.py start "$proof/local-process" --timeout 840 -- \
  bash release/atomic/verify-local.sh "$proof/local-results"
python3 tools/verify_process.py start "$proof/research-process" --cwd "$proof/research" --timeout 480 -- \
  python3 tools/verify_stage_two_research.py "$proof/research-results"
python3 tools/verify_process.py start "$proof/reverse-process" --cwd "$proof/reverse" --timeout 420 -- \
  bash release/atomic/verify-host.sh "$proof/reverse-results" --reverse-lanes
python3 tools/verify_process.py status "$proof/local-process"
```

Once the full run reports success, run the supplemental suite from the same source worktree.

```bash
python3 tools/verify_process.py start "$proof/supplemental-process" --timeout 720 -- \
  bash tests/verify_stage_three_qualification.sh "$proof/supplemental-results" "$proof/baseline" \
  "$proof/local-results/migration-local"
python3 tools/verify_process.py status "$proof/supplemental-process"
```

The supervisor records the command, source identity, environment, PID and exit status. Check the existing status directory after an interface timeout. The native performance runner records individual process CPU, peak RSS, timeout and liveness records. Explicit cancellation, supervised timeout and caller timeout have distinct records.

To compare the qualifying revision with the original Stage III candidate, add a detached worktree at `066b36b07f5a54cb0f2106c1893f92e531ead62a`, build `pref` and `upstream`, and compile the original probe from correction commit `73da59cbd3a101e865389bda11969fa8c10c0c08` against those headers and libraries. Its oracle invocation uses `tests/stage_three_oracle.py PROBE RAW.json`. The archive probes in the [baseline evidence](raw/baseline) ran against the same original Java and JNI, with the original five-method qualification class compiled separately. The first dependency classpath error and the corrected invocation are both retained.

From the uploaded evidence commit, check `(cd docs/releases/0.4.6/stage-iii/qualification && sha256sum -c SHA256SUMS)`. Host compilation and reflection discovery identify the existing Android instrumentation methods. Actual Android execution, framework document providers and signed upgrade remain WP11 release gates.

## Supplemental phase and crash probes

The added probes compile against the same candidate libraries from the supplemental run. The two C++ programs exercise exact utility and controlled component stops. The crash probe runs five separate host JVMs using the candidate Java and JNI. The controller kills three staging processes and verifies the recovered data twice.

```bash
base=docs/releases/0.4.6/stage-iii/qualification
out="$proof/supplemental-results"
c++ -std=c++20 -O2 -pthread -I src "$base/check-role-sign.cpp" \
  "$out/build/libpref.a" "$out/build/libupstream.a" -o "$proof/sign-probe"
c++ -std=c++20 -O2 -pthread -I src "$base/check-component-stops.cpp" \
  "$out/build/libpref.a" "$out/build/libupstream.a" -o "$proof/component-probe"
"$proof/component-probe" > "$proof/component-stops.jsonl"
python3 "$base/check-discriminating-roles.py" "$PWD" "$out/probe" \
  "$proof/discriminating.json" "$proof/sign-probe"
python3 "$base/check-crash-recovery.py" "$out/build-java/classes" \
  "$HOST_VERIFICATION_DEPS_DIR" "$proof/crash"
```

The final inventory reconciliation uses the evidence commit's `check-inventory.py`, which recognizes the accepted Beauty 009/A and 009/B identities and CALC 004's unknown discard. Invoke it from the evidence checkout after the three result directories complete.

```bash
python3 docs/releases/0.4.6/stage-iii/qualification/check-inventory.py \
  docs/releases/0.4.6/stage-iii/qualification/initial-inventory.json "$proof/source" \
  "$proof/local-results" "$proof/reverse-results" "$proof/research-results"
```

The full rehearsal's larger fixture packages are indexed by digest in `raw/full/rehearsal/artifact-index.json`. The rehearsal command recreates those packages. The checked-in process records, stage checkpoints and test output retain the execution results.

For the within-lane order check, reuse the candidate Java classes and JNI built by the supplemental suite.

```bash
export HOST_VERIFICATION_WORK_DIR="$proof/supplemental-results/build-java"
bash tests/host-verification/run-host.sh org.preferanslab.StageThreeQualificationVerification \
  org.preferanslab.PairedExperimentVerification
bash tests/host-verification/run-host.sh org.preferanslab.StageTwoCorrectionsVerification \
  org.preferanslab.StageTwoVerification org.preferanslab.StageOnePortableStorageVerification \
  org.preferanslab.StageOneSettingsRendering org.preferanslab.StageOneVerification \
  org.preferanslab.AutoAcknowledgementVerification org.preferanslab.ArchiveBoundaryVerification \
  org.preferanslab.LocalTableVerification
```

All 105 host Robolectric identities must appear as discovered, started and passed. Compare them with `raw/reordered/inventory.json`.
