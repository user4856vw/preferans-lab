# WP11 device and upgrade execution plan

## Entry conditions

An independent reviewer must select the tested source, candidate app and instrumentation manifests, exact approved variant, and a reserved Android environment. Review the compatibility evidence and confirm the versionCode allocation first. The evidence producer must link source commit and tree, signed APK SHA-256, permanent signing certificate, package version, both installed APK file hashes, the app's in-process APK proof, and observed data. The APK delivered after acceptance must be the same bytes tested. The delivered 0.4.5 was debuggable. Current private-file checks use run-as in disposable installations. Any later non-debuggable candidate requires an approved equivalent in-process evidence path and qualification of those exact bytes. [APK and runner inputs](ARTIFACTS-AND-ENVIRONMENT.md)

Use a fresh emulator snapshot for each independent fixture. Once a fixture is enrolled, install the candidate with `adb install -r` with the predecessor present. Capture application ID, package version, UID and firstInstallTime before and after the install. Check the actual installed APK via `pm path`, `sha256sum`, and the target process proof. Keep the same installed copy and UID for subsequent play and races inside that fixture. Uninstallation, clearing application data and restoring a clean emulator snapshot are forbidden within a positive upgrade fixture. Snapshot resets are permitted between independently isolated fixtures. Fault tests work only on disposable emulators.

Record each invocation's exact command, stdout and stderr, test IDs, observed completion codes, timeout or failure status, package/cert/UID proof and wall time. Record SDK, display dimensions and density, font scale, orientation, CPU ABI, Java/Gradle/SDK/NDK/CMake versions and evidence producer. For experiments, record requested, started, completed, failed and censored deals, actual allocations per move and the CPU/wall/memory usage. Retain the logs of unsuccessful cells. For negative tests, retain observed fault markers and a separately observed rejection or recovery. Report unknown values as unknown. Do not retain raw competitive saves, hands or seeds in shared review logs. Signed acceptance is a separate independent decision.

## Separate predecessor matrices

The existing REL/FI migration scope requires the pinned 0.4.3/10 and 0.4.4/11 APKs and ten MIG IDs with 13 fixture variants. Run it through the frozen controller. Its MIG-09 loss observation is the input to FI-14. The additional WP11 matrix uses the actual signed 0.4.5/12 APK for all ten scenario IDs and 13 fixture variants. It validates the full v2 snapshot. It uses real production play and persistence and exercises all phases before intentional continuation.

| Case | Genuine saved state or injected fault | Evidence required |
| --- | --- | --- |
| MIG-01 | Unfinished auction with public bid history at the selected actor | Exact auction state and actor, then legal continuation |
| MIG-02 | Talon picked up and one pending discard selected | Exact selection, talon handling and public view |
| MIG-03 | Ordinary contract after at least one completed trick | Exact card, trick and scoring state, then settlement once |
| MIG-04 | Unfinished misère | Exact misère position and info boundary, then settlement once |
| MIG-05 | Unfinished raspas | Exact passout history, turn and feasible play |
| MIG-06 | Real completed deal before the next deal, real training completion, production archive save and representative settings | Stable snapshots, index and allowlisted private files. Reopen the original archive in the training table. Starting the next deal must retain both settlements exactly once. |
| MIG-07 | Active automatic session explicitly stopped by the public control | Stored pause and history preserved. No unsolicited actions on reopen. A deliberate resume advances legally. |
| MIG-08 | Four isolated variants of genuine save corruption | Malformed, missing, type-invalid and inconsistent history are rejected. Preserve evidence and recover the original. |
| MIG-09 | Delete a confirmed existing save on a disposable installation | Successful launch with a new table must fail the exact-position comparison. Preserve the observed loss for FI-14 separately under the frozen scope. |
| MIG-10 | Kill the process with a committed position. Reproduce the actual preference backup and partial write. Remove derived statistics after verified settlement in a separate recovery step. | Restore the committed position, preserve information boundaries and repair statistics once. Distinguish process termination and backup recovery from sudden power loss. |

For the 0.4.5 scope, `prepare045UpgradeData` saves real competitive, archived and training records. Independently validate the existing package bytes first and compare the complete logical session with `source_version=2`. For settings, archives and training, observe actual predecessor files before replacement, immediately after replacement and after the first validated restoration. Store only path and digest. Verify visible settings and archive replay as well as file equality. The candidate history introduces new research archive and training formats. When a format did not exist in the predecessor, record absence explicitly and exercise a separate candidate restart and legacy-format compatibility fixture.

Use the existing pinned scope context and an external approved builder's manifest and authorization. The 0.4.5 context additionally names `delivered_045_apk`. It must reference the official bytes. Use an external evidence root. The following commands are for the later separately authorized device stage.

```bash
python3 tools/verify_process.py start "$STATE/pinned-migration" --timeout 5500 -- \
  python3 tools/release_guard.py record android-migration --context "$CONTEXT" \
    --output "$STATE/pinned-migration-record" --timeout 5400
python3 tools/verify_process.py start "$STATE/delivered-predecessor" --timeout 5400 -- \
  python3 -m tools.wp11_045_upgrade --context "$CONTEXT_045" \
    --output "$STATE/delivered-predecessor-record"
```

Record validated independent acceptance for the original scope through the original controller. The additional 0.4.5 logs do not satisfy the original predecessor or FI-14 contract. Run the independent Reviewer sign-off only after actual execution on both exact configurations and the other gates.

## WP10 and retained device checks

[The checked inventory](ANDROID-INVENTORY.json) names the 44 retained methods and eight new methods. Count distinct method IDs and actual executed invocations separately. Parameterized MIG variants, duplicated layouts and intentional interruptions explain why execution counts differ from method discovery.

- **Existing UI and lifecycle.** On API 35 run the existing `TableSmokeTest`, `DeviceResourceTest`, `EngineDiagnosticsTest`, `MascotTest`, `StageOneSettingsTest`, `StageTwoTrainingTest`, the migrated data cases and the SAF tests. Collect actual progress, settings, scoring, hand visibility and exactly-once evidence. Settings tests verify unchanged state on cancellation. Test rotation during pending computation, stopped automatic play, restored training and archived replay. Collect screenshots only after behavior has been verified.
- **Presentation and export.** On a disposable signed installation populated by MIG-06, run `StageFourDeviceTest#localizedStatisticsRemainReachableAfterRotation` with `-e fixture wp11-disposable -e font_scale 1.6` after setting the device to font scale 1.6. The test visits both interface languages, waits for rotation and accessibility controls, and compares copied JSON with the live read-only projection. Repeat at scale 2.0 on compact and tablet layouts. Traverse Home, training setup, automatic and paired results, archive detail and the unified table. Confirm UI labels, denominator, role, original-line and hindsight marking against actual measured results. Record whether controls are reachable on each profile.
- **Actual SAF.** With the exact app and matching test package already installed, run the six existing provider cases using `tools/run_stage_one_saf.py` and its checked install digests. It exercises both Android's Downloads provider and the controlled test provider through Android's real DocumentsUI, Binder and URI grants. Use the same real provider to export a completed and a partial research run through the WP10 JSON, CSV and readable report actions. Reopen bytes, parse the same logical fields, check UTF-8 and denominator parity, create a destination collision and provoke a failed publication. Confirm that completed original bytes and unrelated data survive. Retry after recovering the staged state. Retain the dynamically created file identity, expected/observed digests and grant/recovery observations. [Existing Stage I command and cases](../../../stage-i/corrections/DEVICE-PLAN.md)
- **Experiment engine and interruption.** Run `StageFourDeviceTest#recoverPublishedResearchDealAndBlockIncompatibleContinuation` with an inexpensive real native deal. The test leaves the checkpoint behind a published record and opens a new reader twice. It compares actual JSON/CSV counts and requires a different engine identity to refuse resume without losing the readable result. Also exercise the live writer and exact replay through the graphical table. Run an interruption while a deal is uncommitted and after publication before checkpoint advancement. For legacy data, preserve v1 manifests read-only and open replay/export; initialize new work only by explicit action. Verify deterministic matching-engine continuation and unchanged competitive and training data across the research run.
- **Atomic index batch.** On a restored genuinely settled pool, run `StageFourDeviceTest#rejectConflictingBatchOnDevice`. Both conflicting orders and an unrelated pending key must leave the persisted index bytes unchanged. The control confirms an exact duplicate remains idempotent. Verify that the canonical restore path still succeeds.
- **Retirement and restart.** Use an isolated copy of a real two-settlement pool produced by signed predecessor play and explicit continuation. `StageFourDeviceTest#adaptRealSettlementsForLegacyRetirementFault` is a separate controlled format experiment. It projects one real settled row to its old unclassified fields and drops that row's derived index entry, without changing its ordinal, contract or settlement vectors. It is not genuine predecessor migration evidence. Take a disposable fixture snapshot. Test close and reset separately before and after the convention-file commit, and keep a recoverable copy for each fault variant. No fixture-generated synthetic row enters the positive 0.4.5 matrix.

For each retirement action, select the exact method and reserve separate observation directories. Example selectors for reset at the early boundary follow. Use `close` and `after` for the other combinations. The stage before the convention commit removes the one derived identified row before the action to guarantee a real first index write.

```bash
adb -s "$SERIAL" shell am instrument -w -r \
  -e class org.preferanslab.StageFourDeviceTest#terminateAtRetirementCommitBoundary \
  -e fixture wp11-disposable -e retirement_action reset -e retirement_stage before \
  org.preferanslab.test/org.preferanslab.ApkProofRunner
adb -s "$SERIAL" exec-out run-as org.preferanslab cat files/release-migration-observation.json
adb -s "$SERIAL" shell pidof org.preferanslab
adb -s "$SERIAL" shell am instrument -w -r \
  -e class org.preferanslab.StageFourDeviceTest#recoverRetirementInFreshProcess \
  -e fixture wp11-disposable -e retirement_action reset -e retirement_stage before \
  org.preferanslab.test/org.preferanslab.ApkProofRunner
```

The deliberately terminated invocation must emit the selected marker with PID, boundary and file hashes, then stop. A PASS for that invocation or a live writer PID invalidates the fault experiment. Capture both commit-store digests before each fresh process launch. Reopen twice with the exact installed APK and compare logical results after excluding the observed process ID. Before commit require the original active/retired/identified counts `1/0/1` and preserved original snapshot digest. After commit require `0/1/1`, the retired row and provenance once, and the intended closed or new active state. Observe interruption on both sides, an unconfirmed filesystem write with the old session usable and unchanged, and retry after restoring the writable fixture. Keep filesystem obstruction on the disposable device only, preserve old bytes before any injection and confirm that the obstruction actually took effect. The reviewed host fault evidence does not establish a device guarantee under permanent disk failure.

## Device and release gates

| Configuration | Mandatory record before acceptance |
| --- | --- |
| API 35 x86_64 phone emulator | One complete signed upgrade matrix for each predecessor scope, real Android regression, both SAF providers, archive/legacy failures, rotation and large text |
| API 26 and an intermediate supported API | Signed installation/launch, representative in-place restore and play, storage, lifecycle and accessibility checks. Verify any API-specific constraints from actual execution. |
| Recent Android, larger phone and tablet | Layout and touch targets in both orientations, keyboard/picker behavior, rotation, measured workloads and font scale 1.6/2.0 |
| Physical arm64-v8a device under authorized acceptance | Signed exact-byte installation, in-place upgrade and preservation of records. Exclude destructive fault cases. Record installed identity and observed responsiveness. |
| Exact release candidate and reviewer | Candidate/target and test APK identities, tested equals authorized handoff, isolated infrastructure, live scope dedup/retry evidence, independent supervision and final atomic gate, then separate release authorization |

Treat device or hosted timeouts as unresolved until the existing process and its logs are recovered. The watchdog and independent witness require an actual separate failure domain and authenticated dispatch/terminal records. When Android, funding or external trust prerequisites are absent, maintain explicit blocked entries in the gate matrix. Roll back an unsuccessful release qualification by retaining all evidence, quarantining the failed candidate and leaving the authorized 0.4.5 artifact available. A production downgrade is not a recovery procedure. Preserve user data and do not clear a physical device.
