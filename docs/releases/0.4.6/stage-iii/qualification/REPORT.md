# Preferans Lab 0.4.6 Stage III qualification

The candidate addresses WP5–WP7 on `engineering/0.4.6-implementation`. The start, tested source and evidence identities are recorded in [verification.json](verification.json). Stage I and Stage II independent decisions, the original Stage III evidence and the literature provenance remain in the branch history. Independent Stage III acceptance and Stage IV authorization remain pending.

The clean-checkout run passed 213 registered regressions, retaining all 196 starting IDs and adding 17. It recorded zero failures, skipped tests or undiscovered registered methods. The qualification also passed 909 oracle assertions, 30 supplemental research and inventory checks, 12 byte-identical historical benchmark cases and all eight deliberate mutation detections. All 54 pinned dependencies verified and the seven-stage local rehearsal completed. The corpus reconciliation verified all 331 registered cases and 164 playable entries. [Verification inventory](verification.json) · [Corpus reconciliation](raw/inventory.json)

## Qualifications

| ID | Verification and disposition |
|---|---|
| SIII-01 | Verified the actor-local observation, sampled worlds and decision estimates over paired concealed allocations. Introduced a separate analysis root for new research runs and retained explicit historical protocols. Seed use, caches, JNI, worker ordering and hindsight paths are documented. [Information boundary](INFORMATION-BOUNDARY.md) |
| SIII-02 | Exhaustive Python partitions agree with allocated ranks on tractable fixtures. Independent combinatorial identities cover large support. Impossible pre-trick capacity now fails before a forced estimate can report support. [Oracle results](raw/supplemental/native-oracles.json) |
| SIII-03 | Checked rank subset and marginal frequencies, bounded generation, actual denominator, forced moves and the unsigned boundary. The statistical design and limits are fixed in the report. [Statistical verification](STATISTICS.md) |
| SIII-04 | Reconstructed signed utility and deal-cluster estimates independently. Added Student intervals and tracked start, completion, failure, censoring and not-started counts. The GUI and CSV disclose incomplete results. [Aggregation](raw/supplemental/aggregation.log) |
| SIII-05 | Added cooperative polling during preparation, allocation counting, rank and move evaluation, mutex wait and exact recursion. Checked cache recovery after interruption. Measured full-workload latency and component boundaries. [Performance](PERFORMANCE.md) |
| SIII-06 | Validated complete six-arm records before publication, bound each durable record to its run and reconciled exactly once from raw records. Exercised deliberate file failure and actual process interruption in disposable host installations. [Recovery fault evidence](raw/crash/crash-observations.json) |
| SIII-07 | Preserved the complete accepted corpus and historical regression IDs. Repeated the historical benchmark interface and supplemental literature research on the integrated candidate. [Corpus and test reconciliation](raw/inventory.json) |
| SIII-08 | Verified ancestry, exact source and tree, pinned dependency hashes, discovered and completed test identities, local evidence verification and split-JVM execution in both lane orders. Kept all failed-run evidence. [Execution inventory](verification.json) |
| SIII-09 | Distinguished voting from expected tricks, verified optimality ties and the role-dependent trick objective, and checked where these differ from contract-success and zero-trick probabilities. [Objective probes](raw/supplemental/native-oracles.json) |
| SIII-10 | Exercised actual host controls and a paired run across the graphical Lab and Table routes, including A/A, exports, replay and presentation at large font scale. Imports indicate externally supplied estimates. [Large-font host render](raw/full/migration-local/qualification-large-font.png) |
| SIII-11 | Measured completed worlds, solver work, cache use, storage size, wall and CPU time and peak memory across bounded workloads. Retained every slow or timed-out workload. [Performance measurements](raw/supplemental/performance/measurements.json) |
| SIII-12 | Verified critical detectors against eight separate defective copies with passing controls. The original denominator group-routing miss and its correction are retained. [Mutation evidence](MUTATION-TESTS.md) |

## Persistence and interruption

| Injected condition | Observed mechanism |
|---|---|
| Invalid serialization or incomplete A/B arms | Rejected before the durable record appears. Host fixtures use plausible totals with missing arms. |
| Quota or filesystem failure | Tested a configured-capacity refusal and a real permission failure on the run directory. Tested failure to open a staging file whose path was deliberately occupied by a directory. The old manifest and committed records remained readable. |
| Worker termination after deal publication | Sent SIGKILL to a JVM after the production archive append returned and before the summary checkpoint. A fresh JVM recovered the committed deal once. |
| Interruption inside record or manifest staging | Killed separate host JVMs after the Android `AtomicFile` staging stream wrote and synchronized a truncated prefix. Recovered from the production archive in two fresh JVMs with identical summary digests. |
| Missing manifest, orphan record, missing raw predecessor | Recovered the orphan capsule's run and configuration. Rejected a finalized manifest missing a raw deal. Preserved other records. A legacy raw record with no surviving header lacks configuration provenance. |
| Truncated record, inconsistent configuration, unknown schema | Rejected and preserved raw bytes. Restoring the original fixture allowed recovery. |
| Repeated and concurrent operations | Two concurrent appends to one identity yielded one commit. Repeated recovery preserved bytes and totals. Import is keyed by digest and does not change competitive or training state. |
| Export and import | Host tests exercise the production storage path and its collision, interrupted write and ambiguous rename recovery, plus the paired GUI's CSV/JSON contents and replay imports. The Android document provider remains a WP11 gate. |

Archive digests detect unintended file differences and bind each new deal to its run. A digest can be recomputed by an external producer. Independent replay validates legal paths, terminal tricks, arm alignment and internally consistent estimates. Authenticity and recomputation of arbitrary imported numerical estimates require separate evidence.

## Qualified environment and boundaries

The registered native, release fault and host regression inventories are linked in [verification.json](verification.json). Compiler and runtime versions, command lines, exit codes, test IDs, local budget records and bitwise history checks are included. The seven-stage rehearsal is the local release-harness fixture. Host compilation and reflection discovery covered the existing Android instrumentation on the same candidate. Actual Android, physical-device behavior and signed in-place upgrade remain WP11 gates.

Cancellation is cooperative. Native polling covers the named research components and cold/warm exact search, while an atomic storage publication finishes or leaves replayable state. This run measures full native workloads and controlled component stops. Android provider latency, firmware power-loss durability and timings for all storage and summary interleavings remain outstanding. The host filesystem tests use app quota refusal and actual permission and file errors. Kernel ENOSPC remains unexercised locally. The independent reviewer must disposition those limits and the statistical limits before any advancement.

The GitHub workflow audit covers the commits submitted on this branch and separates observed run records from billing. The assignment used local verification and Git repository operations. Hosted runs, signing, release publication and deployment were outside the authorized scope. [Workflow audit](raw/workflow-audit.json)

[Findings](FINDINGS.json) · [Traceability](TRACEABILITY.json) · [Reproduction](REPRODUCE.md) · [Evidence seals](SHA256SUMS)
