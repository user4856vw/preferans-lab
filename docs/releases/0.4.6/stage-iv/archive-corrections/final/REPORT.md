# OTK-SIV-ARCHIVE-003 — archive corrective verification

**SIV-R03 through SIV-R05 are locally corrected and submitted for independent review.** The immutable reviewer probe reproduced five failures before correction and passed all five afterward, including a separate execution against the final clean build. [Baseline evidence](../baseline/REPORT.md) · [Findings](FINDINGS.json) · [Traceability](TRACEABILITY.json)

| Identity | Immutable value |
|---|---|
| Unchanged candidate and tree | `19ec48086380358c2f767179fc9e5f70780184ff` · `b6f60e098f04b4ffcc1c1d22d534b4b6ae54e079` |
| Probe commit and blob | `f70f3951549dcda4b9b2a3c13cb88ae0be29c6e5` · `a10b38a5f254f87fa4d5800f8ed8ee9127819b63` |
| Published baseline evidence | `6a6a4e99d1f8b43bfd63b6d3a99ae1aed10b77ce` |
| Corrected source and tree | `5ca6c4ee8cb6de816b492dcdc6607288f1646dd0` · `a28b347dcaa322d89447bea34ff1a68c874179c6` |

## Corrected behavior

- **SIV-R03.** Publication, reading, and recovery check the legal saved prefix and cumulative trick count. The controls passed a valid incomplete replay, rejected a held but illegal action, and rejected contradictory outcomes with valid file checksums. Rejection left the durable records intact. [Semantic control](raw/targeted/siv-r03-partial.json)
- **SIV-R04.** Recovery inventories canonical deal ordinals and partial attempt numbers. The controls verified legacy committed backups, including when a staged base exists, and retained uncommitted `.new` bytes. Orphan published backups and noncanonical names were rejected without deletion. [Inventory control](raw/targeted/siv-r04-inventory.json)
- **SIV-R05.** Validation checks wall and CPU counters in attempt order. Valid overhead above the last journal entry passed, and each independent rollback failed. The interrupted fixture reconciled a 20,000 ms reservation once across repeated recovery and kept an unknown actual work denominator. [Resource floor](raw/targeted/siv-r05-overhead.json) · [Interrupted reservation](raw/targeted/siv-r05-interruption.json)

## Executed verification

| Scope | Observation |
|---|---|
| Exact immutable probe | The unchanged source compiled with exit 0. The probe ran five methods and exited 1 on the intended assertions. Against the corrected candidate the unchanged probe compiled with exit 0 and all five passed. |
| Targeted host controls | All 17 passed. The five new archive methods cover legal-prefix rejection, committed reads, canonical inventories, counter floors and idempotent interruption. |
| Complete clean local suite | 218 passed, covering 23 controller faults, 57 native cases and 138 host checks, including 122 Robolectric methods. No observed failures, skips or undiscovered registered cases in the corrected run. |
| Retained recovery | The pinned Stage III reviewer and readiness controls passed. All ten corrected Stage III sequences and the batch crash sequence passed. Every planned child exit was recorded, and recovered digest pairs matched. |
| Numerical and historical parity | 909 native oracle checks and all eight retained mutation detectors passed. All 12 historical outputs matched byte-for-byte, and the paired oracle matched 12 legal replays and 36 exact move estimates. |
| Corpus and seals | All 30 additional research executions passed. Exact sets and byte identities were preserved for 331 cases and 164 playable entries. The earlier WP8–WP9, R01–R02 and unchanged-candidate seals all verified. |
| Release preparation | All 54 dependencies checked before and after the run. The seven-stage local source rehearsal passed. All 44 Android methods compiled and were discovered. |

The initial corrective compilation exposed a Java 8 source-target incompatibility. An explicit `Matcher` type fixed it, and the original compiler output is retained. The final clean suite completed in 155.99 s and its host scope recorded a child high-water mark of 977,344 KiB including compilation. The 1,000-deal fixture produced 1,762,551 archive bytes in 1.88 s of measured host worker time. The fixture consists of forced one-card moves. The local verification launcher ran the same recorded scopes with host before rehearsal for available disk headroom. [Raw compilation failure](raw/process/targeted-initial/stderr.log) · [Resource fixture](raw/local/migration-local/wp8-scale.json) · [Verification and commands](verification.json)

Execution took place in the implementation-controlled Cloud environment. The workspace used the existing offline cache and dispatched no hosted job, signing or release operation. The original reviewer execution and earlier evidence remain available at their immutable references. [Inventory](INVENTORY.json) · [Environment](ENVIRONMENT.txt) · [Reproduction](REPRODUCE.md) · [Evidence seal](SHA256SUMS)

Independent WP8–WP9 acceptance remains open. Actual Android, signed migration and final release gates remain pending. The archive compatibility proposal and accepted scope of the initial triage thresholds are recorded separately for later authorized review. [Compatibility and resource bounds](METHOD.md)
