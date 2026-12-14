# WP10 local verification and independent review handoff

WP10 is implemented and locally verified on `engineering/0.4.6-implementation`. The tested source is `03f2d3c70e1a0f25a5eee8419a7ea16ab06a750a`, tree `9ae9a291f76a1b07cc68bb9006d6b0d31a330a01`. The starting evidence head is `7383607ef34966f0ca443397994eb20c5511c460`, tree `bff594deaef68a2810bee8e59ea776fd2e78f7a3`. ОТК accepted WP8 and WP9 for advancement within its reviewed local scope. WP10 awaits its independent decision. [Scoped acceptance](INDEPENDENT-WP8-WP9.md) · [Changed files](CHANGED-FILES.tsv) · [Source commits](COMMITS.txt)

| Scope | Implementation and local evidence |
| --- | --- |
| WP10-A | Shared table palette and wrap-content controls across Home, training setup, statistics and both experiment forms. Russian remains the default. English is selectable under Language and terminology, and custom labels remain available. Host interaction exercises routing, settings, scrolling, 48 dp targets, font scales 1.6 and 2.0, portrait, landscape and tablet layouts. Batch and paired detail paths retain the shared training table and distinguish a deal subject, an acting seat, the original line and hindsight. |
| WP10-B | A read-only statistics projection joins identified committed settlements once and keeps training metrics and research runs separate. Unclassified legacy rows, unavailable aggregates and incomplete archive data are explicit. Tests exercise an interrupted index write, a rejected atomic index batch, legacy byte equality, repeated import and paired playback without replacing the training draft. |
| WP10-C | Versioned JSON, CSV and readable reports reuse a common serializer and the existing document staging and verification protocol. Tested UTF-8 includes Cyrillic, commas, quotes and line breaks. Partial batch reports carry the observed status, actual completed evaluations and resource counters. An interrupted attempt with unmeasured work has a null denominator. Partial diagnostic exports omit cards, decisions and seeds. |
| WP10-D | Automatic run v2 binds source and runtime engine compatibility independently of the source revision label. The descriptor covers deal generation, evaluation and sampling, policy revisions, public observations and replay rules. Compatible continuation recovers the next index deterministically. Incompatible and unidentified journals retain read-only inspection, replay and export, with a separate new-run action. Earlier accepted session and archive formats remain readable in their existing stores. |
| WP10-E | All 218 registered checks from the accepted checkpoint remain. The five original ОТК archive methods are now registered alongside 13 WP10 methods. The exact reviewer blob and earlier failed runs are preserved, and all four preceding evidence seals were rechecked locally. |

[Data and counting contract](DATA-CONTRACT.md) · [Traceability](TRACEABILITY.json) · [Findings and initial faults](FINDINGS.json) · [Reproduction](REPRODUCE.md)

## Actual executions

The clean-checkout run passed **236 registered local checks** with zero failures, skips and undiscovered cases. This includes 23 controller/fault checks, 57 native checks and 156 host checks. The host scope includes 140 Robolectric cases, eight JVM cases, seven legacy guard cases and one standalone case. The separate 32-case targeted execution passed on the preceding tested checkpoint and is preserved alongside its earlier failed attempts. The unchanged legacy baseline reproduced one intended failure for unidentified continuation.

All 54 pinned dependency checks passed before and after the run. The seven source rehearsal stages passed and their records revalidated. Thirty supplemental research checks passed across 59 recorded configuration, build and test steps. All 331 registered corpus identities and 164 playable entries match the accepted sets and corpus file bytes. Beauty 006 and CALC 009 remain playable. CALC 001–008 retain source-exercise status.

The independent algorithmic oracles matched 909 native cases, 12 paired replays and 36 exact move estimates. Twelve historical output comparisons matched byte for byte. All eight retained mutation detectors rejected their defective cases. The batch interruption campaign recorded five process exits and the Stage III campaign recorded 50 exits across ten sequences. The raw traces retain the injected kill statuses and repeat-recovery digests.

The host compiled and discovered all 44 existing Android methods. Device executions numbered zero. The host document-tree fault fixture exercises the actual staging and verified publication code against deterministic provider responses. Genuine Android provider behavior, lifecycle coverage and upgrade remain WP11 gates. The host layouts use the harness's synthetic activity environment.

[Verification inventory and commands](verification.json) · [Exact case inventory](INVENTORY.json) · [Host tests](raw/local/migration-local/robolectric.log) · [Android discovery](raw/local/migration-local/discovery.txt)

## Resources and limits

The recorded local scope finished in 191.2 seconds. Recorded native verification took 60.9 seconds. The host scope took 119.2 seconds with 117.9 user CPU seconds, 7.9 system CPU seconds and a child high-water mark of 1,036,696 KiB. Local research took 72.0 seconds. The final environment and child records contain actual command lines, PIDs, resource counters and exits.

The 1,000-deal forced-move stress fixture published 3,000 recorded moves in 1.95 seconds on this host and stored 1,762,978 bytes. Three archive verification passes over separately generated 1,000-deal fixtures had a median of 206.1 ms for verified record reads and 279.7 ms for journal recovery. Each pass evaluated zero sampled worlds, so these measurements characterize archive overhead on the host. Full-deal Android throughput is outstanding. Research work uses a single worker, bounded publication quotas and cooperative solver cancellation and deadlines. Archive recovery validates the saved inventory on a background executor.

Sampling and statistical assumptions remain those of the approved paired and batch protocols. Paired uncertainty uses deal clusters and completed deals. Selective incompletion can bias a comparison. Trick utility, double-dummy evaluation and uniform feasible worlds retain their documented scope. The configurable triage thresholds remain uncalibrated. A content digest identifies archived bytes and the documented engine closure. Binary identity, signing identity and real upgrade behavior require WP11 proof.

[Scale fixture](raw/local/migration-local/wp8-scale.json) · [Archive measurement](raw/process/recovery-performance/stdout.log) · [Environment](ENVIRONMENT.txt)

## Release gates

Independent WP10 review, independent full-host reproduction, REL/FI/B6/B7, genuine Android provider and device testing, the signed in-place upgrade and WP11 authorization remain outstanding. Application identity, signing configuration, version metadata, API floor and supported ABIs remain at the authorized starting configuration. Execution used the local offline cache. Hosted actions, release operations and additional expenditure were zero in the implementation workspace. The branch publication audit is returned in the issue mailbox.

[Acceptance matrix](../../acceptance.json) · [Engineering mailbox](https://github.com/user4856vw/preferans-lab/issues/4)
