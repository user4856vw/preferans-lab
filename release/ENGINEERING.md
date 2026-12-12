# Release engineering

The atomic process uses the repository's existing release guard entry point. The legacy graph and structural unit tests remain available for reproducing historical work. Three positional JSON arguments from the historical progress procedure are rejected by the executable. Current progress comes from the verified Git journal.

## Reproduce local verification

Use Linux with Git, Python 3.11 or newer, curl, OpenSSL with Ed25519 verification, Bash, GCC with C++20, CMake and a JDK with JNI headers. Keep evidence and local dependency data outside a clean, full checkout of the exact candidate.

    export PYTHONDONTWRITEBYTECODE=1
    export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/verified-host-cache
    export JAVA_HOME=/absolute/path/to/jdk
    # Provision once with explicitly authorized HTTPS access.
    bash tests/host-verification/prepare-dependencies.sh --online
    # Reuse the verified cache offline.
    bash release/atomic/verify-local.sh /absolute/path/to/new-evidence

Use PREFERANS_JNI_HEADERS to supply matching JNI headers when Java and its headers have separate installations. The entry point runs all local faults, native regressions, rehearsal, dependency checks and the archived Robolectric, Java and release-guard regressions. It preserves scope records, result files, stdout, resource measurements, the implementation patch and atomic rehearsal receipts. The output must start outside the checkout and each new recorded attempt uses a new evidence location.

    python3 tools/release_guard.py inventory
    python3 tools/release_guard.py verify-record fault --output /absolute/path/to/new-evidence/fault
    python3 tools/release_guard.py rehearse --workspace /absolute/path/to/rehearsal

The rehearsal transports a Git archive through one controller invocation and checks a byte-identical local handoff. Its delivery receipt is typed rehearsal and contains a tar archive. It exercises intake, verification, persistence and recovery without obtaining an APK, a signing key, a CI runner, a publishing service or a physical device.

## Audit and update the engineering branch

Read the candidate and default-branch workflow triggers, rulesets and current engineering ref. The two broad push workflows explicitly exclude the engineering branch. Other existing push paths remain scoped. The atomic workflow is reusable-only, needs an authorized caller and an enabled repository variable, and targets a dedicated self-hosted runner. An independently pinned controller checkout authorizes the candidate before its tests execute. No caller or enabled variable is provided by this branch. Check create and downstream workflow triggers and do not open a PR or dispatch a workflow during this assignment.

The update helper checks the candidate's workflow tree against the inspected SHA-256, ensures the explicit branch exclusions, restricts the target to the engineering ref and proves the expected head is an ancestor. For creation use an empty exact lease. For an update pass the inspected full remote SHA as --expected. The Git server rejects stale leases. Keep the failed diagnostic and re-inspect any changed head.

    git ls-remote --heads origin refs/heads/engineering/atomic-release-harness
    git ls-tree -r HEAD -- .github/workflows | sha256sum
    python3 tools/release_guard.py push-engineering --authorization /external/grant.json \
      --workflows-sha256 WORKFLOW_TREE_SHA256 --dry-run
    # Add --expected EXPECTED_COMMIT for an existing ref.
    python3 tools/release_guard.py push-engineering --authorization /external/grant.json \
      --workflows-sha256 WORKFLOW_TREE_SHA256

A local grant binds candidate, authorizing operator, authorization reference, expiry and per-operation limits to a reservation ledger. A reviewer-provisioned grant for release, Android or remote work uses an Ed25519 authorizer attestation. Operation names and default-deny logic are in [checkpoint.py](../tools/release_engineering/checkpoint.py). An explicit --online invocation authorizes bounded host dependency download. The release controller imports artifacts produced by a separately authorized builder. It holds no signing or publishing commands.

## Trust, source and evidence

Use an external trust policy version 1 with contract_sha256 matching the independently pinned contract and keys mapping identities to distinct Ed25519 public keys. The independently reviewed test_sources map pins the required tests and their runner implementation bytes. Use python3 tools/release_guard.py test-pins to emit a map for review. The reviewer keeps the approved map outside the candidate, so a same-name test substitution cannot pass the acceptance gate. Each key specifies a role and PEM public_key. An envelope contains version, key_id, payload and Base64 signature. The signed message is canonical UTF-8 JSON with sorted keys, compact separators and ASCII escaping, containing version, key_id and payload. The pinned contract is [contract-v1.json](atomic/contract-v1.json). Independent configuration controls the key roles and the contract pin.

| Role | Trust responsibility |
| --- | --- |
| authorizer | Authorize exactly one candidate, concrete operations, execution budget and expiry |
| builder | Attest to the APK manifest, candidate, bytes, application ID, version and signing certificate |
| producer:SCOPE | Attest to results and hashes preserved by that scope's actual executor |
| dependency-reviewer | Pin the full Android dependency and SDK inputs for the exact candidate |
| scheduler | Record expected execution and dispatch deadlines from scheduler-owned data |
| watchdog | Observe dispatch, process lifecycle, progress and completed evidence from outside the worker |
| watchdog-witness | Observe watchdog liveness from a separately deployed failure domain |
| ci-observer | Correlate provider run IDs and attempt numbers with durable claim outcomes |
| device-operator | Record physical acceptance observations for the installed APK |
| independent-reviewer | Independently reproduce or verify each mandatory scope and attest to the complete acceptance inventory |

An execution statement binds scope, candidate, contract hash, execution.json hash and nullable APK hash. The execution JSON holds exact argv, inventory, environment, timing, resource consumption, exit status and hashed artifacts. A trusted runner observes process exit and reports. The signed statement authenticates its producer and bytes. Independent verification checks that producer, its isolation and raw artifacts, and reproduces the checks where possible. A signature cannot establish that the producer or runner executed honestly.

The file tree is clean, including ignored files and skipped index entries. Git validates the baseline ancestry and candidate tree. The implementation receipt validates the full binary-capable Git diff. The progress fingerprint excludes prose and Python comments. A changed status document, timestamp or earlier substantive fingerprint cannot reset the counter.

## Real integration inputs

Run each contract scope with its exact command through the recorder. Put an external context at the same path for the operator and its authorized worker. The controlling process supplies the path in ATOMIC_CONTEXT and stores the context snapshot with evidence. Store complete scope directories at the execution root using their contract scope names. There is no conversational handoff between stages.

    python3 tools/release_guard.py record SCOPE --context /external/scope-context.json \
      --output /external/execution-root/SCOPE --timeout SECONDS

All external contexts require authorization and trust paths. Supply an external budget_root for shared reservations. APK verification contexts identify root, manifest, baseline_apk and unexpected_apk. The known build-10 archive and its APK hash are pinned. The builder's attachment must identify the exact candidate revision and version read from source. Regression contexts also identify the externally supplied instrumentation_apk and instrumentation_sha256 and the reserved device serial. Device verification uses the running app's installed APK SHA-256. The Android regression scope also requires proof from the existing ApkProofRunner inside every invocation.

The migration context declares isolated_fixture true, identifies baseline_apk, candidate_apk and the manifest-bound apk_sha256, and names one reserved debuggable adb device with no Preferans Lab installation. Both APKs must use the permanent certificate. On the fixture the driver creates and settles an actual game, leaves a later deal unfinished after at least one trick, verifies package identity and UID across adb install -r, restores score and the public play history, then finishes and reopens the game twice. Private preference reads stay in the test process and the evidence contains observations without deal seeds, private hands or raw preferences. The loss scenario deletes only that test-owned session after the upgrade, checks deletion occurred and verifies rejection. Use separately provisioned clean fixtures for the positive and negative scopes.

The Android dependency scope verifies Gradle checksum metadata, every cached module artifact, and supplied SDK toolchain checksums. The scope expects an externally authenticated dependency inventory with candidate, metadata_sha256 and toolchain_sha256. Source coordinate and file checks are strict. Preprovision the vetted cache before execution. Use Gradle offline with strict verification metadata for any separately authorized builder. The host scope reuses the repository's 54 locked hashes, verifies every hit and derives classes.jar only from a verified AAR. It never uses an unconstrained Maven resolver. Curl retries only transient failures, honors Retry-After within the remaining budget and stops with diagnostic output.

GitHub concurrency serializes by repository, commit and scope. The shared claim store persists identity, ownership, terminal outcomes and receipts across runs, so a queued rerun can short-circuit before running tests. Passed results must still verify. Recover a failed or interrupted claim via ci-recover with a watchdog-signed terminal observation for the exact owner and attempt. Use the exact failed number as retry_of. A dedicated self-hosted runner, shared durable storage, authenticated CI observation and an approved caller are external prerequisites for this scope.

The supervision scope consumes separately attested scheduled occurrences, provider and process observations, and watchdog witness observations. The schedule identifies the expected dispatch even if the worker never starts. The worker writes a liveness heartbeat outside the checkout under the checkpoint lock while a stage is active. Reopening a terminal checkpoint leaves its original heartbeat and evidence intact. The observer separately checks stage receipt progression. The local process adapter checks Linux process birth identity to recognize PID reuse or disappearance. The supervise command consumes trusted external schedule, observation and witness paths, verifies the completion receipt and persists the resulting diagnosis. Independent observers should be deployed in separate scheduler, runtime and storage failure domains, with independently provisioned keys and clocks. Operating all observers in one Cloud instance or one scheduler leaves dispatch, clock, account outage and storage corruption in a common failure domain. Local tests establish detection and fail-closed behavior. External deployment and fault exercises require independent infrastructure.

## Recovery

Re-run the same rehearsal with its original workspace after an interruption. Checkpoint version, checksum, candidate, graph, authorization, completed evidence, attempt budget and stage ordering are verified before resumption. A complete stage receipt is recovered at its exact file path. An unfinished replayable stage gets one bounded retry with a new reservation. The local handoff uses a verified staged file and an atomic no-overwrite link, so interruption after delivery cannot silently substitute or duplicate bytes. Terminal failures preserve diagnostics and evidence. Use a new authorized successor workspace after correcting inputs or changing the approach.

    python3 tools/release_guard.py progress --journal /external/progress.json --iteration ITERATION_ID

Each iteration is keyed by a unique identifier and an actual descendant commit. The second consecutive no-progress result persists failure. After a substantive different implementation, run the same command with --remediate on its verified descendant. Keep the earlier journal and failure observations. There is no automatic resumption of old scheduled automations.

## Acceptance, later activation and rollback

Prepare an independent inventory outside the immutable source tree with the fixed identifiers, accepted test scope and exact signed evidence references. The acceptance gate checks every scope and the independent reviewer's signed decision over that candidate, APK, inventory and evidence hashes. The local release run consumes the same verified inputs and only creates an atomic byte-identical handoff. Any invalid or missing scope fails closed.

    python3 tools/release_guard.py accept --context /external/release-inputs.json \
      --workspace /external/acceptance-review
    python3 tools/release_guard.py release --context /external/release-inputs.json \
      --workspace /external/release-execution

The release context maps root, trust, manifest, inventory, review and authorization to the approved resources. The independent acceptance result authorizes review of a later activation proposal. A separate operator decision is required to deploy a trusted caller, reserve equivalent authorized runners, provision separate watchdogs and start release operations. Roll back by disabling the later caller and its authorization, quarantining the unaccepted handoff, preserving all evidence and restoring the last independently approved workflow through a reviewed expected-head update. Retain the last authorized APK and checkpoint inventory for recovery. Keep product branches and published artifacts subject to their own authorization.

## Supplemental Android migration acceptance

The original pinned acceptance inventory remains mandatory. The additional migration contract requires all ten Android cases and an authenticated local migration regression and discovery scope. Real fixture execution, pre/postgame fingerprints, and exact installed bytes are mandatory for Android evidence. The legacy loss scope uses the validated result for MIG-09 from the single authorized matrix. [Environment, fixture boundaries, and bounded execution](atomic/migration/ANDROID-EXECUTION.md)
