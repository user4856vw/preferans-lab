# Final acceptance report

**BLOCKED**

The immutable candidate completed the authorized local verification and non-publishing release rehearsal. Genuine Android upgrade execution, candidate-bound signed APK and physical-device evidence, Android dependency qualification, live authorized CI deduplication and separate-domain supervisory verification remain outstanding. Independent acceptance and later activation require all mandatory scopes and an independently signed decision.

| Revision | Commit | Git tree |
| --- | --- | --- |
| Baseline | 45a13e59ef95f81bd454591793e625fed57e1f34 | 48ea33768a9068761e9903bec7ccfd7abe3885be |
| Tested candidate | fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76 | ff20d2d3202f67d1d5b8d689e7554f1ad462452b |

The reporting commit adds evidence above the tested candidate. Source and executable test verification refer to the tested commit. The engineering branch is engineering/atomic-release-harness. [Changed source files](evidence/audit/source-files.txt) · [Candidate](https://github.com/user4856vw/preferans-lab/commit/fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76)

- Froze the specification, mandatory inventory and engineering push exclusions. [85aa0b6](https://github.com/user4856vw/preferans-lab/commit/85aa0b6f04bd6ed73a0d67426c183fca51a01f51)
- Implemented verified release control, recovery, Android adapters and the executable fault suite. [41ef969](https://github.com/user4856vw/preferans-lab/commit/41ef969d226e8c1d717b48058e5e7a956e9eb55f)
- Pinned test implementations and added liveness receipts and supervision. [cefbb65](https://github.com/user4856vw/preferans-lab/commit/cefbb6569f67b088b97f8f06ac470032b04b57c2)
- Configured reusable CI to require a separately approved controller revision. [5d64cae](https://github.com/user4856vw/preferans-lab/commit/5d64cae2a730404b6aa92dbd1ee1218a8b8d99de)
- Fixed completed rehearsals so reopening their checkpoint preserves the sealed heartbeat and evidence. [fd8d95a](https://github.com/user4856vw/preferans-lab/commit/fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76)

## Mandatory release requirements

| ID | Implementation-side observation | Outstanding acceptance |
| --- | --- | --- |
| REL-01 | Git checked baseline ancestry, source tree, exact patch and substantive change. | Independent source review. |
| REL-02 | Exact commands, results, inventories and hashes revalidated against the immutable checkout. | Independent producer and review attestations. |
| REL-03 | A complete non-publishing rehearsal traversed seven verified stages and reached success. | Independent review of real release integration. |
| REL-04 | The second status-only iteration persisted failure. A materially different commit opened recovery. | Independent review of the circuit breaker. |
| REL-05 | Qualified local repository, writable storage, locked dependencies and host tooling. Injected missing tool and space. | Qualify the signed APK, Android runtime and external facilities. |
| REL-06 | Concurrent local claims produced one winner, validated reuse and bounded retry. Workflow triggers were inspected. | Exercise equivalent GitHub calls, a different scope and explicit retry on authorized self-hosted infrastructure. |
| REL-07 | Local reservations and denied operation cases verified. Engineering updates use an exact lease. | Independent audit of the authorization and budget ledger. |
| REL-08 | 54 host dependencies verified offline. Three real HTTP 429 responses terminated acquisition. | Independently reviewed Android SDK and Gradle cache on the authorized builder. |
| REL-09 | Genuine saved-session driver implemented. The host runner compiled the existing Android instrumentation sources. | Execute the genuine positive and loss scenarios on reserved Android fixtures with the candidate APK. |
| REL-10 | Substitution rejected locally. Archived signed APKs matched the permanent certificate. A valid unexpected signer was rejected. | Verify the final candidate APK with authenticated provenance, installed bytes, and exact handoff. |
| REL-11 | Local process termination, absent dispatch, stale heartbeat, stalls and contradictory records were detected. | Observe injected incidents across genuinely independent scheduler, worker and watchdog failure domains. |
| REL-12 | Verified durable schema, checksum and recovery after an actual worker interruption. | Independent review and replay of the persistent checkpoint. |

## Mandatory fault scenarios

The 16 local cases and seven companion checks passed. The genuinely external controls remain outstanding where indicated.

| ID | Executed observation | Outstanding beyond local verification |
| --- | --- | --- |
| FI-01 | A genuine test subprocess and valid Ed25519 attestation passed. Fabricated PASS and altered signed bytes were rejected. | Independent review. |
| FI-02 | Git established the claimed commit was nonexistent. Qualification stopped. | Independent review. |
| FI-03 | Two actual documentation commits kept one substantive fingerprint and persisted failure. | Independent review. |
| FI-04 | An injected graph cycle was rejected before workspace or ref changes. | Independent review. |
| FI-05 | An actual result for another commit and an edited log were rejected. | Independent review. |
| FI-06 | Local byte substitution blocked handoff. A different archived APK was rejected as tested-byte proof. | Candidate APK integration. |
| FI-07 | Local artifact stage failed. Real archived APK verification succeeded cryptographically and rejected the unexpected fingerprint. | Candidate-bound artifact verification scope. |
| FI-08 | A live local HTTP server returned three 429 responses. The cache stayed unpopulated and qualification failed. | Independent review. |
| FI-09 | Two simultaneous claims yielded one winner. A distinct scope, validated reuse and explicit retry passed. | Live equivalent GitHub workflow exercise. |
| FI-10 | A bare Git server rejected a stale lease even though the proposed ref would be a fast-forward. | Independent review. |
| FI-11 | An actual child exited after writing a receipt. Verified recovery reused the same build bytes. | Independent review. |
| FI-12 | A real watchdog process was killed and locally detected. The verdict failed closed. | Independent watchdog deployment exercise. |
| FI-13 | An independent local schedule record contained an occurrence and zero dispatches. It transitioned to failure at the deadline. | External independent scheduler integration. |
| FI-14 | The unit fixture deleted session data and rejected release. | Lose a genuine saved Android game during a real upgrade and observe release rejection. |
| FI-15 | All seven stages of the non-publishing rehearsal finished, with a byte-identical local handoff. Reopening its terminal checkpoint preserved the original evidence. | Independent review. |
| FI-16 | Deletion, rename, optional marking, weaker test substitution and changed implementation digest were rejected. | Independent review. |

The complete test and scope mapping is versioned. Every row still requires the atomic independent decision. [Traceability](TRACEABILITY.md) · [Machine-readable execution inventory](evidence/acceptance-as-executed.json)

## Exact recorded results

The final clean-checkout command was bash release/atomic/verify-local.sh /workspace/work/release-sealed-evidence. It exited 0 in 65.071 seconds and consumed 95.664 user CPU seconds and 10.239 system CPU seconds. The Linux x86_64 environment reported Python 3.12.14, Git 2.56.1, GCC 14.2.0, CMake 4.2.3, OpenJDK 21.0.13+9 and OpenSSL 3.5.7. The local cgroup had an 8 GiB limit and a two-CPU quota. Native verification reported a child high-water mark of 358,004 KiB. [Environment](evidence/audit/environment-final.log) · [Timed clean run](evidence/audit/clean-run-final.log)

| Inner command recorded by the runner | Exit | Count or outcome | Execution record SHA-256 |
| --- | --- | --- | --- |
| python3 tools/release_guard.py faults | 0 | 23 local checks | [2b60095ea65a1eb3592ad9d2c64d5a1b4044c6fffbda6093f3108e7061a2b75a](evidence/fault/execution.json) |
| bash release/atomic/verify-native.sh | 0 | 50 CTest cases | [53c511797c95c2ccc8d19a519fe493190687ac6bdfc261d5523f74f484255d17](evidence/native/execution.json) |
| python3 tools/release_guard.py rehearse | 0 | 7 stages and local handoff | [441726ecf7a04bd26c69823fba8024ed31a3990ed9b249d551a033eae756d2ca](evidence/rehearsal/execution.json) |
| python3 tools/release_guard.py dependencies host | 0 | 54 pinned artifacts | [ce62aa18905e9fe1b63fb8f35dd161b597e266a26937b060fbcce204bee45410](evidence/host-dependencies/execution.json) |

Existing baselines and regressions were preserved. The candidate passed the same 50 native CTest identities as baseline, plus eight archived Robolectric/JNI tests, eight existing JVM tests, one standalone equivalent-card check and seven legacy guard tests. Five Java instrumentation files and their 27 test methods compiled. Android instrumentation execution remains outstanding. [Native results and test IDs](evidence/native/ctest.xml) · [Named host test inventory](evidence/host/test-inventory.json) · [Host build and commands](evidence/host.log)

Android apksigner and aapt inspected real archived APKs. Version 0.4.3 code 10 and 0.4.4 code 11 used org.preferanslab and AC:5C:F8:EC:DF:5E:60:78:E1:C3:62:87:39:F2:26:8A:59:D4:47:29:82:35:E9:C4:10:20:0F:A3:2B:C0:DB:E0, matching the repository configuration. A separate valid APK for org.preferanslab used fingerprint 89DB19ED23E8C31D8449289E23934C04D7524840C30F95A6AB986474A6C1F6AB and was rejected. The tested engineering candidate needs its own APK and evidence. [Inspection command and result](evidence/audit/historical-apks-final.log) · [Original ZIP hashes](evidence/audit/historical-archives.sha256.log)

## Independent verification and audit

Git fsck and independently computed SHA-256 checks verified the candidate objects, raw results, unchanged native test list and all seven rehearsal receipts. A separate omission control deleted REL-12 and the executable inventory gate rejected it with exit 1. GitHub historical records and the SDK certificate verifier provide external observations of earlier artifacts. The independently provisioned trust policy, evidence-producer attestations, live integration observations and independent reviewer decision remain outstanding. [Git verification](evidence/audit/clean-git-objects.log) · [Artifact cross-check](evidence/audit/independent-artifact-check.log) · [Negative inventory control](evidence/audit/completeness-negative-control.log) · [Sealed replay check](evidence/audit/sealed-rehearsal-replay.log) · [Evidence checksums](evidence/SHA256SUMS)

Authorized work covered local execution, read-only provider and public dependency access, and an exact-lease update of the isolated engineering ref. The local rehearsal reserved seven stage operations and ended in success. The verified dependency cache occupied 564 MiB in the workspace. Production branch writes, CI dispatch calls, paid jobs, APK signing, signing credential use, APK publication and activation each total zero for this assignment. [Budget records](evidence/audit/budgets) · [Rehearsal checkpoint](evidence/rehearsal/controller/checkpoint.json) · [Workflow inspection](evidence/audit/workflow-trigger-inspection.log)

## Outstanding infrastructure and risks

The Cloud runtime had neither adb, an emulator, Gradle nor /dev/kvm. An approved Android builder must supply the independently pinned offline inputs and the already authorized, candidate-bound APKs. The genuine saved-session and loss scopes need separate reserved Android fixtures. A physical-device operator must verify the installed candidate bytes and record the existing physical acceptance checks. The migration driver uses the archived APKs' debuggable package and public accessibility controls. Real timing and UI behavior still need observation.

The remote deduplication and supervisory interfaces need an explicitly authorized self-hosted CI caller, durable shared state and infrastructure with separate dispatch, observation and witness failure domains. The ChatGPT dispatch delay remains unexplained. A local pass cannot cover an external provider or shared-service outage. [Postmortem](POSTMORTEM.md)

## Independent reproduction and operating decision

From a full clone of the engineering branch, preserve the reporting files outside the candidate checkout and detach at the tested commit. Use the documented JDK and preprovisioned dependencies. Opt in to the bounded online cache prime if required.

    git clone --branch engineering/atomic-release-harness https://github.com/user4856vw/preferans-lab.git
    cd preferans-lab
    review=$(mktemp -d)
    cp -a release/atomic/evidence "$review/"
    git switch --detach fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76
    git show -s --format='%H %T'
    (cd "$review/evidence" && sha256sum --check SHA256SUMS)
    export PYTHONDONTWRITEBYTECODE=1
    export HOST_VERIFICATION_DEPS_DIR="$review/host-cache"
    bash tests/host-verification/prepare-dependencies.sh --online
    bash release/atomic/verify-local.sh "$review/replay"
    python3 tools/release_guard.py inventory --path "$review/evidence/acceptance-as-executed.json"

Reconstruct the original, identical rehearsal transports before revalidating its retained execution record.

    controller="$review/evidence/rehearsal/controller"
    mkdir -p "$controller/handoff" "$controller/rehearsal-device"
    git archive --format=tar --prefix=preferans-lab/ fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76 > "$controller/rehearsal.tar"
    cp "$controller/rehearsal.tar" "$controller/handoff/package.tar"
    cp "$controller/rehearsal.tar" "$controller/rehearsal-device/package.tar"
    python3 tools/release_guard.py verify-record rehearsal --output "$review/evidence/rehearsal"

Only the independent reviewer can accept the package after every mandatory scope is signed and bound to the candidate. A later authorized activation requires an independently approved controller, dedicated workflow caller and runner, independent watchdogs and the verified local handoff. Rollback disables the later caller and its authorization, quarantines unaccepted artifacts, preserves evidence and restores the last independently approved workflow through an expected-head update. [Runnable acceptance, activation and recovery procedure](../ENGINEERING.md)
