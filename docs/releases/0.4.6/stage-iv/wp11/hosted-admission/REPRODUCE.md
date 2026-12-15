# Reproduce the offline hosted-admission checks

Use the exact source `89e20d3cb59d257b90145afd96def807cddafa67`, tree `035b5b00f9c4bc54cf6a223480c77f37360383f1`. The recording used Linux x86_64, Python 3.12.14, Git 2.56.1, OpenSSL 3.5.7, CMake 4.2.3 and OpenJDK 21.0.13. Provide a JDK with JNI headers, C++20 and the prior verified 54-file host cache. Reserve enough local disk for the controller's existing 512 MiB qualification floor and the transient rehearsal and current build. [Host cache acquisition and prior reproduction](../runner-qualification/REPRODUCE.md)

```bash
git fetch --no-tags origin refs/heads/engineering/0.4.6-implementation
source=89e20d3cb59d257b90145afd96def807cddafa67
scratch=$(mktemp -d)
git worktree add --detach "$scratch/source" "$source"
test "$(git -C "$scratch/source" rev-parse HEAD^{tree})" = 035b5b00f9c4bc54cf6a223480c77f37360383f1
cd "$scratch/source"
test -z "$(git status --porcelain --ignored)"
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
export PYTHONPATH="$PWD:$PWD/tests"
export PREFERANS_JNI_HEADERS="${JAVA_HOME:?Set JDK 21 path}/include"
export HOST_VERIFICATION_DEPS_DIR="${HOST_VERIFICATION_DEPS_DIR:?Use the verified offline cache}"
mkdir -p "$scratch/jvm-user"
export JAVA_TOOL_OPTIONS="-Duser.home=$scratch/jvm-user"
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$scratch/source/tests/host-verification/dependencies.sha256")
python3 tools/verify_process.py start "$scratch/proc-hosted" --timeout 90 -- python3 -m unittest -v test_wp11_hosted
python3 tools/verify_process.py start "$scratch/proc-controls" --timeout 60 -- python3 tests/test_wp11_qualification.py -v
python3 tools/verify_process.py start "$scratch/proc-local" --timeout 1000 -- \
  bash docs/releases/0.4.6/stage-iv/wp11/preparation/verify-local-host-first.sh "$scratch/local"
python3 tools/release_guard.py test-pins
```

Inspect an existing execution with `python3 tools/verify_process.py status "$scratch/proc-local"` and read its durable `status.json`, `stdout.log` and `stderr.log`. Repeat only a scope that was blocked before execution. The original batched checks finished with exit 1 because native and host qualification lacked free disk. After recovering disk, the recorded replacement commands ran the two blocked scopes on the same source.

```bash
python3 tools/verify_process.py start "$scratch/proc-native" --timeout 400 -- \
  python3 tools/release_guard.py record native --output "$scratch/recovered/native"
python3 tools/verify_process.py start "$scratch/proc-host" --timeout 550 -- \
  python3 tools/release_guard.py record migration-local --timeout 360 --output "$scratch/recovered/migration-local"
python3 tools/release_guard.py verify-record native --output "$scratch/recovered/native"
python3 tools/release_guard.py verify-record migration-local --output "$scratch/recovered/migration-local"
```

For the sealed handoff, set `EVIDENCE_COMMIT` to the evidence SHA named in issue #4. Use Git to verify its direct parent and the file digests.

```bash
prefix=docs/releases/0.4.6/stage-iv/wp11/hosted-admission
test "$(git rev-parse "$EVIDENCE_COMMIT^")" = "$source"
git archive "$EVIDENCE_COMMIT" "$prefix" | tar -xf - -C "$scratch"
(cd "$scratch/$prefix" && sha256sum --strict -c SHA256SUMS)
git diff --binary 15cc64116c9c1c95a19215d6564fba6e062a5bd7 "$source" | cmp "$scratch/$prefix/IMPLEMENTATION.diff" -
```

These commands exercise local fixtures only. Do not send a workflow dispatch from this handoff. The checked-in SHA-256 pin delta is for the independent reviewer's external approval. [Pin delta](raw/intake/test-pin-delta.json) · [Recorded executions](verification.json)
