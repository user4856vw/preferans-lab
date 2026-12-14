# OTK-SIII-CRASH-002 — targeted crash-recovery investigation

**Passed in the implementation-controlled Cloud environment.** All five readiness controls met their expected outcomes. All ten fresh-fixture sequences completed, with 50 of 50 stage exits recorded. Each sequence recorded three intentional SIGKILL exits, two successful recovery JVMs and identical recovery-manifest bytes. The campaign retained every attempt and ran without retries. The acceptance decision remains with ОТК. [Machine-readable results](RESULTS.json) · [Raw campaign](crash-campaign/campaign.json)

| Input | Immutable identity |
|---|---|
| Product candidate | `47a2f85577385644b346af9e8d2efd05e677cea5` |
| Candidate tree | `fe98544c6ca84758236faa4e66d3eb7ee78d041e` |
| OTK reviewer probe commit | `2528df290ead35b5e9b4ce117e8e2174a935dbdf` |
| OTK reviewer Java blob | `0b17d6c1a464ff99d4c94fd4a459e5ca9962fd97` |
| Original PROBE-001 evidence and patch parent | `fe2d00df4330db4fb7920ad0fc0dff6dd7c408c8` |
| Qualification-only patch | `341ae4cda686168db98a7521ad6ef942c42cfd23` |
| Qualification patch tree | `54f7a2979a59178bab8ffb344122b962954a5478` |

## Original failure and diagnosis

The original PROBE-001 driver recorded the first two expected writer exits. It failed at the `manifest-temporary` readiness assertion before recording the third writer's exit. Neither recovery JVM ran. A subsequent fixture snapshot showed a complete marker and a three-byte staged manifest. The historical readiness observation remains undetermined. [Original failure report](https://github.com/user4856vw/preferans-lab/blob/fe2d00df4330db4fb7920ad0fc0dff6dd7c408c8/review-evidence/stage-iii/OTK-SIII-PROBE-001/REPORT.md) · [ОТК authorization](request.json)

The controlled writer created an empty marker, confirmed creation and blocked until the parent released it. The original existence/read assertion failed while the child remained live. After release the same child wrote the exact expected marker and exited 0. This reproduces a race permitted by the original protocol. It establishes a possible explanation for the historical failure. [Recorded before and after observations](readiness-controls/original-existence-read-race/observation.json)

The separate patch writes readiness bytes into a temporary file next to the destination and atomically renames it. A filesystem that reports atomic move unsupported raises a diagnostic error. The parent polls exact raw bytes and child liveness using a monotonic deadline. It records marker samples, timing, decision, shutdown and actual exit status. The writer readiness, process exit and cleanup bounds remained 20, 20 and 5 seconds respectively. All product and reviewer-probe files stayed unchanged. [Patch scope](qualification-paths.log) · [Patch](https://github.com/user4856vw/preferans-lab/commit/341ae4cda686168db98a7521ad6ef942c42cfd23)

## Executed controls and campaign

| Deterministic control | Observed outcome | Child exit |
|---|---|---:|
| Partial marker | Timed out with the partial bytes recorded | −9 cleanup |
| Wrong marker | Timed out with the mismatched bytes recorded | −9 cleanup |
| Premature exit | Rejected before the readiness deadline and retained the child exit | 7 |
| No marker | Timed out with marker absence recorded | −9 cleanup |
| Delayed writer against the original assertion | Assertion failed on an empty marker with the child live. The child completed after release. | 0 |

All attempts followed `committed-before-header → record-temporary → manifest-temporary → recover → recover`. The test observed one committed deal contributing exactly three comparisons, no published second deal, an interrupted state and an unmodified committed record. Both recoveries completed in fresh JVMs. The transcript checker recomputed SHA-256 from the saved recovery JSON files and checked exact fixture, stage and exit inventories. It confirmed ten matching pairs and ten distinct journal identities. The campaign found no production persistence defect in these specific conditions. [Control observations](readiness-controls/results.json) · [Per-attempt records](crash-campaign/attempts) · [Transcript check](transcript-verification.json)

## Provenance and scope

The pinned source was built in a detached clean checkout. The qualification fixture was compiled separately, then executed against those candidate classes and JNI library with the existing offline host harness. All 54 committed dependency hashes matched before and after execution. Each process plan records its exact argv, working directory, environment identity and durable exit. Child records include the log paths, Java command, PID and timestamps. The host archive's embedded `sourceRevision` is `local-unidentified` in this build. The Git identity, isolated build and process records bind the execution to the stated source. [Environment](environment.json) · [Process plans and logs](process) · [Reproduction](REPRODUCE.md)

The results cover the three exercised persistence boundaries in the Cloud host environment. Android device execution, signed upgrade and independent Stage III acceptance remain outstanding. Stage IV remains unauthorized. No hosted job, signing or deployment was dispatched for this work. [Evidence seal](SHA256SUMS)
