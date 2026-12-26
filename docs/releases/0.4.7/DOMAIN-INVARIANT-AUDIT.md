# Domain invariant audit — Preferans Lab 0.4.7

2026-12-26 · STRAT-00 · **First audit pass; not release-qualified**

Follow-up: [correction candidate and executed verification evidence](DOMAIN-INVARIANT-CORRECTIONS.md) for INV-02–06 and INV-18/38; original observations below are retained. The model/JNI checks pass; the actual Android consumer/interaction gates remain open.

## Scope and method

Audit the implemented Sochi, Rostov and Leningrad profiles, not every possible house rule. Compare the native game, training/editor, JNI, Android session/history/statistics boundaries and planned pulya lifecycle. Baseline #118: `595b52e008bc28434662e9c34d372e6346110019`. Audited detached candidate: `eb5d52502489e23829de7baf658f99b1bf99af9b` (includes pickup correction, editor ownership correction, and native pulya primitives; no new lifecycle wired into Android).

An invariant must hold on **every reachable valid state or transition**, not merely after the user presses Start, nor merely in the native engine. Incomplete editor drafts are allowed; distinguish missing information from contradictions. Reject invalid transitions atomically; preserve prior valid state and allow recovery. Validate at the authoritative model boundary, prevent impossible interactive actions where practicable, and verify serialization/restore independently. A passing solver test is not a passing Android integration test.

Evidence: source inspection of relevant native and Android paths; fresh host C++/Java/JNI diagnostic below; existing regression inventory; separate integration risks. This is a targeted first pass, not exhaustive path coverage or a proof of strategic optimality. No APK, Android/Robolectric test execution, release run or production fix in this audit increment. Existing tests listed as coverage were inspected, not all rerun.

**Status key:** E = newly executed check passed in stated scope; C = existing implementation/coverage inspected, full execution pending; F = demonstrated correctness fault or directly established cross-layer contradiction; G = missing early validation/interaction guard, final boundary may reject; R = risk from path inspection or unchecked precondition, not a reproduced end-user incident; P = planned integration pending. Combined codes deliberately distinguish layers. Priority P0 = integrity/release blocker; P1 = important before affected feature promotion; P2 = follow-up verification.

## 1. Explicit invariant register

| ID | Invariant | Authority / verification point | Evidence and remaining work | Status |
|---|---|---|---|---|
| INV-01 | Exactly 32 physical cards; valid identity is suit × rank, no extra or lost cards. | Native `table_deal`, position validation, `training_frame`. | Independent partition oracle, 4,032 complete deals. Validate all import forms too. | E/C |
| INV-02 | Each card has exactly one physical owner/location: hand, talon, discard, current trick or completed play. History references are not additional owners. | `TrainingCardEditor.Inspection`, `TrainingSetupActivity.refreshCardOwnership/pickCards`, native training and auction validation. | #118 violated this in editor. Candidate: 1,792 ordered card/owner pairs passed; duplicate probe rejected. Run actual selector/text host test and device; test edit order and reassignment. | E/C |
| INV-03 | Initial hands have 10 each, talon 2; 12-card hand only during pickup; two discarded; stable current trick has 0–2 cards; completed play count is 3 × completed tricks. Partial drafts may be incomplete but never exceed capacity silently. | `TrainingSetupActivity`, `TrainingCardEditor`, native `training_frame`, pickup. | Unique 11-card hand, 3-card table, discard and talon pass editor ownership check; final position checks exist. Prevent extra selection, flag typed excess immediately, test each field. | G P1 |
| INV-04 | Only phase-appropriate physical zones and metadata are available: initial auction has no played/discard/current trick; contract vs raspas uses correct discard/talon zone, not both. | Editor mode/update and launch; `TrainingAuction.validateDeal`, `training_frame`. | Non-overlapping talon + discard passes ownership check. No complete phase validation at selection; check all mode transitions and disabled/stale fields, preserve intentional draft edits. | G P1 |
| INV-05 | History is an ordered, legal, nonduplicated reference sequence; when supplied it matches completed played cards and count, never claims a card still held. Incomplete historical entry is not itself a contradiction. | Editor prefix picker, `verify_prefix`, native replay. | Prefix picker can select a held card; final validation checks consistency. Mark contradictions while editing, test history-before-played and reverse order; do not make history a second owner. | G P1 |
| INV-06 | Position fields agree: actor follows leader and table length; hand capacities reflect played counts; tricks, ownership, declarer/whist roles and void claims must be jointly possible. | Editor `edited/update`, native `training_frame` and replay. | Native checks and `StageTwoVerification.historicalReplayValidatesLeadTricksAndPublicVoidClaims`; editor lacks comprehensive live relational checking. Test inconsistent counts, leader, seat and void restrictions as separate cases. | G/C P1 |
| INV-07 | Only next actor plays; follow suit if possible, otherwise trump when required, otherwise any held card. No illegal move advances state. | `legal/play`, `legal_raspas/play_raspas`. | Independent oracle on 120,960 moves; all 3,467,488 illegal card attempts rejected in generated states. | E |
| INV-08 | Every legal move removes exactly one card from acting hand; no change to other hands; deck partition remains conserved. | Native play transition. | Independent partition and hand-delta checks throughout generated deals. | E |
| INV-09 | Correct winner/next leader per trump, no-trump, misere and convention-specific raspas talon/lead rules; each full trick increments exactly one winner. | `competitive.hpp`, engine play. | Independent winner and raspas leader oracle, all seats, 6 contract modes and 3 convention profiles in generated deals. | E |
| INV-10 | Played deal terminates after 30 legal plays and 10 tricks; unplayed settlement is permitted only by a legal auction/whist outcome, not partial play. | Native replay and terminal profile state; archive/session guard. | Generated completed deals passed; `tests/competitive.cpp`, `ArchiveBoundaryVerification.activeDealCannotBeArchivedEvenWithRecordedFlag`. Unplayed integration not rerun. | E/C |
| INV-11 | Auction has bounded legal bids, no return after pass, monotone rank, legal terminal owner, no action after closure. | `competitive::Auction`. | Enumerated reachable states at first seats 0–2 and minimum ranks 0/5/10; 3,906 states, 5,238 legal transitions, 1,665 terminal states. | E |
| INV-12 | Auction equal-rank priority follows seating; declaration may not fall below winning bid or illegally switch misere/ordinary contract. Advice equal-success ties follow stated highest-contract rule, not arbitrary enumeration. | `Auction.allowed/contract_allowed`, `pickup_advice.cpp`. | Auction probe; WP0 pickup regression for original #118 hand and v1/v2 tie/budget behavior. Extend all feasible-level tie fixtures; not proof of expected-score optimality. | E/C |
| INV-13 | Talon contains two ordered cards; only entitled player sees/receives it. Raspas disclosure follows active profile and timing. | `table_information`, `raspas_view`, replay/JNI and training projection. | Native `tests/competitive.cpp`, `tests/table_game.cpp`, `tests/training.cpp`. Test UI visibility independently for every perspective/phase. | C |
| INV-14 | Pickup discard is exactly two cards from the declarer's 12; other hands unchanged; discard secrecy enforced. | `competitive::contract`, pickup request and replay. | Generated contract construction checks; `tests/pickup_advice.cpp`; malformed pair and hidden disclosure checks remain in full integration gate. | E/C |
| INV-15 | Whist/pass choices belong to eligible defenders only and determine correct played/unplayed outcome; role restrictions and exposure must follow convention. | Competitive replay and training whist validation. | `tests/competitive.cpp`, `StageTwoVerification.specifiedWhistProducesAnIsolatedScoreForAFullContract`. Exhaust path matrix through JNI, including each convention. | C |
| INV-16 | Only a verified terminal event can produce one raw settlement; score input must be consistent with bid, declarer, whist, tricks and convention. | `competitive::settlement`, JNI replay, future `pulya::commit_deal`. | Low-level helper accepts an impossible 11-trick vector (probe); existing replay calls it after validation. Do not expose unchecked raw-data commit in WP2; reject inconsistent terminal events. | R P1 |
| INV-17 | Raw scoring follows the selected convention, contract outcome, whist and raspas streak; no implicit change of convention or streak. | `competitive.hpp` scoring; native ledger. | `tests/competitive.cpp` fixture inventory; signed Leningrad outcome in INV-18. Execute all scoring/reference fixtures before release. | C |
| INV-18 | Raw mountain deltas may be negative when rules award a credit; cumulative mountain is nonnegative. Every consumer accepts the same valid signed result. | Native `raspas_settlement`; JNI; `SessionSnapshot`, `StatisticsSnapshot`, UI and retirement. | Real terminal replay gives −6,+60,−6. Java validators reject negative raw mountain; rendering prefixes '+'. Details below. | F P0 |
| INV-19 | Historical rows are internally valid and cumulative totals equal history; persisted prior-mountain basis matches preceding committed history; latest-row replay is not a substitute for validating earlier rows. | `SessionSnapshot.validateLedger`, `StatisticsSnapshot.Round`, `TableActivity.restoreSession`. | Current ranges, IDs, totals and latest replay checked; semantic consistency of older rows and prior mountain basis not fully checked. Reject inconsistent new rows, preserve legacy unknowns without inventing facts. | R P1 |
| INV-20 | Directed whists are between distinct seats; no self-whist; valid row roles and categories agree with underlying outcome. | Native `pulya_ledger::check_entry`, Java session/statistics validation. | Native checks diagonal; historical Java validation checks shape/ranges without complete cross-field semantics. Add tampered diagonal/category cases. | R P1 |
| INV-21 | No arithmetic wrap, truncation or silent negative cumulative totals; exact units and bounded counters maintained. | Native checked arithmetic; Java transitional totals. | `pulya_ledger.hpp` checked operations; direct Java `+=` on competitive totals lacks explicit overflow guards. Test maximum supported totals and overflow refusal preserving snapshot. | R P1 |
| INV-22 | Closed pulya final net is exact (integer thirds), zero-sum; applied transfers, help, excess and Leningrad aggregate threshold use agreement/convention. | `pulya_ledger.hpp`, pinned prior reference. | PUL-01 native fixture/reference tests from previous increment; Android/CLI integration absent. | C/P |
| INV-23 | Completion and safety cap operate only at committed deal boundary; suspension is not closure; simultaneous agreed end and cap gives agreed end precedence. | `pulya_session.hpp`; PUL-02–05. | Prior native tests/mutation evidence; production integration and actual pause/restart gate pending. | C/P |
| INV-24 | One stable pool identity and unique monotonically ordered deal IDs; retry/restart/duplicate event cannot add a second settlement, archive or statistics count. | `CompetitiveSessionStore`, `LabStats`, future durable lifecycle. | Existing retirement/data tests and native deal token checks; globally unique durable identity and transactional integration pending. | C/P |
| INV-25 | Writer must match current pool identity and revision; stale activity cannot overwrite newer progress or reopen a closed pool. | `CompetitiveSessionStore.save/retire`. | Retirement compares expected snapshot; ordinary save does not compare caller's expected version and can transition to ACTIVE. Reachability of delayed/stale writer not established; test two owners, close, then stale save. | R P1 |
| INV-26 | No next deal or reported durable success before settlement commit acknowledges; failed write leaves last durable state recoverable and retry is idempotent. | `TableActivity.recordCompetitive/saveSession`, `LabStats`. | In-memory completion precedes save; save reports error but returns void, next-hand UI does not gate on durable acknowledgement. Inject commit failure then next/retry/restart; not yet reproduced on device. | R P1 |
| INV-27 | Upgrades/restores preserve valid old active/retired sessions, archive identities, settings and historical profiles; invalid records remain recoverable, not silently replaced. | Session/archive/version migration and upgrade gate. | Existing 0.4.6 release contracts; WP2 migration pending. Include signed raw deltas, old unknown facts, failure/retry and in-place upgrade fixtures. | C/P |
| INV-28 | Training, recorded variations, imported problems, archive replay and research do not modify competition ledger or competitive statistics. | Training activities, archive and separate counters. | Stage Two isolation tests including complete training auction, rotation/replay and specified whist; actual host/device pending. | C |
| INV-29 | Closed/blind mode never reveals actual undealt/hidden cards, hidden seed or hindsight through advice, history, import, archives or restart; open analysis is explicitly distinguished. | Native projections; training visibility/import/archive. | Stage Two Corrections and malformed-import tests; full public-information boundary matrix pending. | C |
| INV-30 | Same pinned policy, public information, seed and effective budget reproduce documented deterministic behavior; older policy IDs retain semantics. | Versioned pickup/analysis/experiments. | Existing original v1 and corrected v2 regressions; paired experiment tests. Do not silently substitute updated policy. | C |
| INV-31 | Actor-local advice depends only on own cards and authorized public/role information, not actual allocation of hidden hands. | `training_projection`, `table_information`, `pickup::Request`, `raspas_view`. | New closed training hidden-hand swaps in 18 actor/mode configurations. Full auction, discard, defence, auto and JNI path coverage remains necessary. | E/C |
| INV-32 | Every sampled/enumerated allocation is compatible with visible cards, remaining capacities, public voids and unseen dead cards; exact support contains each feasible assignment exactly once. | `PreparedSampler`, `world_estimates`. | Independent support enumeration and sample membership checks (48 cases). Also retain existing misere inference and policy samplers. | E/C |
| INV-33 | Every stated sample denominator describes actual evaluated worlds; requested vs effective budget, exact vs sampled, draws vs distinct allocations are not conflated. | `world_estimates`; pickup advice and rendering, experiment records. | New budget checks (1/8/128); prior v2 pickup unique-count checks. Legacy sampled play can repeat worlds and must be described as draws, not distinct; common UI/CLI count contract pending. | E/C |
| INV-34 | Estimates contain only legal candidates, histogram mass equals evaluated world count, mean and zero counts agree, success/votes bounded, recommendation belongs to legal set. | Native `world_estimates/select_move`, pickup. | Independent histogram/denominator checks; existing pickup histogram fixtures. Test same contract through every JNI/UI output. | E/C |
| INV-35 | Legal advice is not necessarily good advice; stated strategy objective matches ranking and reported metrics. No policy promotion merely from more contract wins without checking risk, score and cost. | Strategic audit STRAT-02–06. | Equal-success tie corrected as agreed but discard 66-choice comparisons, whist calibration and paired exact-net outcomes still outstanding. | P |
| INV-36 | With same configuration, seed and action policy, manual hints, unattended graphical play and CLI use the same lawful decision semantics and ledger. | Common engine/API, AUTO-01–03. | Future integration pending; existing native/JNI paths and pinned policy IDs must be preserved. | P |
| INV-37 | Cancel, pause, rotation, single-step and switch modes cannot cause stale or duplicated solver action, unexpected advance or parallel computation. | Table/training generation tokens, restore/auto control. | Local Table, Auto Acknowledgement, Stage Two cancellation and Archive Boundary tests inspected; multi-deal lifecycle fault injection pending. | C/P |
| INV-38 | Aggregate and per-pool statistics derive from authoritative committed IDs and truthful category/trick totals, including legitimate signed awards; rebuild must preserve all prior valid records. | `LabStats`, `StatisticsSnapshot`, active/retired stores. | Stage Ten Data/Retirement/Crash verification; INV-18 currently violates the consumer rule. Rebuild and compare with ledger after failed index commit, restart and retirement. | F/C P0 (same root as INV-18) |
| INV-39 | Training completion/statistics markers and counters are committed together; failed acknowledgement cannot be lost, double-counted or falsely treated as success. | `LabStats.trainingAuctionCompleted/trainingOnce`. | Direct preferences commit, unlike rollback-aware `publishStrings`; failure handling needs fault injection (Android cache/commit behavior). No user incident reproduced. | R P1 |
| INV-40 | Display is a faithful projection of authoritative state: seat/perspective, order, count, sign, convention and terminal/paused state; rotation/reopen must not alter rules or state. | Table and training rendering/restore. | Existing visibility/rotation tests; INV-18 sign formatting issue; test signed ledger with Russian/English and actual seat/perspective changes. | C/G |

E is evidence over the stated finite test domain, not a mathematical claim about every possible game. C/R/P do not count as passing acceptance gates.

## 2. Open findings and required regressions

### A. P0 — signed settlement rejected by the Android persistence/statistics boundary (INV-18 / 38)

A native Leningrad raspas gives zero-trick seats a mountain credit (`-min(price, priorMountain)`). This was not a hypothetical malformed input.

The diagnostic carries real native policy-played passouts forward from seed 1000, rotating first seat and increasing streak up to two, until the 15th deal (seed 1014, first seat 2, streak 2; seats indexed from zero). Before settlement: mountain [248,236,296]. Tricks [0,10,0]. Raw mountain [-6,60,-6]. Correct cumulative mountain [242,296,290]. The real JNI `profileStatePolicy` returned a completed raspas with exactly that raw settlement.

Thirty-card replay (IDs): `31 30 29 23 22 19 6 7 3 12 14 13 18 20 2 26 27 28 9 10 11 17 8 4 0 1 5 16 24 15`.

Failure chain in the audited source:
- `src/competitive.hpp::raspas_settlement` has the legitimate credit rule; `src/competitive_android.cpp` serializes signed raw deltas.
- `TableActivity.recordCompetitive` stores the raw entry and updates running totals.
- `SessionSnapshot.validateLedger → totals → vector` validates every individual mountain component with minimum zero, even when it represents a raw deal delta rather than a cumulative mountain. `sameSettlement` uses that same boundary. Restore refuses the valid record; `CompetitiveSessionStore.retire` also normalizes the ledger, risking refusal to close/reset it.
- `StatisticsSnapshot.Round` independently uses the nonnegative `totals` validator on raw mountain. Such entries can become unreadable to index/active-ledger consumers, so statistics can be incomplete.
- `TableActivity.render` prefixes positive '+' unconditionally, displaying a negative number as '+-6'.

The actual native and JNI output and opposing Java source constraints establish a cross-layer contradiction. Android restore, retirement and statistics failure paths were derived from the source; not yet reproduced with Android runtime. Do not fix by clipping negative deltas to zero, permitting arbitrary negative cumulative totals, or ignoring bad rows.

**Acceptance:** use the exact replay and full legal preceding history above. Persist the terminal row, rotate, kill/reopen, advance to next deal, rebuild statistics, retire/close, re-read archives, repeat idempotent operations; assert unchanged raw deltas, exact cumulative totals, exactly 15 committed rounds, correctly signed display. Test legitimate credits at prior mountain 0, below price and at/above price, forbid credits inconsistent with convention/history, and reject negative cumulative balances. Distinguish raw and cumulative validation types; future applied ledger also needs signed transfers. Run actual Android host and device tests before promotion.

### B. P1 — prevent other impossible editor states, not only duplicate cards (INV-03–06)

The executed editor helper rejects duplicate ownership but accepts all four over-capacity examples and simultaneous talon/discard below. The interactive paths currently use the ownership/parse inspection; final launch checks some broader constraints. This is an interaction validation gap, not evidence that native play accepts invalid positions.

Acceptance matrix:
1. Every physical card × every source and destination owner × both edit orders; deselect frees card; text duplication immediately detected; rotation/reopen preserve unique selection.
2. Each zone just below/at/above capacity; no extra graphical selection, text reports error before launch; empty/incomplete draft remains editable.
3. Switch auction/contract/raspas and profile with populated fields; incompatible fields clearly marked or disabled with explicit resolution; no silent card/metadata loss.
4. Enter prefix before or after played-card list; references permitted, contradictions flagged; legal trick count/order, actor, leader, declarer/whist and void restrictions reconciled; invalid launch blocked.
5. Native/import validation remains authoritative; do not duplicate divergent game-rule implementations. Test actual host selector/text-entry and device, Russian/English, not just helper.

### C. Integration risks to close at the responsible WP gate, not speculative bug counts

- INV-16/19/20: terminal scoring provenance, historical row consistency and directed whist constraints. Probe demonstrates unchecked scoring helper accepts an impossible 11-trick payload; it is not shown reachable through current terminal replay. Negative tests must send contradictory terminal roles/tricks/settlement, altered history and diagonal whists through the production commit boundary.
- INV-21: overflow at Java accumulation; reject before any durable mutation; native checked arithmetic remains authoritative.
- INV-24–26: durable identity/revision check and acknowledgment. Persist A, commit newer B (or close B), try stale save A; prove B retained. Inject failure before commit, after commit before acknowledgement, before indexing, during retirement; repeat retry/restart; verify exact-once committed count and no next deal from uncommitted state.
- INV-39: inject failed training-statistics preference commit; verify completion markers and counters reflect the same durable history after retry and restart.
- INV-31–36: preserve information isolation across all decision phases; report actual draw counts separately from distinct allocations, verify objective against full discard set and paired outcomes before changing policies.

## 3. Executable evidence

Run from the audited repository root:
```sh
bash tests/invariant-audit/run.sh
# If JDK headers are separated from the installed JDK:
# PREFERANS_JNI_HEADERS=/path/to/matching/jdk/include bash tests/invariant-audit/run.sh
```

Requirements: Linux host, C++20 g++, ar, JDK with JNI headers, Python 3; no Android SDK, GitHub Actions, paid CI or prebuilt archive required. Builds real native units and JNI using a fresh temporary directory. `NativeInterfaceProbe.java` declares only the real JNI signature; it does not reimplement scoring. `EditorProbe.java` invokes existing Java editor validation, not a mock UI. The generated native fixture is consumed directly by JNI. Reference rule oracle and exact allocation support are separate from implementation.

**Diagnostic semantics:** nonzero exit indicates build/check failure or missing prerequisite; zero means test properties passed and the probes ran. Known invalid editor admissions and unchecked primitive are reported, not an assertion that those admissions are desirable. The diagnostic is not a release gate as written. Acceptance regressions must invert the currently incorrect behavior when corrected; preserve the signed valid native fixture.

Observed fresh-build output (2026-12-26):

~~~text
PASS card/move invariants: 4032 complete generated deals, 120960 moves, 3467488 illegal-card rejections
PASS auction invariants: 3906 configuration-tagged reachable states, 5238 legal transitions, 1665 terminal states
PASS information invariants: 48 independent supports / 2091 exact allocations / 1536 sampled worlds / 144 budget checks; 18 hidden-hand permutation checks
FINDING INV-18: real Leningrad passout #15 seed=1014 first=2 streak=2 priorMountain=248,236,296 tricks=0,10,0 rawMountain=-6,60,-6 afterMountain=242,296,290
RISK INV-16: unchecked settlement helper accepts 11 tricks: pool=2
Card editor: 1792 ordered card/owner pairs + malformed and order checks passed
INV-02 duplicate across hands ownershipInspectionValid=false
INV-03 eleven in one hand ownershipInspectionValid=true
INV-03 three on table ownershipInspectionValid=true
INV-03 three in discard ownershipInspectionValid=true
INV-03 three in talon ownershipInspectionValid=true
INV-04 simultaneous talon and discard ownershipInspectionValid=true
PASS actual JNI terminal replay: {"tricks":[0,10,0],"settlement":{"pool":[0,0,0],"mountain":[-6,60,-6],"whists":[[0,0,0],[0,0,0],[0,0,0]]}}
~~~

## 4. Closure and sequencing

First remove the signed-delta cross-layer contradiction (A), then complete editor guards (B) with actual host/device coverage. Keep the remaining risks as explicit PUL/UI/AUTO gates, and continue the independent strategy-quality audit (STRAT-01–06); legality alone is not optimality. No change to release workflows or prior qualification inventory is authorized by this audit. Findings stay open until the corresponding executable acceptance test passes, not until code is merely edited. The next revision should update this register with test names, inputs and observed outcomes; preserve failed cases and distinguish host-only from APK/device evidence.
