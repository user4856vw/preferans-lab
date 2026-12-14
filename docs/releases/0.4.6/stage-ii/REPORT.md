# Stage II handoff for independent review

Stage II source and local evidence are submitted for independent review. The tracking matrix records the Stage I local acceptance, keeps WP11 gates pending, and leaves Stage III unauthorized. WP2 and WP3 have local test evidence. WP4 keeps an explicit corpus blocker and the legacy interfaces available.

| Identity | Commit | Tree |
|---|---|---|
| Accepted Stage I evidence checkpoint | `5213a988421a403b54bb720a5f543eaf5e814b81` | `478b45165d65b83de6bcb527e78c9d29a247538c` |
| Formal Stage I acceptance | `4c5dc9effb700e1e1ab193987ca6a1575ddca0fe` | `6d204e2dc5ac0b9931d17f34c0274064e68011b0` |
| Stage II tested source | `47813f19c5bdaaa19fabed2fd66b1e1adb77694c` | `046053eedc1d156d6b43dbe61ce77016edced616` |

The source sequence records Stage I acceptance in `c5b1f409c3f197befcb682e9b286a5efbf7ac188`, the training table and editor in `571d286f6183cd9dbc6ba259e88150d26b037b83`, corpus reconciliation in `9efe9f256e03ba88ae54ceedd4b646fdc5de2408`, verification registration in `72cb50250410b638699cb7a0975dd08277bc0a7f`, and the final draft/collection corrections in the tested source. The direct child of the tested source is this evidence commit.

## Training and editor

Учебный стол opens random positions, edited hands, archive positions, literary fixtures and experiment examples in the shared graphical table. It supports a full auction with the existing engine or a direct card-play position. The editor checks the complete card partition, hand and table capacities, next actor, trick totals, declared voids, roles and supplied recorded history. Full supported contracts can show an isolated settlement for the entered whist obligations. Reduced random positions record a public out-of-play card set. A supplied intermediate position without recorded history retains the entered past totals and constraints as assertions.

Replay restores the immutable root, recorded moves and separately saved alternatives. The private training draft resumes paused. A named collection and portable document preserve provenance and selection. Closed sessions keep their draw private. After explicit reveal, closed-model analysis remains available, and rewind or perspective changes are marked as hindsight. The established competitive checkpoint, financial records and completed archive remain isolated. [Functional parity matrix](PARITY.md)

The closed analysis receives the actor's hand, table, remaining counts and legitimate public constraints. It retains the inherited sample policy with the independent analysis seed. Open analysis reports exact per-card objectives where the solver finishes. Tips display ties, sample size, standard error where applicable and zero-trick estimates for misère. Raspas recommendations expose the inherited per-card heuristic priority. The 20-second deadline and cancellation are checked between solver calls. An in-flight native solve can finish after cancellation, and a stale result is discarded. [Training host transcript](evidence/local/migration-local/robolectric.log)

## Corpus reconciliation

The inventory independently recomputes 37 baseline path hashes and covers all 32 observed research branch heads. It records 293 distinct path/blob pairs and 322 case IDs. The graphical library has 162 playable entries, including six starting-auction decks, four glossary entries and two experiment examples. The native graphical harness replays 515 recorded cards across the catalogued lines. Some entries share a source case or recorded line. The case and replay counts represent different scopes. [Pinned research refs](research-refs.tsv) · [Corpus inventory](corpus.json) · [Per-case execution record](corpus-execution.json)

| Scope | Preserved or replayed |
|---|---|
| preferans.de | 72 numbered primary entries, with stable IDs for the mode/seat variants, 69 fixed root evaluations and four discard sweeps in the baseline native test. The six incomplete source entries stay visible. |
| Kaplun closed and open card play | All 12 baseline closed cases and the explicit AK-004 counterfactual. All 15 pinned open-play programs ran against the candidate libraries. The paired transcriptions in AK-O-007 have separate replay variants. |
| Kaplun problems and bidding | AK-P-002 through AK-P-010 are indexed. Seven fixed-problem lines ran against the candidate. AK-P-003 and AK-P-008 are allocation/selection tasks retained in source. All 15 bidding programs, original source notes and available independent references are reconciled. The 0.4.6 application opens verified pre-auction or post-discard fixtures where those inputs exist. Historical cohorts and special financial conventions remain traceable to their research programs. |
| Kaplun raspas | All 18 principal cases and the separate R014a early search are indexed. The pinned consolidated run and the original R001/R002 programs ran locally. Other archived frozen variants and long searches retain historical scope. |
| Beauty and Shrewdness | The original expected ledger covers 18 numbered Beauty IDs. The source checker and the candidate-linked case 018 ran. Beauty 006 lacks a recoverable original and fixture. The separate Shrewdness case set could not be located in the inspected trees and matching history. |
| Lesnoy and Alexandrov/Erik | Both baseline Lesnoy tactical cases passed with the native corpus. The Lesnoy pilot, replication plan and research fixtures are retained. The pinned 148-row Erik isolated-suit corpus and audit ran locally. |

## Executed on the tested source

| Verification | Result | Evidence |
|---|---|---|
| Accepted checkpoint full local replay | Exit 0, 162 executions, 139.124 s | [Checkpoint status](evidence/checkpoint/process/status.json) |
| Candidate full local regression | Exit 0, 176 executions, 133.778 s. 50 native, 75 Robolectric, 23 faults/controller, 28 JVM, guard, comparator, supervision and standalone checks. The 75 include 14 Stage II host cases. | [Candidate status](evidence/local/process/status.json) · [Verification index](verification.json) |
| Candidate literature replay and inventory | Exit 0, 27 program executions and two inventory checks, 48.883 s | [Research status](evidence/research/process/status.json) · [Research commands and results](evidence/research/results.json) |
| Pinned dependencies and local release rehearsal | 54 dependency hashes and seven stages verified | [Dependencies](evidence/local/host-dependencies/results.json) · [Rehearsal](evidence/local/rehearsal/results.json) |
| Android instrumentation | 44 methods compiled and discovered, including two new Stage II cases. Runtime executions remain at zero. | [Discovery](evidence/local/migration-local/discovery.txt) |

The clean detached runs use the commands recorded in their process plans and the existing verification contracts. The full candidate run preserved every prior native and host test ID plus all 42 previously registered Android methods. An earlier uncommitted build caught a Java name collision and was corrected before the candidate runs. The branch diff contains no removed paths, fixture edits, old acceptance-evidence edits or workflow changes. [Reproduction and WP11 handoff](REPRODUCE.md) · [Changed files](source-files.tsv) · [Artifact hashes](SHA256SUMS)

The local environment is x86-64 Linux, three CPUs, Python 3.12.14, Git 2.56.1, GCC 14.2.0, OpenJDK 21.0.13 and CMake 4.2.3. Per-scope process records include duration and child resource use. Highest recorded child high-water mark was 987,876 KiB in the migration-local scope. Rehearsal records retain the original hashes for temporary package copies and the generated patch, which can be regenerated with the rehearsal command. No hosted job, signing or distribution was authorized or performed.

## Outstanding review findings

- Beauty 006 has no verifiable original, deck transcription or test fixture in the preserved materials. Its upstream gate ledger records blocked intake and transcription. Shrewdness needs an identifiable source inventory and case inputs. Recovery of the original pages, archival artifact or repository revision is the smallest intervention for either gap. [Source recovery log](evidence/corpus-recovery.log)
- The broader historical bidding cohorts, the two non-fixed problems, original frozen raspas subcases beyond R001/R002, early R014 search, and the large Lesnoy replication retain original evidence with their stated budgets and limitations. Fresh local results cover the explicitly listed tests. Research-only four-person conventions, reported concessions with missing moves, and aggregate benchmark output cannot be treated as exact current-app replays. [Per-case execution record](corpus-execution.json)
- Real Android rotation, accessibility, document-provider behavior and the signed 0.4.5 in-place upgrade still need WP11 device evidence. The separately defined release, external supervision and signing gates remain in force. [Acceptance matrix](../acceptance.json)
- Legacy retirement awaits independent parity. Later paid or hosted verification requires explicit authorization. Stage III has not started.
