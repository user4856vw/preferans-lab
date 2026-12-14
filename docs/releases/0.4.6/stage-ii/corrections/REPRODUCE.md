# Reproduce the Stage II corrections

Use the immutable source commit `f3565902fc7fa97d45951f6ace5d53d344d0a19f` with tree `c2b059d17963e9ced0329d8d506b5625cb9aecaa`. Use a C++20 compiler, CMake, JDK with JNI headers, Python 3.12 and the pinned 54-file host dependency cache. `HOST_VERIFICATION_DEPS_DIR` must point to the existing cache, and `PREFERANS_JNI_HEADERS` must point to the JNI include directory if `JAVA_HOME` is unavailable. The exact commands, tool versions, exit statuses and output hashes are recorded in the evidence directory.

```bash
git fetch --no-tags origin engineering/0.4.6-implementation \
  'refs/heads/research/*:refs/remotes/origin/research/*'
git worktree add --detach /tmp/preferans-sii-source f3565902fc7fa97d45951f6ace5d53d344d0a19f
cd /tmp/preferans-sii-source
git rev-parse HEAD 'HEAD^{tree}'
git status --porcelain
export PYTHONDONTWRITEBYTECODE=1
test_dir=$(mktemp -d /tmp/preferans-sii.XXXXXX)
python3 tools/verify_process.py start "$test_dir/targeted" --timeout 360 -- \
  bash release/atomic/verify-host.sh "$test_dir/targeted-results" --training-corrections-only
python3 tools/verify_process.py start "$test_dir/full" --timeout 720 -- \
  bash release/atomic/verify-local.sh "$test_dir/full-results"
python3 tools/verify_process.py start "$test_dir/research" --timeout 480 -- \
  python3 tools/verify_stage_two_research.py "$test_dir/research-results"
python3 tools/verify_process.py start "$test_dir/intake" --timeout 60 -- \
  python3 tools/verify_stage_two_sources.py /path/to/Preferans_Lab_StageII_recovered_sources.zip
```

Use `python3 tools/verify_process.py status "$test_dir/full"` and inspect `stdout.log`, `stderr.log` and `status.json` under each process directory. After a caller timeout, use the same directory and check liveness before any retry. The full command revalidates the native, fault/controller, rehearsal, dependency and host execution records. The research command regenerates the catalogue and runs the pinned research fixture programs and the independent Beauty 006 oracle. The private source archive is required only for the intake command.

In the evidence commit, verify the historical Stage II bundle with `(cd docs/releases/0.4.6/stage-ii && sha256sum -c SHA256SUMS)` and the correction bundle with `(cd docs/releases/0.4.6/stage-ii/corrections && sha256sum -c SHA256SUMS)`. The rehearsal's large local attachments are indexed by digest in `evidence/local/reproducible-rehearsal-artifacts.json`. Rerunning the rehearsal regenerates the analogous artifacts for the new execution.

WP11 still needs a disposable Android installation for actual SAF interaction, Training Table device tests and the authorized signed in-place upgrade from 0.4.5. Include an explicit-deck completed auction save and reopen from Archive, portable export/import with the platform provider, and closed known-deck restoration after rotation and process restart. Preserve the existing Stage I and Stage II device tests and the original migration and atomic release gates. [Existing Stage II device handoff](../REPRODUCE.md)
