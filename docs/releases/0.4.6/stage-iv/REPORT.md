# OTK-SIV-IMPLEMENT-001 — WP8–WP9 local verification

**Implemented and locally verified. Submitted for independent ОТК review.** WP8 provides bounded automatic experiments, exactly-once archival accounting and exact stored replay. WP9 provides category-specific triage, a bounded deeper pass and training-table access to the original decision. WP10 integration and WP11 remain outside this authorization. [Traceability](TRACEABILITY.json) · [Verification](verification.json) · [Method and thresholds](METHOD.md)

| Identity | Commit or tree |
|---|---|
| Authorized specification | `c4914adc129b7557c0fe7560dffd2a5c4e7ae522` |
| Starting evidence checkpoint | `11b07fae18e46b2cb345e220a2003007c09480fc` |
| Starting tree | `744de094f7292f8e50a9878d7e2dcd8fad90ebc4` |
| Tested source | `b5c5f0d868362d9b5c24bc6963b5008e1666d8e1` |
| Tested tree | `4e2c6ec74ef76682ea20153079ebc06e564354e5` |

The Stage III independent decision and its narrow evidence scope are recorded in the acceptance matrix. The implementation applied exactly the three reviewed qualification paths. The original qualification evidence and historical failure remain addressable at their immutable commits. [Stage III decision](../stage-iii/INDEPENDENT-ACCEPTANCE.md) · [Commit inventory](COMMITS.txt) · [Changed files](CHANGED-FILES.tsv)

## Results on the exact candidate

| Scope | Observation |
|---|---|
| Registered local suite | 211 passed. 23 controller fault checks, 57 native cases and 131 host checks. Host includes 115 Robolectric methods, eight JVM cases, seven legacy guard cases and one standalone test. No failures, skips or undiscovered registered cases. |
| WP8–WP9 additions | Ten new registered host methods. The GUI test navigated from Laboratory, edited fields, executed a batch, opened the catalogue and started the existing training table. |
| Batch scale | Actual 1- and 1,000-deal production-worker runs completed once per ordinal. The large fixture performed 3,000 forced actions without a fabricated sampling denominator. It used 1,762,551 archive bytes and 1.96 s of measured host wall time. |
| New batch recovery | Three real SIGKILL boundaries and two separate passing recovery JVMs. The two recovered result digests matched. The lab journal recovered one published deal, retained both interrupted attempts and counted the committed record once. |
| Reviewed Stage III work | Three pinned reviewer tests and all five runner controls met expectations. The five readiness controls and ten corrected five-stage crash sequences passed. Each corrected sequence retained all exits and both recovery digests. |
| Supplemental qualification | 909 native oracle checks, all eight mutation detectors and both discriminating-role and component-stop probes passed. Twelve historical benchmark outputs matched byte-for-byte. The existing independent paired oracle matched 12 legal replays and 36 exact move estimates. |
| Corpus | All 30 additional research executions passed. Exact sets and byte identities were preserved for all 331 registered cases and 164 playable entries. Beauty 006 and CALC 009 remain playable. CALC 001–008 remain source exercises. |
| Triage depth | 15 measured positions, 1,920 allocations reserved and 1,050 evaluated. One similar pattern was deduplicated and two recommendations changed. The cancellation control retained an explicitly stopped analysis. |
| Release guards | All 54 dependency hashes verified before and after the run. The seven-stage local source rehearsal passed. All 44 Android instrumentation methods compiled and were discovered. Actual device executions in this round total zero. |

The full clean-checkout run exited 0 in 176.41 s. The research run exited 0 in 69.09 s, the retained supplemental run in 97.98 s and the retained process probe run in 198.64 s. The exact commands, process identities, durations and outputs are in the sealed records. The regression host lane recorded a child high-water mark of 1,054,796 KiB including compilation. The Android-clock counters in the synthetic Robolectric scale fixture stayed at zero. Host timing in that fixture comes from the monotonic JVM clock and thread CPU measurement. [Process plans and exits](raw/process) · [Inventory](INVENTORY.json) · [Host test log](raw/local/migration-local/robolectric.log) · [Scale](raw/local/migration-local/wp8-scale.json) · [Triage](raw/local/migration-local/wp9-deep-positive.json)

The initial targeted run had two test-fixture failures. The typed field selector fixed the GUI interaction. The deeper-analysis test now uses the fixed four-card workload found by the recorded diagnostic and retains the changed-choice assertion. The corrected targeted run and the clean checkout both passed all ten methods. [Findings](FINDINGS.json) · [Initial run](raw/initial-targeted/run.log) · [Corrected run](raw/corrected-targeted/run.log)

## Limits and handoff

The evidenced run used Linux x86_64, Java 21, CMake 4.2.3, GCC 14.2 and the checksum-verified offline host SDK. The portrait and landscape captures are host renderings at font scale 1.6. The test runs without installed manifest resources, so the host may show a framework title bar. Device layout, actual document-provider export and real signed migration remain WP11 gates. The synthetic timing and thermal fixtures do not establish device performance. [Portrait](raw/local/migration-local/wp8-portrait-large.png) · [Landscape](raw/local/migration-local/wp9-catalogue-landscape-large.png)

The historical paired numerical protocol remains reproducible with the tested toolchain. The legacy automatic route stays available. A new automatic run uses a distinct policy configuration and indexed seed protocol. The new category thresholds and similar-pattern grouping are engineering proposals for reviewer disposition. Independent full-host reproduction infrastructure, REL/FI/B6/B7 final verification and signed upgrade remain explicit release gates. Source-only checkout and local rehearsal incurred no hosted build, signing or distribution operation. [Reproduction](REPRODUCE.md) · [Integrity manifest](SHA256SUMS)
