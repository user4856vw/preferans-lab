# Reviewer-controlled verification

A reviewer can fetch the exact source and evidence directly from GitHub using their own access. Keep the existing 54-file cache if already transferred, or prime an empty reviewer-owned cache from the repository's pinned download inventory. Cache priming is the sole online preparation step for these local regressions. Use the offline cache for actual execution. The original dependency package may also be reused after verifying its package SHA-256 `cf6c07896fe48a5a59be12f67f7738b662bb62d6bd028af210a8e5b196d455a0` and the manifest after extraction. [Dependency acquisition and bounded retries](../../../../../../tests/host-verification/README.md)

```bash
candidate=db96bb2a084e715afbe1a263c5b78fd7e8993c95
tree=de8b5075ad33b622888d0a1ee076baaa5e0d2a7d
stage_ii=21a5030cb7e8811a2f7a2dcf9102aad16268abaf
prefix=docs/releases/0.4.6/stage-iv/wp11/preparation
scratch=$(mktemp -d)
git clone --no-checkout https://github.com/user4856vw/preferans-lab.git "$scratch/repo"
cd "$scratch/repo"
git fetch --no-tags origin engineering/0.4.6-implementation \
  refs/heads/review/stage-iii-otk-001 refs/heads/review/stage-iv-otk-002 \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach "$scratch/candidate" "$candidate"
git worktree add --detach "$scratch/stage-ii" "$stage_ii"
git archive "${EVIDENCE_COMMIT:?Use the evidence commit in the issue handoff}" "$prefix" | tar -xf - -C "$scratch"
proof="$scratch/$prefix"
test "$(git rev-parse "$EVIDENCE_COMMIT^")" = "$candidate"
test "$(git rev-parse "$candidate^{tree}")" = "$tree"
(cd "$proof" && sha256sum --strict -c SHA256SUMS)
cd "$scratch/candidate"
test -z "$(git status --porcelain --ignored)"
export HOST_VERIFICATION_DEPS_DIR="${HOST_VERIFICATION_DEPS_DIR:-$scratch/cache}"
export PREFERANS_JNI_HEADERS="${JAVA_HOME:?Set JDK 21 location}/include"
export HOST_VERIFICATION_JAVA="$JAVA_HOME/bin/java"
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
# For a first-time cache only:
# bash tests/host-verification/prepare-dependencies.sh --cache "$HOST_VERIFICATION_DEPS_DIR" --online
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$scratch/candidate/tests/host-verification/dependencies.sha256")
mkdir -p "$scratch/java-user"
export JAVA_TOOL_OPTIONS="-Duser.home=$scratch/java-user"
python3 tools/verify_process.py start "$scratch/process-local" --timeout 1000 -- \
  bash "$proof/verify-local-host-first.sh" "$scratch/local"
python3 tools/verify_process.py start "$scratch/process-research" --timeout 1000 -- \
  python3 tools/verify_stage_two_research.py "$scratch/research"
python3 tools/verify_process.py start "$scratch/process-wp11-controls" --timeout 60 -- \
  python3 tests/test_wp11_qualification.py -v
```

Recover completed or running operations using the same evidence directory. The status exposes PID, process liveness, terminal exit and output sizes. After the local scope succeeds, run the exact historical parity, mathematical oracle and mutation controls. Read the resulting scope records and explicitly report skipped and undiscovered cases.

```bash
python3 tools/verify_process.py status "$scratch/process-local"
python3 tools/verify_process.py start "$scratch/process-parity" --timeout 1000 -- \
  bash tests/verify_stage_three_qualification.sh "$scratch/parity" "$scratch/stage-ii" "$scratch/local/migration-local"
```

A separate reviewer must execute the full host suite and bind the actual logs to the candidate commit and tree. The preparation record preserves the implementation-side counts and leaves that independent execution outstanding. Tests on a later source identity get new execution records.

The APK predecessor is available from the historic GitHub artifact rather than an owner-managed transfer. At retrieval, verify the ZIP digest in the historical artifact metadata and the APK checksum and public certificate after extraction. Use `aapt dump badging` to verify package, version, API and ABI. Keep the artifact unchanged in reviewer storage. No private signing credentials are required for reproduction of the verified predecessor. [Exact inputs and artifact location](ARTIFACTS-AND-ENVIRONMENT.md)
