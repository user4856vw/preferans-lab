# OTK-SIII-PROBE-001 execution report

**Executed with a failure in the crash-recovery driver.** The Stage III qualification and acceptance decision remains with ОТК.

## Provenance

The candidate ran in a fresh detached checkout in the implementation-controlled Cloud environment. ОТК supplied the immutable probe commit. This run records implementation-environment execution. The candidate and reviewer probe passed their Git identity checks and stayed byte-for-byte unchanged. All 54 cache entries matched the committed dependency manifest before and after the run. [Request and pinned identities](request.json) · [Results and toolchain](RESULTS.json)

| Input | Identity |
|---|---|
| Candidate commit | `47a2f85577385644b346af9e8d2efd05e677cea5` |
| Candidate tree | `fe98544c6ca84758236faa4e66d3eb7ee78d041e` |
| Original qualification evidence | `11b07fae18e46b2cb345e220a2003007c09480fc` |
| Reviewer probe commit | `2528df290ead35b5e9b4ce117e8e2174a935dbdf` |
| Reviewer probe blob | `0b17d6c1a464ff99d4c94fd4a459e5ca9962fd97` |
| Reviewer probe file SHA-256 | `90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66` |

The candidate used its existing CMake, JNI and Java host harness. The reviewer probe compiled from its exact blob into a separate classes directory. Each invocation used a fresh JVM with the reviewer classes ahead of the normal classpath and the candidate's native graphics, JNI and offline flags.

## Reviewer probe

| Invocation | Actual exit | Result |
|---|---:|---|
| Main | 0 | All three requested tests passed. |
| Pass | 0 | `Pass#normal` passed. |
| Abort | 1 | `Abort#aborted` reported as aborted. |
| Skip | 1 | `Skip#ignored` reported as skipped. |
| Mixed | 1 | `Mixed#normal` passed and `Mixed#aborted` reported as aborted. |
| Pass twice in one invocation | 2 | Duplicate discovery rejected before test execution. |

All six invocations met the requested expectations. [Probe records and logs](reviewer-probe/results.json)

## Candidate host checks

The full host suite exited 0 with 121 checks passed, including 105 Robolectric, eight JVM, seven release guard and one standalone check. Its independent paired oracle matched 12 legal replays and 36 exact move estimates. Android compilation discovered 44 instrumentation methods. Actual Android execution remains in WP11. [Host test inventory](full-host/test-inventory.json) · [Host suite process](process/full-host/status.json)

The pinned Java mutation driver exited 0. The unmodified control exited 0. Each of the three mutated runs exited 1 with the expected detector firing, covering independent-seat variance, duplicate recovered records, and partial-record publication. The existing discovery controls in the same driver also matched their expected outcomes. [Mutation summary](java-mutations/summary.json) · [Mutation run](process/java-mutations/stdout.log)

## Crash-recovery failure

The unmodified process-kill driver exited 1 at `check-crash-recovery.py:47` with `AssertionError: manifest-temporary`. The two preceding writer stages, `committed-before-header` and `record-temporary`, recorded the expected `-9` exits. The third JVM discovered and started its test. The driver's assertion occurred before it recorded the third child exit status. Neither recovery JVM ran. [Driver stderr](process/crash-recovery/stderr.log) · [Recorded writer exits](crash-recovery/crash-observations.json)

The retained fixture contained the `manifest-temporary` marker and a three-byte staged manifest after the failure. That snapshot records the state after the driver exited. The exact condition observed at the readiness assertion remains undetermined. The original driver, probes and candidate were preserved, and the crash workflow ran once. [Post-failure fixture inventory](crash-recovery/fixture-state-after-failure.json)

## Evidence

The process plans and per-case JSON records preserve the commands, exit statuses and raw streams. The SHA-256 index covers the published evidence. [Process records](process) · [Evidence checksums](SHA256SUMS)
