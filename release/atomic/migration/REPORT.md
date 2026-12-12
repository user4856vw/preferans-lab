# Android migration remediation handoff

**LOCALLY VERIFIED · ANDROID EXECUTION OUTSTANDING · INDEPENDENT VERIFICATION OUTSTANDING**

Overall atomic acceptance remains blocked. The engineering candidate completed the local regression, compile and discovery programme. Its signed Android migration matrix, exact APK delivery verification, device acceptance, live CI deduplication, independent external supervision and final independent review remain outstanding.

| Object | Commit | Git tree |
| --- | --- | --- |
| Audited source | fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76 | ff20d2d3202f67d1d5b8d689e7554f1ad462452b |
| Previous evidence baseline | ecdb7f4d1928bb6b9ef1f56cab4a38574cc97c2f | 7423e5e342cb35b32cfe0f4335d330c605c83dbf |
| Locally verified remediation candidate | 58aef23996daef8f74f25b81fdc39bcf6aaa930c | 58f603269812c91c740ffa528d0342709abf8aa7 |

The original evidence and the v1 REL/FI contract keep their original bytes. This package is a separately committed addendum. The transfer directory records the immutable evidence commit and the incremental bundle. The named migration-comparator-remediation.patch was absent from the shared files and repository. I reproduced the five audit counterexamples on the audited revision and implemented the remediation against the actual writers, with no external patch dependency. [Changed files](evidence/changed-files.txt) · [Complete implementation diff](evidence/implementation.patch) · [Audit reproduction](evidence/audited-counterexamples.log)

## Finding dispositions

| Finding | Disposition | Remaining acceptance |
| --- | --- | --- |
| MIG-AUD-01 | Strict v1 and v2 schema checking, typed equality for nested data and exact known transformations. Each mandatory field was mutated and removed individually. Both signed predecessor writer field sets and the current writer are compared to the verifier inventory. | Independent review and signed Android execution. |
| MIG-AUD-02 | Exact snapshot equality precedes any resume. The comparator separately checks the actual app actor, phase, bid, and trick counts. Mutated auction, defence, discard, card order, ledger and assistance fields were rejected locally. | Measure the live predecessor and upgraded position on an authorized fixture. |
| MIG-AUD-03 | All seven real application phase fixtures are implemented. The compiled driver is linkable against both predecessor sources. The native seed search finished for all ten test entries. | Execute MIG-01 through MIG-07 on Android. |
| MIG-AUD-04 | Corruption, missing-session and interrupted checkpoint experiments use test-owned data and assert the resulting rejection or recovery. Local corrupt-record handling and controller loss rejection passed. | Execute genuine MIG-08 through MIG-10. |
| MIG-AUD-05 | Local hardware and tools were checked. The bounded, deduplicated reusable workflow and process supervisor are implemented. Observer timeout, process deadline and process failure controls were exercised locally. | Confirm and qualify an actual dedicated runner or device host and its offline inputs. |
| MIG-AUD-06 | The v2 writer persists pause. Restore cancels stale work and blocks new automatic, bot and analysis work at the committed position until an explicit action. The host test checked pause, prior auto history, seeds, solver budget and unchanged persistence. | Run MIG-07 against the signed code-11 predecessor and exact candidate. |

The initial host probe identified that an explicitly cleared empty preferences container needed to remain a legitimate fresh start. The implementation now validates that case separately from malformed or populated unusable storage. An earlier host discovery attempt produced four Android runner initialization placeholders in a JVM-only context. The corrected discovery reads actual compiled JUnit method annotations and runner registration without starting an Android runtime. [Initial host recovery probe](evidence/initial-host-recovery-probe.log) · [Initial discovery probe](evidence/initial-discovery-probe.log) · [Final compiled discovery](evidence/migration-local/discovery.txt)

## Genuine Android execution inventory

| Scenario | Implemented fixture | Android execution |
| --- | --- | --- |
| MIG-01 | Actual unfinished auction, observed calls, human actor and no card play | Outstanding |
| MIG-02 | Actual talon pickup with one selected card in an unconfirmed discard | Outstanding |
| MIG-03 | Live whisted ordinary contract after at least one completed trick | Outstanding |
| MIG-04 | Live misère after at least one completed trick | Outstanding |
| MIG-05 | Live raspas after a genuine three-pass auction and a completed trick | Outstanding |
| MIG-06 | Genuine completed played deal, followed by one intentional next deal and settlement | Outstanding |
| MIG-07 | Active autoplay stopped explicitly on signed versionCode 11, retained pause across upgrade and restart | Outstanding |
| MIG-08 | Four isolated variants for malformed JSON, missing field, invalid type and inconsistent history, each with a recovery control | Outstanding |
| MIG-09 | Confirmed deletion of the genuine saved record after upgrade, with comparator rejection after launch | Outstanding |
| MIG-10 | Termination after committed concealed play, partial preference recovery from the actual backup format, then derived statistics repair after settlement | Outstanding |

There were zero Android executions for this candidate. The host compiler and compiled discovery checked all 27 existing Android tests and five migration instrumentation methods. The Android worker is designed to record measured APK identities, install continuity, actual phases, typed before/after fingerprints, pause and count observations, fault confirmation and subsequent settlement. Evidence excludes raw session snapshots, seeds and private hands. [Machine-readable traceability](traceability-v1.json)

## Executed on the immutable candidate

The clean-checkout pipeline was supervised using a 720-second deadline and exited 0 in 71.764 seconds. The Linux x86_64 environment used Python 3.12.14, Git 2.56.1, GCC 14.2.0, CMake 4.2.3 and OpenJDK 21.0.13+9, with a two-CPU quota and 8 GiB cgroup memory limit. Individual execution records contain actual command lines, environment, CPU and wall time, process identity, exit status, test identities and artifact SHA-256 values. [Supervised plan](evidence/supervised-plan.json) · [Durable exit](evidence/supervised-status.json) · [Durations and hashes](evidence/scope-durations.json)

| Executed command | Exit | Result | Duration |
| --- | ---: | --- | ---: |
| python3 tools/release_guard.py faults | 0 | All 23 existing fault and companion checks | 6.459 s |
| bash release/atomic/verify-native.sh | 0 | All 50 existing native CTest identities | 31.136 s |
| python3 tools/release_guard.py rehearse | 0 | All seven controller stages, followed by a separately verified sealed replay | 0.623 s |
| python3 tools/release_guard.py dependencies host | 0 | All 54 original pinned dependencies, with zero cache delta | 1.120 s |
| bash release/atomic/migration/verify-local.sh | 0 | 24 existing host regressions, two new recovery tests, five comparator tests, three process supervision tests, and 32 Android methods compiled and discovered | 30.388 s |

Separate supervisor runs passed the host Java linkage compilation of the migration instrumentation against both signed predecessor sources, and the real aapt/apksigner inspection of the three historical APK controls. The verified permanent-signed predecessors had versionCodes 10 and 11. The valid unexpected-signer negative control was rejected. The engineering candidate sets versionCode 12 and preserves the application ID and permanent signing identity. No candidate APK was available locally. [Predecessor compilation](evidence/migration-abi-run/stdout.log) · [Historical APK inspection](evidence/migration-archive-run/stdout.log) · [Sealed replay evidence](evidence/sealed-rehearsal-replay.log)

## Android environment and proposed bounded run

Local Linux lacked KVM, an emulator, the SDK manager and a Gradle Android cache. The verified ADB client could not start its service because the home configuration directory is read-only. GitHub returned 403 when reading the self-hosted runner inventory. The future job requests a dedicated KVM-backed host and one disposable API 35 emulator. It estimates 45–80 self-hosted minutes, caps execution at 90 minutes and the enclosing job at 105 minutes, and uses no GitHub-hosted runner. Package signing and building remain separately controlled. The workflow retains expected candidate and scope identity, durable claim deduplication and explicit recovery. [Operational plan and command](ANDROID-EXECUTION.md) · [Observed qualification log](evidence/qualification-final.log)

## Independent reproduction

Import the incremental bundle from the transfer directory, or use a full checkout of the engineering branch. Preserve this evidence directory outside the checkout, then detach at the immutable source.

    git switch --detach 58aef23996daef8f74f25b81fdc39bcf6aaa930c
    test "$(git rev-parse HEAD^{tree})" = 58f603269812c91c740ffa528d0342709abf8aa7
    export PYTHONDONTWRITEBYTECODE=1
    export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/previously-transferred-cache
    export JAVA_HOME=/absolute/path/to/jdk
    work=$(mktemp -d)
    python3 tools/verify_process.py start "$work/supervisor" --timeout 720 -- \
      bash release/atomic/verify-local.sh "$work/results"
    python3 tools/verify_process.py status "$work/supervisor"
    python3 tools/verify_process.py wait "$work/supervisor" --seconds 45
    python3 tools/release_guard.py inventory

An active observer can reopen the same workspace. Observer exit 2 preserves the original process. Inspect its durable status and logs for completion before proposing a retry. The full command and artifact inventories also support independent digest-only verification without rerunning tests.

For the previously executed predecessor linkage check, run the retained script from the detached candidate with the same verified cache.

    bash /absolute/path/to/copied-evidence/compile-predecessor-linkage.sh.txt "$work/linkage"

The three repeated rehearsal archive files can be deterministically reconstructed from the tested commit. Use a copy of the evidence outside the checkout.

    data=/absolute/path/to/copied-evidence
    (cd "$data" && sha256sum --check SHA256SUMS)
    controller="$data/rehearsal/controller"
    mkdir -p "$controller/handoff" "$controller/rehearsal-device"
    git archive --format=tar --prefix=preferans-lab/ 58aef23996daef8f74f25b81fdc39bcf6aaa930c > "$controller/rehearsal.tar"
    cp "$controller/rehearsal.tar" "$controller/handoff/package.tar"
    cp "$controller/rehearsal.tar" "$controller/rehearsal-device/package.tar"
    python3 tools/release_guard.py verify-record rehearsal --output "$data/rehearsal"

The independently provisioned trust policy must pin the final executable tests and migration contract. Full acceptance still requires original REL and FI verification, the supplemental migration scope, signed proof for the complete Android matrix and review of the exact source and APK. The engineering update is scoped to the isolated branch. APK signing, publication and activation are outside this assignment.
