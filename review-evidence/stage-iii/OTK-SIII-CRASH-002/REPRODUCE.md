# Reproduce OTK-SIII-CRASH-002

Use Git, Python 3.12, CMake, a C++20 compiler and OpenJDK 21 with JNI headers. The original toolchain and header digests are recorded in [environment.json](environment.json). Use the existing offline 54-file host cache. The test only uses synthetic, disposable fixtures. Two fresh worktrees keep the unmodified candidate build separate from the qualification scripts.

```bash
candidate=47a2f85577385644b346af9e8d2efd05e677cea5
patch=341ae4cda686168db98a7521ad6ef942c42cfd23
git fetch --no-tags origin refs/heads/review-evidence/stage-iii/otk-siii-crash-002
proof=$(mktemp -d)
git worktree add --detach "$proof/candidate" "$candidate"
git worktree add --detach "$proof/patch" "$patch"
# Set EVIDENCE_COMMIT to the exact evidence SHA in the issue result.
prefix=review-evidence/stage-iii/OTK-SIII-CRASH-002
git archive "$EVIDENCE_COMMIT" "$prefix" | tar -xf - -C "$proof"
evidence="$proof/$prefix"
(cd "$evidence" && sha256sum --strict -c SHA256SUMS)
python3 "$evidence/verify-transcript.py" "$evidence"
```

Set `HOST_VERIFICATION_DEPS_DIR` to the absolute path of the pinned host cache and `PREFERANS_JNI_HEADERS` to the directory containing `jni.h` and `linux/jni_md.h`. With a full OpenJDK installation the latter is normally its `include` directory. Put CMake on PATH. The reproduction uses the same launcher and process limits as the recorded run. Start each supervised command once, then poll its existing status directory until it exits.

```bash
out="$proof/run"
mkdir -p "$out/process"
export HOST_VERIFICATION_DEPS_DIR PREFERANS_JNI_HEADERS
export JAVA_TOOL_OPTIONS="-Duser.home=$proof/java-home"
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
cd "$proof/candidate"
test "$(git rev-parse 'HEAD^{tree}')" = fe98544c6ca84758236faa4e66d3eb7ee78d041e
test -z "$(git status --porcelain --ignored)"
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$evidence/pinned-dependencies.sha256")
python3 tools/verify_process.py start "$out/process/candidate-build" --timeout 240 -- \
  bash "$evidence/build-pinned-host.sh" "$proof/host-build"
python3 tools/verify_process.py status "$out/process/candidate-build"
```

After the build reports exit 0, launch the complete campaign.

```bash
q="$proof/patch/docs/releases/0.4.6/stage-iii/qualification"
python3 tools/verify_process.py start "$out/process/crash-campaign" --timeout 2100 -- bash -c '
  set -uo pipefail
  rc_controls=0
  rc_campaign=0
  python3 "$1/test-crash-readiness.py" "$2/readiness-controls" || rc_controls=$?
  printf "%s\n" "$rc_controls" > "$2/readiness-controls.exit"
  python3 "$1/check-crash-recovery.py" "$3" "$4" "$2/crash-campaign" --attempts 10 || rc_campaign=$?
  printf "%s\n" "$rc_campaign" > "$2/crash-campaign.exit"
  test "$rc_controls" -eq 0 && test "$rc_campaign" -eq 0
' execute-crash-002 "$q" "$out" "$proof/host-build/classes" "$HOST_VERIFICATION_DEPS_DIR"
python3 tools/verify_process.py status "$out/process/crash-campaign"
```

After the campaign reports exit 0, verify the retained results and the cache again.

```bash
python3 "$evidence/verify-transcript.py" "$out"
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$evidence/pinned-dependencies.sha256")
test -z "$(git status --porcelain --ignored)"
```

Recovery digests are compared within each fixture. New fixture IDs and timestamps vary across independent reruns. This is a targeted local host test, with Android execution and signed upgrade remaining WP11 gates.
