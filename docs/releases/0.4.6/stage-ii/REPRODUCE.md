# Stage II reproduction

Use a clean detached checkout and result directories outside it. Use the already verified 54-file host cache, JNI headers, GCC 14 or a compatible C++20 toolchain, JDK, Python 3.12 and CMake. No Android APK or hosted job is required for these checks.

```sh
git fetch --no-tags origin 'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach /tmp/preferans-stage-ii 47813f19c5bdaaa19fabed2fd66b1e1adb77694c
cd /tmp/preferans-stage-ii
git rev-parse HEAD 'HEAD^{tree}'
export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/verified-host-cache
export PREFERANS_JNI_HEADERS=/absolute/path/to/jni-headers
export PYTHONDONTWRITEBYTECODE=1
python3 tools/verify_process.py start /tmp/preferans-stage-ii-full --timeout 720 -- \
    bash release/atomic/verify-local.sh /tmp/preferans-stage-ii-full-results
python3 tools/verify_process.py start /tmp/preferans-stage-ii-research --timeout 900 -- \
    python3 tools/verify_stage_two_research.py /tmp/preferans-stage-ii-research-results
python3 tools/verify_process.py status /tmp/preferans-stage-ii-full
python3 tools/verify_process.py status /tmp/preferans-stage-ii-research
```

Recover these status and log directories if the tool returns early. Use `wait PATH --seconds 45` with the same supervisor for a bounded poll. A tool timeout is distinct from a process timeout. `bash release/atomic/verify-host.sh /tmp/preferans-stage-ii-targeted --training-only` can run the graphical JNI/host suite separately. `python3 tools/stage_two_corpus.py --check` compares every source blob, baseline path and generated library asset with the recorded inventory. That check uses Git object identities listed in [research-refs.tsv](research-refs.tsv).

The research runner links the unchanged pinned open-play and supported problem programs against the candidate native libraries. It runs the historical Beauty inventory checker on its pinned tree, and runs its case 018 on the candidate engine. The Erik audit and three raspas programs run against their pinned source headers and data. Its result records distinguish the fixture reference revision from the application candidate. A bounded historical run is reproducible local evidence in its stated scope.

The device handoff keeps the six previously accepted Stage I SAF preparations and adds two methods in `org.preferanslab.StageTwoTrainingTest`. Run on an authorized disposable Android installation in WP11, using the existing `org.preferanslab.ApkProofRunner` and the test APK compiled for the exact authorized candidate. Preserve the package, APK and signer fingerprints, screenshot outputs and device configuration with the other WP11 evidence. The two Stage II methods cover portrait/landscape interaction plus paused closed-draft restoration and competitive isolation. Device, signed predecessor upgrade and external atomic gates stay pending.
