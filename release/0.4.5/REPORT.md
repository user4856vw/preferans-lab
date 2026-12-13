# Preferans Lab 0.4.5 consolidation

**Decision.** Signed, upgrade-tested 0.4.5 candidate delivered. Formal independent atomic acceptance remains outstanding.

The application and migration histories were integrated on `engineering/0.4.5-consolidated`. The source candidate is `91523be027d004b8accd575ba91a1eac2cd285af` and its tree is `393e3eb7f703d807367f727854f4203743f8ea03`. [Source branch](https://github.com/user4856vw/preferans-lab/tree/engineering/0.4.5-consolidated) · [Implementation diff](https://github.com/user4856vw/preferans-lab/compare/8fea1820225698984c32460a86e7a3ede230ea92...91523be027d004b8accd575ba91a1eac2cd285af) · [Changed files](evidence/source/changed-files.tsv) · [Commit and tree inventory](evidence/source/changes.log)

| Input | Commit | Tree |
| --- | --- | --- |
| Common integration baseline | `45a13e59ef95f81bd454591793e625fed57e1f34` | `48ea33768a9068761e9903bec7ccfd7abe3885be` |
| Development | `8fea1820225698984c32460a86e7a3ede230ea92` | `0224326a06408fe38db968af737e3bae732de25e` |
| Audited migration source | `58aef23996daef8f74f25b81fdc39bcf6aaa930c` | `58f603269812c91c740ffa528d0342709abf8aa7` |
| Migration bundle and evidence ref | `d34efeb5c81b5bd71ca953e76c59a763aedfe271` | `fe7013de141ad68c03989c6ea9ba6f20ff76341a` |
| Integrated candidate | `91523be027d004b8accd575ba91a1eac2cd285af` | `393e3eb7f703d807367f727854f4203743f8ea03` |

The incremental migration bundle matched its recorded SHA-256 `b95376f57cffcc7b708a965b2dea4987f58388a256290fff18f0b24671ad5978` and imported into a repository containing the audited prerequisite. Its recorded migration source is an ancestor of the integrated candidate. [Bundle verification](evidence/source/verified-migration-bundle.log) · [Pinned contracts](evidence/source/acceptance-pins.sha256)

## Acceptance matrix

The machine-readable index binds the A/B tracks, 12 REL requirements, 16 FI controls, six migration findings and ten migration scenarios to the tested candidate and hashed evidence. The independent acceptance inventory remains governed by the pinned contracts. [Machine-readable evidence matrix](acceptance.json) · [Evidence checksums](evidence/SHA256SUMS)

| ID | Status and implementation | Checks and remaining evidence |
| --- | --- | --- |
| A1 | Passed. Recovered the JNI and Java test harness and all three registered host classes. | The development baseline passed 50 native tests and 26 of 27 host executions. The Auto acknowledgement test exposed the original failure. The integrated candidate passed the same registered scenarios. [Baseline](evidence/baseline/stdout.log) · [Host inventory](evidence/local/migration-local/test-inventory.json) |
| A2 | Passed in host and Android scopes. Archive saves are idempotent. Inspect, rename, delete with confirmation and open-card training use separate storage and a training-only replay. | The JNI host tests round-tripped real completed play, confirmed rename/delete/restart, and compared the competitive snapshot and statistics byte-for-byte. The Android 0.4.4 upgrade test saved a real migrated deal, reopened and renamed it, stepped through it in training, and checked deletion confirmation. The competitive record stayed byte-for-byte identical. The archived 0.4.4 release predates the archive UI. [0.4.4 upgrade and archive evidence](evidence/ci/fifth/migration/upgrade-from-044.json) |
| A3 | Passed in the executed scopes. Auto has a 0.5–10 second custom interval, one-action stepping, explicit stop and resume, and visible paused/running state. | Host tests verified exactly one committed discard or declaration, cancellation of queued work, acknowledgement, and replacement of a pending delay. Android covered competitive Auto, forced moves, lifecycle rotation and cancellation. The custom interval and one-step actions have explicit host coverage. [UI test IDs](evidence/ci/fifth/android-ui/status.json) |
| A4 | Passed for persisted competitive play, archived deals and stored training statistics. The signed predecessors use the existing versioned restoration path. The short-lived development snapshot with a pause flag has an explicit conversion. The pool menu offers confirmed termination. | Host tests verified paused restart, corruption, and explicit termination. The Android tests exercised process termination, interrupted preferences recovery and recreation as well as an authentic 0.4.4 migration. The separate ordinary practice variation is in memory. [Migration matrix](evidence/ci/fifth/migration/migration-matrix.json) |
| A5 | Passed on the tested phone configuration. Existing responsive views and per-seat hand order remain in use. The board now identifies the dealer and current actor. | Host checks verify restored seat/dealer and rotation between deals. Android UI tests covered portrait, landscape and enlarged font scale. Other screen sizes and device configurations remain open. [Emulator and screen identity](evidence/ci/fifth/migration/execution.json) |
| A6 | Passed in the covered scopes. The existing terminal JSON and text sharing formats remain available. A completed JSON deal opens in isolated training with legal alternatives and back/forward navigation. | Host checks verify a completed JSON round-trip and reject a partial history. Device coverage is listed with the Android runs. |
| A7 | Passed in the covered scopes. Native competitive decisions still receive actor-local information. Bids and defence use the actor's hand, pickup uses the actor's twelve cards and public bids, raspas uses public led-suit rules, and ordinary/misère analysis uses an InformationSet. | Native and JNI regressions include `pickup_advice_actor_local_and_cumulative`, `misere_exposure_boundary`, `training_information_boundary`, and the archived-replay isolation checks. [Native inventory](evidence/local/native/results.json) |
| A8 | Passed on the tested host and Android configuration. Existing strategic fixtures and literature corpus retained. | All 30 Android UI executions passed. The larger-font run repeats three named UI tests with font scale 1.3. All 27 distinct pre-existing UI methods ran. [Exact UI test IDs](evidence/ci/fifth/android-ui/status.json) · [Local execution records](evidence/local/) |
| B1 | Passed. Recovered and verified the audited baseline bundle and ancestry. | [Bundle log](evidence/source/verified-migration-bundle.log) |
| B2 | Passed. Replayed all 107 previously registered executions against the integrated checkout, plus additional regression executions and all seven rehearsal stages. | [Local execution records](evidence/local/) · [Rehearsal](evidence/local/rehearsal/results.json) |
| B3 | Passed. Standard GitHub-hosted Ubuntu runner with hardware acceleration, Temurin 17, Gradle 8.9, NDK 27.2.12479018, CMake 3.22.1 and a disposable x86_64 API 35 emulator. | The run built and installed both APKs, launched both signed predecessors, executed real Android instrumentation and archived the result. The phone profile had a 1080 × 2400 display with density 420. The successful build reused the qualified Maven Central mirror and completed an offline build confirmation. [Android run](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875) |
| B4 | Passed on the disposable emulator. Existing MIG-01–MIG-10 contracts preserved. Added a 0.4.4 path for actual completed competitive play, a training record, settings and the migrated archive operation. | All 10 scenarios and 13 fixture variants passed, including the four corruption variants. The separate signed 0.4.4 upgrade preserved the existing UID, game, ledger, competitive statistics, settings and training records. Archived replay left the pool unchanged. Continuing settled the next deal once and retained both statistics rows. [Android case inventory](evidence/ci/fifth/inventory.json) · [0.4.4 proof](evidence/ci/fifth/migration/upgrade-from-044.json) |
| B5 | Passed for the live workflow claim and tested app persistence. Candidate/scope concurrency and an exact candidate claim precede builds. Prior success blocks duplicate work. Retrying an eligible failure requires its run ID. | Local fault controls cover duplicate attempts and stale writes. A deliberate duplicate dispatch for this exact completed source was rejected by the claim step. Checkout, signing, build and emulator work were skipped, and the probe created zero artifacts. Android interruption checks verified that settlement and statistics were recorded once. [Duplicate probe](https://github.com/user4856vw/preferans-lab/actions/runs/49120346267) · [Exact diagnostic](evidence/ci/dedup/diagnostic.log) |
| B6 | Partially verified. The Cloud observer independently polled GitHub for the exact run identity and recorded worker progress and terminal states. | Local supervision failures passed. Independent external scheduler/witness trust, a separate failure domain and live independent supervision acceptance remain outstanding. |
| B7 | Blocked on independent acceptance. The pinned REL/FI and migration contracts remain unchanged. | Local gate inventory and fault controls passed. The acceptance command rejected unavailable independent release inputs. [Gate rejection](evidence/local/accept-without-external-context.log) |
| B8 | Passed for the signed delivery candidate. Source integration is reviewable at the immutable candidate. | The downloaded package matched the GitHub archive hash, required signer and APK SHA-256 observed across Android UI and genuine migration. [Download the signed APK ZIP](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875/artifacts/16678323715) · [Byte verification](evidence/ci/fifth/independent-byte-verification.json) |

## Migration observations

Each positive fixture was created by app operations and persisted through the predecessor's production code. The comparison ran before intentional continuation. The records contain logical hashes and phase observations, including the public-information checks. [Fixture and settlement measurements](evidence/ci/fifth/migration/migration-matrix.json)

| Case | Android result |
| --- | --- |
| MIG-01 | Passed. Restored a pending auction, then continued and settled it. |
| MIG-02 | Passed. Restored the talon pickup with a partial discard. |
| MIG-03 | Passed. Preserved and continued an unfinished ordinary contract. |
| MIG-04 | Passed. Preserved and continued an unfinished misère. |
| MIG-05 | Passed. Preserved and continued an unfinished raspas. |
| MIG-06 | Passed. Restored a completed deal without settling it again. |
| MIG-07 | Passed. Restored a paused automatic session and observed it stay paused until deliberate resume. |
| MIG-08 | Passed. Confirmed and rejected malformed data, a missing field, an invalid value type and an inconsistent history. |
| MIG-09 | Passed. Confirmed removal of the real session and rejected the subsequent launch as migration evidence. |
| MIG-10 | Passed. Confirmed process termination and partial-write recovery. Verified exactly one statistics repair and public-state isolation. |

## Local reproduction

The candidate passed **140 local test executions**. The total includes
23 fault and controller controls, 50 native tests, all registered host
checks, and snapshot and supervision checks. All 54 pinned host
dependencies validated. The 7-stage rehearsal passed with identical
archive bytes. The local Android instrumentation build compiled and discovered 34 methods.
The clean-checkout command returned exit code `0` in 116.974 seconds. Its test totals include
39 Robolectric, 8 JVM, 7 legacy guard, 1 standalone, 7 comparator and metadata,
and 5 supervision and preflight executions. [Commands, elapsed time, and exact counts](evidence/local/totals.json) · [Supervised process status](evidence/local/supervised/status.json)

From a clean full clone with the verified 54-file host cache and JDK/JNI headers, use a fresh evidence directory outside the checkout.

```bash
git fetch origin engineering/0.4.5-consolidated
git checkout --detach 91523be027d004b8accd575ba91a1eac2cd285af
test "$(git rev-parse 'HEAD^{tree}')" = 393e3eb7f703d807367f727854f4203743f8ea03
export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/verified-host-cache
export PREFERANS_JNI_HEADERS=/absolute/path/to/jni-headers
export PYTHONDONTWRITEBYTECODE=1
python3 tools/verify_process.py start /absolute/path/to/process-evidence --timeout 720 -- \
    bash release/atomic/verify-local.sh /absolute/path/to/scope-evidence
python3 tools/verify_process.py wait /absolute/path/to/process-evidence --seconds 60
```

If the waiting command returns before completion, recover the original process outcome with `tools/verify_process.py status` or `wait` using the same evidence directory. Each scope's `execution.json` contains the exact command, candidate/tree, environment, measured duration, resource usage, exit status, test inventory and file hashes. The retained rehearsal receipts refer to byte-identical local tar attachments. Their digests are recorded for reproduction. The local tar copies and transient build products are outside Git.

## Android execution and release controls

The successful candidate used one emulator job. The full job took 44 minutes 33 seconds. The migration driver took 1,807 seconds and recorded 75 instrumentation invocations with exact command, elapsed time, exit status, and stdout/stderr. Five additional instrumentation invocations ran the UI suites for a total of 30 UI test executions. [Provider record](evidence/ci/fifth/stdout.log) · [Migration commands and results](evidence/ci/fifth/migration/instrumentation/) · [UI commands](evidence/ci/fifth/android-ui.log)

| Run | Observed outcome |
| --- | --- |
| [49106350868](https://github.com/user4856vw/preferans-lab/actions/runs/49106350868) | Built the signed packages and performed a synthetic 0.4.3 in-place data control. The metadata parser rejected the legitimate versionless test APK before genuine migration. AAPT reproduced the metadata format. |
| [49107313029](https://github.com/user4856vw/preferans-lab/actions/runs/49107313029) | Both original Maven Central endpoints returned HTTP 429. The build stopped after the configured bounded attempts. The replacement mirror matched the affected source POM hashes. |
| [49108309113](https://github.com/user4856vw/preferans-lab/actions/runs/49108309113) | Built and signed through the mirror. Genuine cases stopped in predecessor Home setup. Android UI passed 29 of 30. The remaining test had encoded a legacy fixture with a version 2 header. |
| [49111869062](https://github.com/user4856vw/preferans-lab/actions/runs/49111869062) | All 30 Android UI executions passed, including midplay restoration. MIG-09 passed. Several other cases reached exact restoration before continuation or archive actions raced Activity resumption. |
| [49115557875](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875) | All ten migration scenarios, the extra signed 0.4.4 upgrade and all 30 Android UI executions passed. The workflow uploaded the tested APK. |
| [49120346267](https://github.com/user4856vw/preferans-lab/actions/runs/49120346267) | Deliberate duplicate dispatch failed as expected before checkout, signing, build or instrumentation. |

Version declarations are `org.preferanslab`, `0.4.5`, versionCode `12`, minimum API 26, target API 35, and ABIs `arm64-v8a` and `x86_64`. The permanently signed 0.4.4 predecessor has versionCode 11 and SHA-256 `8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71`. The authenticated signer is `AC:5C:F8:EC:DF:5E:60:78:E1:C3:62:87:39:F2:26:8A:59:D4:47:29:82:35:E9:C4:10:20:0F:A3:2B:C0:DB:E0`.

**Download.** The ZIP contains `app-debug.apk`, the workflow's debuggable Android build variant signed with the established permanent certificate. It includes a source and checksum manifest. The same APK bytes passed in-place upgrade and all five UI group invocations. The APK SHA-256 is `ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca`. The ZIP SHA-256 is `ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0`. GitHub retains the APK artifact through 2027-03-13. [Signed APK ZIP](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875/artifacts/16678323715) · [Android evidence ZIP](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875/artifacts/16678752053) · [Package verification](evidence/ci/fifth/independent-byte-verification.json)

For independent APK verification, download the APK and Android evidence artifacts from the same run and compare their ZIP hashes against `evidence/ci/fifth/artifacts.json`. Extract each separately and use the Android SDK build tools with the retained comparison program.

    cd /path/to/signed-apk-directory
    sha256sum --check SHA256SUMS
    apksigner verify --print-certs app-debug.apk
    python3 /path/to/evidence/ci/verify-delivery.py /path/to/full-source-checkout \
      /path/to/signed-apk-directory /path/to/extracted-android-evidence \
      91523be027d004b8accd575ba91a1eac2cd285af

The Android evidence ZIP expires on 2026-12-20. The same comparison command accepts this report's `evidence/ci/fifth` directory as its extracted Android evidence argument. Check the retained files with `cd evidence && sha256sum --check SHA256SUMS`. The APK and predecessor fixtures need a verified local copy when reproducing after artifact expiration.

The cumulative authorization was USD 20. Six serial jobs, including the duplicate probe, consumed 6,586 runner seconds. The repository reported public visibility. The verified public standard Linux runner compute rate is USD 0. A private-repository reference rate of USD 0.006/min would bound the compute cost for six two-hour jobs to USD 4.32 before storage. The account-level billing API returned HTTP 403. Account storage and cache charges remain unconfirmed. The Actions jobs used the existing repository signing configuration and the workflow removed the temporary signing key before release instrumentation. [Billing evidence](evidence/ci/billing-doc.txt) · [Resource and authorization record](evidence/ci/resource-and-authorization.json)

The workflow is manually dispatched on the dedicated candidate branch. First check that the remote branch points to the exact candidate and inspect existing runs for that SHA. If no equivalent scope has started, an authorized operator can run the command below.

```bash
gh workflow run android-ui.yml --repo user4856vw/preferans-lab \
  --ref engineering/0.4.5-consolidated -f candidate=91523be027d004b8accd575ba91a1eac2cd285af
```

The hosted job produced provider and emulator measurements for the independent review. Gate execution on this source exited `1` for the unavailable independent release context. With the independently provisioned trust inputs, run the gate below.

```bash
python3 tools/release_guard.py accept --context /external/release-inputs.json \
  --workspace /external/acceptance-review
```

Physical Android, additional API levels, tablet, and arm64 runtime acceptance require separate representative executions. After independent acceptance, deploy a trusted caller and separate supervision only under activation authorization. To roll back a later activation, disable the caller and its authorization, preserve evidence and quarantine the handoff. If a distributed build needs rollback, pause distribution and use an independently accepted corrective build with a higher versionCode so existing data remains eligible for an in-place update. [Atomic acceptance and recovery](../ENGINEERING.md)
