# Reproduce the paused WP11 existing-services checkpoint

Use a separate clean checkout with Git, Python 3.11+, JDK/JNI, CMake, C++20, OpenSSL Ed25519, util-linux `prlimit` and the previously verified host cache. Use new external evidence directories and the exact verified source. All commands below use local fixtures.

```bash
source_sha=6d074589715f5358eec5c8f619eecb15c00dc96b
source_tree=300455c32c0a4e8bfc9ea203d6c8d8800698db9a
test "$(git rev-parse HEAD)" = "$source_sha"
test "$(git rev-parse HEAD^{tree})" = "$source_tree"
test -z "$(git status --porcelain --ignored)"
export PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH="$PWD:$PWD/tests"
: "${HOST_VERIFICATION_DEPS_DIR:?Use the existing verified 54-file host cache}"
: "${STATE:?Use an empty directory outside this checkout}"
candidate_root=$PWD
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$candidate_root/tests/host-verification/dependencies.sha256")
python3 tools/verify_process.py start "$STATE/proc-local" --timeout 1200 -- \
  bash docs/releases/0.4.6/stage-iv/wp11/preparation/verify-local-host-first.sh "$STATE/local"
python3 tools/verify_process.py start "$STATE/proc-target" --timeout 180 -- \
  python3 -m unittest -v test_wp11_hosted test_wp11_review test_wp11_existing_services
python3 tools/verify_process.py start "$STATE/proc-controls" --timeout 120 -- \
  python3 tests/test_wp11_qualification.py -v
python3 tools/verify_process.py start "$STATE/proc-research" --timeout 800 -- \
  python3 tools/verify_stage_two_research.py "$STATE/research"
python3 tools/verify_process.py status "$STATE/proc-local"
```

Inspect each process's `plan.json`, `status.json`, stdout and stderr. Use the process identity and liveness report if the calling interface times out. For the evidence commit, verify `sha256sum --strict -c SHA256SUMS` from the checkpoint evidence directory. The large generated rehearsal tar files and patch are represented by sealed digests and sizes. Reproduce them with the existing seven-stage rehearsal. [Recorded commands and results](verification.json)
