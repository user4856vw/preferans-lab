# Reproduce the hosted review corrections

The reviewed source is `89e20d3cb59d257b90145afd96def807cddafa67`, tree `035b5b00f9c4bc54cf6a223480c77f37360383f1`. The corrected source is `4d4036ef51357056db4e7593023c5c500cd38cb5`, tree `7eb6a05df9edda7a4cee1ef409975d443b1fb05f`. Use Linux, Python 3.12, an OpenSSL Ed25519 implementation, a JDK with JNI headers, CMake and C++20. Set `EVIDENCE_COMMIT` to the exact evidence commit named in the issue #4 handoff. [Original review](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7748829388) · [Prior host dependency reproduction](../runner-qualification/REPRODUCE.md)

```bash
git fetch --no-tags origin refs/heads/engineering/0.4.6-implementation \
  'refs/heads/research/*:refs/remotes/origin/research/*'
old=89e20d3cb59d257b90145afd96def807cddafa67
new=4d4036ef51357056db4e7593023c5c500cd38cb5
scratch=$(mktemp -d)
prefix=docs/releases/0.4.6/stage-iv/wp11/hosted-review-005
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8 TZ=UTC
export HOST_VERIFICATION_DEPS_DIR="${HOST_VERIFICATION_DEPS_DIR:?Use the verified 54-file cache}"
export PREFERANS_JNI_HEADERS="${JAVA_HOME:?Set JDK 21 path}/include"
mkdir -p "$scratch/fixture" "$scratch/jvm-user"
export JAVA_TOOL_OPTIONS="-Duser.home=$scratch/jvm-user"
test "$(git rev-parse "$EVIDENCE_COMMIT^")" = "$new"
git archive "$EVIDENCE_COMMIT" "$prefix" | tar -xf - -C "$scratch"
(cd "$scratch/$prefix" && sha256sum --strict -c SHA256SUMS)
cp "$scratch/$prefix/raw/intake/baseline-fixture.py" "$scratch/fixture/test_wp11_review.py"
git worktree add --detach "$scratch/reviewed" "$old"
git worktree add --detach "$scratch/current" "$new"
git worktree add --detach "$scratch/stage-ii" 21a5030cb7e8811a2f7a2dcf9102aad16268abaf
(cd "$scratch/reviewed" && export PYTHONPATH="$PWD:$PWD/tests:$scratch/fixture" WP11_REVIEW_FIXTURE_VERSION=1 && \
  python3 tools/verify_process.py start "$scratch/proc-baseline" --timeout 90 -- python3 -m unittest -v test_wp11_review)
cd "$scratch/current"
export PYTHONPATH="$PWD:$PWD/tests"
test -z "$(git status --porcelain --ignored)"
(cd "$HOST_VERIFICATION_DEPS_DIR" && sha256sum --strict -c "$scratch/current/tests/host-verification/dependencies.sha256")
python3 tools/verify_process.py start "$scratch/proc-target" --timeout 120 -- \
  python3 -m unittest -v test_wp11_review test_wp11_hosted
python3 tools/verify_process.py start "$scratch/proc-controls" --timeout 60 -- python3 tests/test_wp11_qualification.py -v
python3 tools/verify_process.py start "$scratch/proc-local" --timeout 1000 -- \
  bash docs/releases/0.4.6/stage-iv/wp11/preparation/verify-local-host-first.sh "$scratch/local"
python3 tools/verify_process.py start "$scratch/proc-research" --timeout 800 -- \
  python3 tools/verify_stage_two_research.py "$scratch/research"
```

Use `python3 tools/verify_process.py status "$scratch/proc-local"` with the saved scope directory to recover process identity and terminal status without relaunching. The unchanged source fixture intentionally uses its original v1 report shape and exits 1 with 17 failed assertions across the negative cases. The corrected v2 fixture and retained controls must exit 0. After the local migration scope completes, run the exact supplemental parity command.

```bash
python3 tools/verify_process.py start "$scratch/proc-parity" --timeout 800 -- \
  bash tests/verify_stage_three_qualification.sh "$scratch/parity" "$scratch/stage-ii" "$scratch/local/migration-local"
python3 tools/release_guard.py test-pins
```

These checks use local fixture evidence and signed synthetic controls. Genuine signed APK testing, provider job results and independent witness acceptance require the existing separate authorizations. [Evidence inventory](verification.json) · [Pin delta](raw/intake/test-pin-delta.json)
