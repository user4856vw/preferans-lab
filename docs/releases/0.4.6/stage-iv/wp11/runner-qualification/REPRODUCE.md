# Reproduce the version-only checks

Use a clean detached checkout of the exact source with JDK 21, Linux JNI headers, C++20 and the pinned offline host cache. The existing WP11-A reproduction describes direct GitHub fetch and cache priming. [WP11-A reproduction](../preparation/REPRODUCE.md)

```bash
candidate=978793792a2fa7571836f4b3c733779852e6d8f6
tree=f6acce31bd66d416d237da83a8c5d1989acf68de
base=e64b2e51bd1f8a90c2c7b9a2dbb891146de91894
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
prefix=docs/releases/0.4.6/stage-iv/wp11/runner-qualification
scratch=$(mktemp -d)
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iii-otk-001 refs/heads/review/stage-iv-otk-002 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$scratch/source" "$candidate"
git worktree add --detach "$scratch/stage-ii" "$stage_ii"
git archive "${EVIDENCE_COMMIT:?Use the evidence commit in the issue handoff}" "$prefix" | tar -xf - -C "$scratch"
proof="$scratch/$prefix"
test "$(git rev-parse "$EVIDENCE_COMMIT^")" = "$candidate"
test "$(git rev-parse "$candidate^{tree}")" = "$tree"
(cd "$proof" && sha256sum --strict -c SHA256SUMS)
cd "$scratch/source"
test -z "$(git status --porcelain --ignored)"
git diff "$base" HEAD -- app/build.gradle | cmp "$proof/VERSION.diff" -
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
export HOST_VERIFICATION_DEPS_DIR="${HOST_VERIFICATION_DEPS_DIR:?Use the verified 54-file host cache}"
export PREFERANS_JNI_HEADERS="${JAVA_HOME:?Set JDK 21 path}/include"
mkdir -p "$scratch/java-user"
export JAVA_TOOL_OPTIONS="-Duser.home=$scratch/java-user"
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$scratch/source/tests/host-verification/dependencies.sha256")
launcher=docs/releases/0.4.6/stage-iv/wp11/preparation/verify-local-host-first.sh
python3 tools/verify_process.py start "$scratch/proc-local" --timeout 1000 -- \
  bash "$launcher" "$scratch/local"
python3 tools/verify_process.py start "$scratch/proc-controls" --timeout 60 -- \
  python3 tests/test_wp11_qualification.py -v
```

Recover the exact existing process identity using `python3 tools/verify_process.py status "$scratch/proc-local"`. After the local scope succeeds, use the same test and research inputs.

```bash
python3 tools/verify_process.py start "$scratch/proc-research" --timeout 800 -- \
  python3 tools/verify_stage_two_research.py "$scratch/research"
python3 tools/verify_process.py start "$scratch/proc-parity" --timeout 800 -- \
  bash tests/verify_stage_three_qualification.sh "$scratch/parity" "$scratch/stage-ii" "$scratch/local/migration-local"
python3 tools/release_guard.py test-pins
```

The recorded execution used a byte-identical copy of the launcher in its scratch workspace. Scope execution records retain commands, exit codes, IDs, environment and output hashes. Generated source rehearsal archives and the reconstructable implementation patch are represented by their byte sizes and SHA-256 values rather than binary Git additions. [Process and scope evidence](verification.json) · [Generated artifact identities](raw/local/generated-artifacts.json)
