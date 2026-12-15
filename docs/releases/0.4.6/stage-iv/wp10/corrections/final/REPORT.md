# OTK-WP10-CORRECT-002 — local verification handoff

The two corrections are implemented and locally verified. Independent WP10 acceptance is pending. Scope follows the authorization in [issue #4](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7725781890).

| Identity | Commit | Tree |
| --- | --- | --- |
| Original tested WP10 source | `03f2d3c70e1a0f25a5eee8419a7ea16ab06a750a` | `9ae9a291f76a1b07cc68bb9006d6b0d31a330a01` |
| Original WP10 evidence | `f1566bbfa873af4f542c5f8dd99e391b16649cb3` | `85c2e53b7ab8fcc5dcd184341fc7022cec27f6cf` |
| Sealed corrective baseline | `58c026adc6bb70dee14e0798121ec250bf5cbf24` | `c93d6d9e2ccbfd0ed8c34c35185cdc8af57307e2` |
| Clean-checkout corrective source | `44ffadc1e81047adb1861de376a842869851b926` | `b0e555cc92feec4912de29b6a10f554ce96be93c` |

This report and the updated matrix are in the evidence commit whose immediate parent is the tested corrective source. [Commit inventory](COMMITS.txt) · [Changed source files](CHANGED-FILES.tsv) · [Execution inventory](verification.json) · [Checksums](SHA256SUMS)

## Corrected findings

| Finding | Original observation | Corrective result |
| --- | --- | --- |
| WP10-R01 | Confirming close or reset discarded the only stored copy of an unclassified settled row. The identified count stayed at one. | The same preference write commits a versioned retired record with active removal or replacement. For both operations, persisted counts changed from active/retired/identified `1/0/1` to `0/1/1`. The unclassified row retained its values and ordinal. Two separately retired pools with identical legacy row content retained distinct transition identities. |
| WP10-R02 | A new conflicting duplicate returned success. The index grew from one to three entries, kept the last category and wrote the unrelated row. | The complete batch now validates against both persisted and staged rows before opening an editor. The original conflict returns false and keeps the index at one entry. Both orders reject the whole batch. Identical duplicates and a valid unrelated row commit once. |

The five original probes and the exact launcher were sealed before source changes. The original run had three intended failures and two passing controls. The original probe on the correction passed all three R02 cases unchanged. Its two R01 assertions still expect the retired row in the active-only count. The new R01 tests assert conservation across both counts, stable identified totals and exactly-once retirement. The original valid restoration control passes on both revisions. The conflicting-batch defect is demonstrated at the indexer. Canonical restore validates and rejects duplicate stable identities before indexing. [Original baseline](../baseline/verification.json) · [Unchanged probe rerun](raw/process/original-on-corrected/stdout.log) · [Persisted rows](raw/controls/retirement-file-comparison.json) · [Opposite conflict orders](raw/local/migration-local/wp10-correct-R02-orders.json)

Close and reset tests execute the real host dialog callbacks and reopen the resulting state. They verify that training and archive preference files are byte-identical across retirement. A filesystem obstruction alters the Android preference process cache while preventing a confirmed write. The old active bytes, cache and usable screen remain available and a retry retires exactly once. A separate control makes a successful write report failure and checks compensating rollback in cache and on disk. A contradictory identified index blocks retirement. Malformed retired data is retained and flagged. Convention-separated records and the missing-active-after-reopen case each have a permanent regression. [Persistence method](METHOD.md) · [Traceability](TRACEABILITY.json) · [Close write failure](raw/local/migration-local/wp10-correct-R01-close-fault.json) · [Reset write failure](raw/local/migration-local/wp10-correct-R01-reset-fault.json) · [Lost acknowledgement](raw/local/migration-local/wp10-correct-R01-unconfirmed.json)

The close and reset interruption checks each ran one writer killed after the identified-index commit, one writer killed after the convention commit, and two fresh recoveries of the committed files. The readiness markers preceded every intentional SIGKILL. Each operation recorded exits `[-9, -9, 0, 0]` across four distinct JVMs. The index file hash matched across the two writer boundaries. The two recovery outputs matched byte for byte within each operation. The independent XML reader derives the actual counters from disposable host preferences. The two callback diagnostic files print the numeric arrays as Java object identities. The count evidence comes from the executed assertions, recovered records and XML reader. [Process and digest records](raw/retirement-crash/results.json) · [XML comparison](raw/controls/retirement-file-comparison.json)

## Executed on the tested source

| Scope | Results | Wall time |
| --- | --- | --- |
| Targeted host JVM | 16 passed, including all 10 new registered cases | 14.850 s |
| Complete clean local run | 246 passed, 0 failed, 0 skipped, 0 undiscovered. All 236 previous cases and five pinned ОТК archive methods retained. | 224.425 s |
| Native scope | 57 passed | 75.806 s within the clean run |
| Migration and host scope | 166 host cases passed, including 150 Robolectric, 8 JVM, 7 legacy guards and one standalone. Android instrumentation compiled and discovered 44 methods. | 128.870 s within the clean run |
| Controller and dependency scopes | 23 controller and fault cases passed. All 54 dependency hashes matched before and after. The local source rehearsal completed seven stages. | Per-scope records |
| Supplemental research | 30 passed across 59 configure, build and test steps. 331 corpus identities and 164 playable entries agree byte for byte with the prior inventory. CALC-001–008 remain source-only exercises. | 95.108 s |
| Historical parity and oracle controls | 12 historical outputs byte-identical against accepted Stage II. The native oracle passed 909 cases. The Python paired oracle matched 12 replays and 36 exact move estimates. All eight retained mutation detectors fired. | 322.695 s supervised, including wait for the local prerequisite |
| Retained interruption and reviewer controls | Ten Stage III runs retained 50 checked exits. The batch interruption retained five checked exits. Six Stage III reviewer and five readiness controls met their expected outcomes. | 512.507 s supervised, including waits for prerequisites |
| Native role and interruption controls | The signed utility table matched all 6,534 inputs. Six workload combinations and six component stop observations were preserved. | 334.852 s supervised, including waits for prerequisites |
| Corrective retirement interruption | Four intentional SIGKILLs and four successful fresh-process recoveries across close and reset | 51.737 s |

The clean host scope used 116.055 CPU seconds in user mode and 8.099 CPU seconds in system mode with a 1,054,320 KiB child high-water mark. Native used 66.365 and 6.277 CPU seconds with a 367,324 KiB high-water mark. The local rehearsal used 3.885 seconds wall time and reached 144,092 KiB. In the recorded host fixture, close took 28.215 ms and reset 35.756 ms. Each produced a 447-byte retired record. These are individual host observations with one legacy row. [Environment](ENVIRONMENT.txt) · [Process plans, exits and measurements](verification.json) · [Reproduction](REPRODUCE.md)

## Initial attempts and limits

The raw record includes the first compilation failure, a combined JVM run with the existing JNI classloader conflict and queued callback issue, and the next run's two reset failures. The auction model legitimately omits `done` before play. The correction validates phase and reads the optional flag accordingly. The first retirement interruption attempt timed out waiting for cold JVM readiness while other builds ran. The driver cleaned up those children and recorded zero intentional injections for that attempt. The later run constrained the JVM to one active processor and observed all four intended boundaries. [Initial compilation](raw/controls/preflight-compile.log) · [Combined JVM](raw/process/target-initial/stdout.log) · [Reset failure](raw/process/target-second/stdout.log) · [Initial interruption logs](raw/retirement-first/) · [Completed interruption logs](raw/retirement-crash/)

The host result covers the actual callbacks and the exercised preference commit boundaries on disposable data. Android device execution, provider behavior and the signed in-place upgrade remain WP11 gates. The write-failure tests establish the observed Android framework behavior on the host. A permanently inaccessible filesystem can prevent confirmation of rollback. Preference validation and checksums detect damage and mismatched evidence. They do not authenticate an external producer or establish power-loss safety. Source rehearsal stages ran locally with their nonpublishing fixtures. Prior evidence seals were rechecked at six immutable commits. Hosted CI, APK assembly, signing, release and expenditure were outside the corrective run. [Prior seals](raw/controls/prior-seals.log) · [Acceptance matrix](../../../../acceptance.json)
