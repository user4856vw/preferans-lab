# Android migration execution plan

## Qualification and cost

The engineering branch preserves the original 12 REL and 16 FI requirements and adds the pinned migration inventory. The candidate uses application ID org.preferanslab and versionCode 12 so the permanent-signed versionCode 10 and 11 predecessors both qualify for an in-place upgrade. Existing human-facing version 0.4.4 is retained for this engineering candidate. The migration scope consumes already authorized and signed APKs plus a candidate-bound instrumentation APK. It neither compiles APKs during instrumentation nor holds signing credentials.

| Component | Required Android runner configuration | Local observation |
| --- | --- | --- |
| Java | JDK 17 for Gradle 8.9 and Android Gradle Plugin 8.7.3. Host JNI replay uses JDK 21. | OpenJDK 21.0.13+9 compiled the actual Java candidate and existing instrumentation with the pinned Android API 35 host jars. |
| SDK | Android API 35, API-35 x86_64 Google APIs image, build-tools 35.0.0, NDK 27.2.12479018 and CMake 3.22.1 for the authorized builder. | Build-tools 35.0.0 provided apksigner and aapt for public archive checks. Full SDK, SDK manager and NDK were unavailable here. |
| Emulator and ADB | API 35, accelerated KVM, reserved disposable emulator with a named clean snapshot. Pin and record installed versions. Reviewed Google repository references are emulator 37.4.3, platform-tools 37.0.4 and command-line tools 24.0. | No emulator, Android device or /dev/kvm was available. Platform-tools 37.0.4 was downloaded and checksum checked. The initial local ADB server failed to create its read-only home configuration directory. |
| Offline dependency supply | Preverified Gradle artifacts, SDK and NDK inputs and emulator image. Use contract android-dependencies strict offline verification, then an already authorized builder supplies APKs. | All 54 archived host artifacts were available and revalidated. Their inventory and transfer remain byte-for-byte compatible. Gradle and the Android cache were unavailable. |
| Host provision | Dedicated x86_64 Linux runner with KVM, at least 4 vCPU, 12 GiB RAM and 30 GiB free disk for one emulator and signed inputs. Budget about 16 GiB RAM and 40 GiB free if compiling native Android and instrumented APK inputs on the same host separately. | The local container had a two-CPU quota and 8 GiB cgroup memory limit. GitHub's runner inventory endpoint returned HTTP 403 Resource not accessible by integration. Dedicated runner availability is unconfirmed. |

The historical Android job ran for roughly 14 minutes. Toolchain setup and candidate/instrumentation preparation included a 63-second prebuilt-APK step and roughly 11 minutes 33 seconds in the emulator job step. Those times apply to a previous run on a different runner. The proposed job uses one serial emulator, four corruption sub-fixtures and thirteen total predecessor installs. Estimate 45–80 self-hosted runner minutes for the matrix. The controller limits the process to 90 minutes and GitHub limits the enclosing Android job to 105 minutes. Existing inexpensive scopes keep their 10-minute job limit. The reusable workflow targets only self-hosted runners, so projected GitHub-hosted runner consumption is zero. Self-hosted compute, storage and organizational billing terms require confirmation by the executor. Existing package builds are reused across every fixture.

## Provisioned inputs

The independently approved controller and its public trust policy are outside candidate control. The signed grants bind the exact commit and tree, operation, duration and replay budget. The instrumenter runs only on a runner labeled self-hosted, atomic-release, android-migration, with a reserved disposable emulator and a clean snapshot. Verify the label by observing an actual online runner or reserving a separate independently managed device host. An observed job from a different historical GitHub-hosted runner does not qualify this configuration.

The external scope context includes root, trust, authorization, manifest, apk_sha256, instrumentation_apk, instrumentation_manifest, isolated_fixture, serial, clean_emulator_snapshot, budget_root, baseline_apk and pause_predecessor_apk. Builder attestation binds the separate test APK's identity to the immutable source. The target and test package need the same established signing certificate. ADB must have run-as access to the disposable enrolled APK packages. Independently validate APK manifests and installed bytes.

- Code 10 predecessor, 0.4.3, artifact 16493277044 from run 48726880469. APK SHA-256 8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf.
- Code 11 predecessor, 0.4.4, artifact 16566287722 from run 48862409033. APK SHA-256 8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71. This predecessor provides the genuine Stop-to-pause behavior for MIG-07. The older code-10 Stop action did not set paused.
- Expected certificate AC:5C:F8:EC:DF:5E:60:78:E1:C3:62:87:39:F2:26:8A:59:D4:47:29:82:35:E9:C4:10:20:0F:A3:2B:C0:DB:E0.

Provide one isolated AVD and a clean snapshot without either target or instrumentation package. Configure Russian UI labels, disable first-use immersive education and reserve the emulator serial. Scope-specific controls supply deterministic RNG seeds through the test process and controls, without modifying gameplay history. No private hands or raw session preferences enter the evidence package.

## Authorized execution

A later independent executor can validate with the authenticated context on a local Android host first. Use a separate process workspace and retain the same one if the observing command times out.

    python3 tools/verify_process.py start "$STATE/supervisor" --timeout 5500 -- \
      python3 tools/release_guard.py record android-migration \
        --context "$CONTEXT" --output "$STATE/evidence/android-migration" --timeout 5400
    python3 tools/verify_process.py status "$STATE/supervisor"
    python3 tools/verify_process.py wait "$STATE/supervisor" --seconds 45

The GitHub reusable workflow prepares the same command with candidate and scope, and uses an independently pinned controller checkout. It requires an authorized caller and an enabled repository variable, plus signed remote_ci and device_verify grants. It has no direct schedule, push, dispatch or caller. The intended runner command uses the following arguments inside that future authorized job.

    python3 "$APPROVED_CONTROLLER/tools/release_guard.py" ci-run \
      --candidate "$CANDIDATE_COMMIT" --scope android-migration \
      --workspace "$ATOMIC_CI_STATE" --context "$ATOMIC_CI_CONTEXT" --timeout 5400

Candidate and scope concurrency plus durable claims prevent equivalent remote work from running twice. An observer checks the registered process identity, status, stdout, stderr and result artifacts before any retry. Exit 2 from the observer's wait means its observation window ended while the existing run remained unresolved. Process deadline exit 124 is durably recorded apart from worker failure. A failed or interrupted CI claim requires independent terminal observation and explicit retry approval. Partial Android rows remain in the failed scope directory. Reopen the current state before replacement. The signed Android matrix can be reused by the original FI-14 scope through the retained MIG-09 evidence, without reinstalling anything again.

## Fixture and recovery boundaries

The compiled test-only instrumenter uses production controls to create auctions, select a single talon discard, choose ordinary or misère contracts, play a passout and settle a deal. A read-only native replay searches a bounded set of deterministic seeds for the desired branch. The actual fixture comes from the activity's production New pool action, public buttons and legal card taps. Fixture resets take place between scenarios. Predecessor and candidate are installed once per fixture with in-place replacement for the upgrade. The app snapshot is compared before any intentional resumption, alongside live actor, tricks and application observations. The completed-deal fixture verifies the next deal separately.

The corruption variants mutate original on-device data in isolated fixtures, observe the production rejection dialog, check that corrupted bytes and statistics are preserved, and restore the preserved original for a positive control. A deleted save must fail comparison even when launch succeeds. For interruption, the test force-stops a demonstrated live app process after committed gameplay, then stages the actual Android SharedPreferences boundary with a valid original backup and a truncated primary. It also reproduces the durable state with committed settlement and a missing derived statistics file. Android recovers the backup and production code repairs the statistics keyed by the original deal. These are the boundaries that exist in the app. No separate schema-migration transaction is simulated or claimed.

An actual Android matrix remains outstanding until authorized inputs and a capable runner or disposable local device host are available.
