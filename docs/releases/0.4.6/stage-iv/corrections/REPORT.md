# OTK-SIV-CORRECT-002 — local corrective verification

**SIV-R01 and SIV-R02 are corrected and locally verified.** The corrections are submitted for independent ОТК review. [Authorization](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7715171248) · [Findings](FINDINGS.json) · [Traceability](TRACEABILITY.json)

| Identity | Immutable value |
|---|---|
| Reviewed WP8–WP9 source | `b5c5f0d868362d9b5c24bc6963b5008e1666d8e1` |
| Starting evidence checkpoint | `ce97f2b6725518d16e3a8793ac4cbc0fb8d5e2f7` |
| Correction commit | `a83b185435899721f3797c74472fc6c9fde979a4` |
| Final tested source | `19ec48086380358c2f767179fc9e5f70780184ff` |
| Final tested tree | `b6f60e098f04b4ffcc1c1d22d534b4b6ae54e079` |

## Corrected behavior

SIV-R01 ranks policy disagreement by the signed expected-tricks difference between the two recommended cards over their shared actual sample. The label shows both cards and the denominator. The gap uses the existing actor and contract sign. The played-card regret is a separate category metric. The same 20 actor-local outcomes produced gaps of 0.20 and 0.60 under each active policy. A minimizing-role mirror yielded 0.60 and the lower ordinal won the rank tie. Equal mean values with distinct recommendations retained a disagreement at zero. The correction leaves the original strategy implementation and selection rules intact. [Numerical observations](raw/targeted/siv-r01-disagreement.json) · [Exact diff inventory](CHANGED-FILES.tsv)

SIV-R02 carries the subject seat of a deal-level observation separately from a decision actor. The catalogue and overview name the subject. Start-of-deal replay identifies the opening actor and opens the stored line at cursor zero. The failed misère fixture showed subject seat 2 and opening seat 3. The distribution fixture showed subject seat 3 and opening seat 1. In a separate genuine decision finding, the third move stayed at cursor two with its original actor, seat 3. Opening the replay left raw deal records and competitive and personal statistics unchanged in the host fixture. [Navigation observations](raw/targeted/siv-r02-navigation.json) · [Robolectric rendering](raw/targeted/siv-r02-deal-overview.png)

## Executed verification

| Scope | Result |
|---|---|
| Focused host verification | 12 passed. Both new correction tests ran, with the ten existing stage methods retained. |
| Temporary regression controls | 12 executed. Restoring played-card regret as disagreement rank produced the expected zero-versus-0.20 failure. Restoring the step-zero substitution prevented the expected start-of-deal action from appearing. The two defective variants were compiled in disposable test classes. The other ten tests passed. |
| Complete clean local suite | 213 passed. 23 controller faults, 57 native cases and 133 host cases, including 117 Robolectric methods. No observed failures, skips or undiscovered registered cases in the corrected run. |
| Retained probes | Pinned reviewer tests and controls, all five readiness controls, all ten corrected Stage III process-kill sequences and the batch process-kill sequence passed. Recorded exit denominators were 50 and 5 respectively. Recovery digest pairs matched. |
| Supplemental and parity | All 909 native oracle cases passed. Twelve historical outputs matched byte-for-byte, the independent paired oracle matched 12 legal replays and 36 exact move estimates, and the retained mutation and native phase probes passed. |
| Corpus and prior evidence | All 30 additional research checks passed and the 331 corpus IDs and 164 playable IDs are byte-preserved. The prior 970-file evidence seal verified, including the original WP8–WP9 test-fixture failures. |
| Local release controls | 54 pinned dependency checks before and after the run. The seven-stage local source rehearsal passed. All 44 Android instrumentation methods compiled and were discovered. |

The focused run completed in 18.76 s. The full clean run exited 0 in 192.21 s and the corpus run exited 0 in 78.91 s. The process records preserve exact commands, durable exit statuses and resource measurements. Supervisor duration for the dependent commands includes time waiting for their predecessors. [Raw test and process records](raw) · [Machine verification](verification.json) · [Inventory](INVENTORY.json)

Verification used the implementation-controlled Linux and offline host environment. Independent full-host reproduction, on-device rendering and provider behavior, signed in-place upgrade, and final release gates remain outstanding. WP10 and WP11 require separate authorization. [Reproduction](REPRODUCE.md) · [Evidence checksums](SHA256SUMS)
