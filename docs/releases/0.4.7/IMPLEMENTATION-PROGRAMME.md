# Preferans Lab 0.4.7 — implementation programme
Status: started, unqualified. 2026-12-26.

## Scope and baseline

The 0.4.6 run #118 revision is `595b52e008bc28434662e9c34d372e6346110019` (tree `73d9accd05455bcc9e5290fd4a0ee062fde9160a`).
Carry forward the isolated strategy candidate `fe715e1414b890f6763bb12a1a38f793c194a5d2`, then editor candidate `2507c81a75df3b623129eed438fb1f6db8ff2b03`.
Neither a detached candidate nor this programme constitutes release qualification. No workflow changes or CI dispatch are part of this programme's first increment.

Deliver a complete, resumable three-player pulya, including unattended Автопуля on Android and the existing native CLI; meaningful final scoring and statistics; the same playing/advice engine and information boundary; and a consistent graphical playing/training experience. Keep the existing supported Sochi, Rostov and Leningrad convention profiles. Preserve archived hands, studies, research reproducibility and in-place upgrades. Other convention variants, four players, online multiplayer and unrelated features are out of scope.

The current implementation is not a complete pulya lifecycle: TableActivity.resetPool/endPool retire the active snapshot; CompetitiveSessionStore keeps active/retired deal records; competitive.hpp deals in per-deal raw settlements. Existing totals are not equivalent to convention-specific final settlement. Do not repair this with parallel ad hoc counters or duplicate scoring in Java.

## Work packages and execution gates

| WP | Deliverable | Executable gate | Status |
|---|---|---|---|
| 0 | Reported defects: budget propagation, equal-success contract rank, editor ownership/domain constraints, signed scoring | Original #118 hand, 8/32/128 JNI budget regression, historical v1 trace, 32 × 8 × 7 editor ownership pairs, actual selector/text-entry host test | Native/JNI and pure Java pass; [invariant corrections](DOMAIN-INVARIANT-CORRECTIONS.md) implemented; Android host and device checks pending |
| 1 | Native pulya arithmetic, explicit agreement and termination rules | PUL-01 to PUL-06 | PUL-01 native primitive and reference parity pass; PUL-02–05 native transition tests pass; PUL-06 production integration pending |
| 2 | Persistence, identity, lifecycle, migration, history | PUL-07 to PUL-12 | Not started |
| 3 | Headless and graphical Автопуля, same decision engine | AUTO-01 to AUTO-06 | Not started |
| 4 | Unified human play/training GUI, ledger and editor | UI-01 to UI-05 | Editor domain constraint correction prepared; actual Android verification and remaining WP4 not started |
| 5 | Strategic audit and measurable improvements | STRAT-00 to STRAT-06 | Signed-delta/editor candidate implemented; native/pure model regressions pass; Android consumer blockers and ranking audit pending |
| 6 | Full regression, device and update qualification | REL-01 to REL-12 and FI-01 to FI-16 unchanged, plus 0.4.7 product gates | Not started |

WP1 → WP2 → WP3 is the critical path. Per the 2026-12-26 decision, complete actual consumer-boundary qualification of the [signed-scoring and editor corrections](DOMAIN-INVARIANT-CORRECTIONS.md) before further 0.4.7 feature development. WP4 may proceed against the stable interface after WP1; WP5 builds on the baseline and may proceed independently of WP2–4 where possible. Do not accumulate unverified changes or conflate a green engineering smoke check with application qualification.

### WP1 — one authoritative agreement and ledger

Use the repository's prior `research/pulya-closure` work, commit `48dccbc803f571167e4e16dbfa393fb49c500cc4` (docs/pulya-closure-p0.md, PoolLedger.java, PoolLedgerTest.java), as a reference, not a second production runtime. Port the arithmetic to native code; both the JNI surface and CLI consume that same core. Do not change per-deal settlement in competitive.hpp unless a separate rule defect has a reference and regression fixture.

- **PUL-01**: Target agreement: Sochi/Rostov fill individual pools; help and terminal excess handled as in the pinned prior research; Leningrad aggregate threshold with overshoot retained. Exact integer thirds, pool/mountain/directed whists and pairwise net; verify published examples from the prior reference, ties, multiple simultaneous awards, surplus, negative-mountain passout credit, invalid input and overflow, zero-sum. **First primitive implemented in src/pulya_ledger.hpp; tested, not wired to Android or CLI.** The closed-scope scoring conventions are those of the previous P0 specification; confirm house-rule variants before extending them.
- **PUL-02**: Agreement policy for new session: target-points (default target 20 proposed from research), fixed N completed deals, manual/unlimited. Reject invalid configurations. Each completed deal advances exactly one, independent of phase or outcome, including unplayed contract won and passout. Test 1, N-1, N and boundary cases; no stopping during auction, discard, whist or play.
- **PUL-03**: Convention-specific final score shared by all completion modes. Target mode uses the already-tested applied ledger. **Implemented interpretation:** fixed-deal/manual agreement without a target uses the raw ledger with no target-dependent help/overflow transfers; use the same exact final-net formula. If a target is needed in these modes, expose it as a separate explicit rule before implementation. Never fabricate past help on migrate.
- **PUL-04**: Unattended positive deal safety cap independent of agreed completion. Agreed precedence: agreed completion wins when reached on the same committed boundary, otherwise cap suspends and preserves the session, not a fabricated final result. Test target + cap hit together, fixed + cap and unlimited, stop/resume and cap extension.
- **PUL-05**: Explicit early closure only between fully committed deals with user confirmation and final settlement of actual committed history. Suspension is not closure; request pause immediately but preserve in-flight state. No silent discard of an in-progress deal, no automatic early settlement on app exit. Test partial deal, close/cancel, suspend/restart, explicit abandonment policy separately if needed.
- **PUL-06**: Native API/CLI/JNI parity: same initial ledger, raw deal entries, convention, agreement, first hands and stop state → same applied deltas, help and exact results, including errors. Avoid porting the Java implementation back into TableActivity.

### WP2 — transactional session history and migration

Extend the existing session/archive storage instead of parallel stores. Establish stable pool and deal IDs, monotonic committed round index, versioned agreement and settlement state, immutable raw and applied deal entries, and persisted in-flight deal. Statistics and displayed totals derive from committed history. Finalization, ledger application, and retirement must be idempotent and recoverable.

- **PUL-07**: Create/resume/pause/finish state-transition tests, including no next deal after closure and explicit new-pool confirmation.
- **PUL-08**: Restart/kill after calculating a settlement, before commit and after commit; repeated callbacks/import retries. Assert one deal, one ledger delta, one archive/history reference and one statistics update.
- **PUL-09**: Rebuild totals from persisted history; reject or quarantine corrupt, duplicate, inconsistent, or unsupported records without overwriting original data.
- **PUL-10**: Upgrade active and historical 0.4.5 / 0.4.6 states, preserve raw totals and stable archive IDs, ongoing hand, historical profiles, settings and replay. Proposed historical default: manual/unlimited without retroactive help; require explicit new agreement if changing policy. Existing migration fixture and invariants must still pass.
- **PUL-11**: Finalize once, archive complete closed session and allow lookup/export. Reopen archived hands in Учебный стол; read-only closed score even after another pulya is created.
- **PUL-12**: Per-pulya and aggregate statistics from the same authoritative committed IDs. Compare deal counts, outcome categories, trick distributions, exact net and archived rows before/after resume, migration and repeated event delivery.

### WP3 — Автопуля

Reuse the existing engine and common action interface: auction, talon/discard, contract selection, whist/pass, play, passout, settlement. Automation invokes the same versioned actor-local advice policy as Подсказчик, not a stronger full-deal engine. Extract shared orchestration only where necessary. Keep existing research-policy IDs unchanged, including frozen v1 draw behavior. CLI and graphical modes use the same seed streams, actual budgets, rule profile and ledger.

- **AUTO-01**: Run all phases of a seeded multi-deal session, including normal, misere, raspas and unplayed contract. Actions always legal; every completed deal settles once; stop by agreement/cap.
- **AUTO-02**: Permute hidden cards while preserving the acting player's information, public history and seed; recommendation and trace observable to that actor stay unchanged.
- **AUTO-03**: CLI and APK same pinned seed, configuration, policy and actual sample settings → identical decisions, committed deal sequence, counts and exact ledger. Provide reproducible report with policy ID, reason, actual draws and distinct distributions distinguished.
- **AUTO-04**: Pause, step, resume, switch manual/automatic, rotate and restart at phase boundaries and while computing. No duplicated or stale action, lost state or concurrent second solver.
- **AUTO-05**: Invalid action, cancelled analysis, solver error, exhausted cap and interruption terminate/suspend observably, never masquerade as success. CLI has help, strict option validation and machine-readable result/error.
- **AUTO-06**: Unattended long run (include every agreement mode), memory/storage limits and measured per-phase/hand latency. Profile the existing ~5 s/hand goal at agreed budget on Xiaomi 13 Pro; publish p50/p95 before deciding whether an optimization is needed.

### WP4 — GUI and training

- **UI-01**: New-pulya agreement and current state (progress, target/limit, convention, pause/auto status). Explicit close/new/continue/history affordances, final result only when completed; ledger has understandable running pool, mountain, directed whists and exact final balances. Existing research paper-style ledger and tabular views may be adapted after usability review, not duplicated scoring.
- **UI-02**: Автопуля controls, visible current decision and stop reason. Use TableActivity/ordinary graphical table; do not create an additional incompatible playing table. Preserve orientation, accessible labels, settings, and manual intervention.
- **UI-03**: Inspect Slovesnov's Bridge Studio Preferans source (source archive bridge-source53.zip) for editor and training workflow, especially selecting/moving cards, constructing legal positions and navigating variations. Source review is pending; obtain the source and verify its license before reuse. Adopt relevant behavior into our design, not an indistinguishable UI or asset copy. Record concrete observations and testable requirements before further changes.
- **UI-04**: Existing editor: 32 cards at most once in the physical partition, occupied cards unavailable across all fields, text validates immediately, duplicate can be removed, history references permitted. Full/partial input, ordered talon/table/history, malformed input, rotation/reopen, Russian and English. Existing final native legality verification remains.
- **UI-05**: Training, archive replay, literature, collections, saved variations all open one consistent graphical table; competitive ledgers and stats are unaffected by studies or replay. Restore navigation and existing menu entries, including Язык и термины; execute existing host/device coverage, not screenshots as proof.

### WP5 — strategic audit, not a promise of optimal play

Use the existing strategy-audit and bidding-counterfactual tools and existing research infrastructure. Freeze #118 and corrected policy baselines and fixtures. Register metrics/seed sets before running comparisons, keep development/reference and holdout sets separate, record wall-clock budgets and counters.

- **STRAT-00**: Maintain the [explicit domain invariant register](DOMAIN-INVARIANT-AUDIT.md); rule legality, conservation, cross-layer data integrity, information boundary and decision semantics. Execute its diagnostics and close confirmed correctness/integrity blockers with negative and positive regression tests at the actual consumer boundary. Do not promote strategies or lifecycle integration on native-only evidence.
- **STRAT-01**: Reproduce user-observed hand, all budget choices, ties at any allowed contract, exact-vs-sampled count labeling and draw-vs-unique semantics. Preserve v1 reproduction. Mutation tests must reject both known failure patterns.
- **STRAT-02**: Auction and whist heuristics: actor-local fixed paired worlds, compare against calibrated or candidate decisions and report contract success, undertricks, whist results and exact net. Never infer that more wins necessarily implies larger expected net.
- **STRAT-03**: Discard shortlist vs all 66 choices for the 12-card hand on tractable fixtures; common sampled worlds, compare joint contract/discard opportunity and success objective, latency and ranking stability. DD hindsight is diagnostic only.
- **STRAT-04**: Validate play, misere and raspas choices for public-information invariance; use existing literature cases and known-world empirical regret against exact solver. No hidden-information policy or cheating to resolve strategic deficiencies.
- **STRAT-05**: Paired seeded trials with identical public information and scenario conventions, actual budget and common worlds where appropriate. Report differences with uncertainty, distributions and sample size; net whists per completed pulya and deal, success rates, error patterns, latency. Retain all adverse results; no arbitrary threshold without baseline measurement.
- **STRAT-06**: Only promote a policy on reproducible evidence, with explicit objective and latency trade-off agreed; otherwise preserve the previous accepted policy. Add every confirmed strategic defect to executable regression coverage, including mutation/sensitivity checks where meaningful.

### WP6 — release engineering

Keep 0.4.6 release workflow and mandatory contract intact. No workflow rewrite or signing change to add product features. Update versionName/versionCode only for an authorized candidate, stable application ID/signing; compare exact installed state before/after in-place upgrades. Verify all existing native, host, device, migration, archive, research and acceptance checks on a clean revision, plus the product gates above; new tests must not replace or silently change old tests. Independent reviewers must reconcile and pin the expanded required inventory before qualification as required by AGENTS.md. Evidence must attach to exact commit/tree, environment, commands, results, unexpected gaps and APK provenance. Do not claim full qualification without real Android and device checks. No CI dispatch, branch activation, or publishing here; each requires separate authorization per current engineering controls.

## First increment — local evidence, exact boundaries

- Editor candidate: dependency-free pure Java command (from repo root):
  ```sh
  java com.sun.tools.javac.Main -encoding UTF-8 -d /tmp/pref-editor app/src/main/java/org/preferanslab/TrainingCardEditor.java tests/java/org/preferanslab/TrainingCardEditorChecks.java
  java -cp /tmp/pref-editor org.preferanslab.TrainingCardEditorChecks
  ```
  PASS 1,792 ordered card/location pairs plus invalid notation and history-order parser checks; replacing ownership gating with always-enabled causes failure. Graphical host test extended; Java syntax parsed, not Android-compiled/executed.
- WP1 native primitive with no application call-site changes. Local build with g++ C++20, -Wall -Wextra -Werror and existing compile definitions/include directories:
  ```sh
  g++ -std=c++20 -O2 -Wall -Wextra -Werror -DCONSOLE -DFINAL_RELEASE -Isrc -Ivendor/solver tests/pulya_ledger.cpp -o /tmp/pref-pulya-ledger
  /tmp/pref-pulya-ledger
  ```
  PASS fixed worked examples and validation, 1,500 complete synthetic sessions / 22,041 deal awards. Mutation changing help rate 10 to 11 failed the worked tie fixture. Added CTest `pulya_closure_ledger`; CMake/CTest execution pending (CMake unavailable in this environment). Re-run exact normal build in prepared environment.
- Differential replay:
  ```sh
  git show 48dccbc803f571167e4e16dbfa393fb49c500cc4:app/src/main/java/org/preferanslab/PoolLedger.java > /tmp/PoolLedger.java
  bash tests/pulya-reference/compare.sh /tmp/PoolLedger.java
  ```
  PASS 21,697 applied awards across 1,500 complete independently seeded sessions; byte-identical complete applied ledger/changes/help/surplus/score components/pairwise scores, SHA-256 `81af3b77b52aa4da70230b5aba1158f383072a5a48efb171474031e3852c8ec4`. Source bytes verified to SHA-256 `f90e6dbf129fe1dc9a9a4fbadfcb3ff3fce8486fb47a68bf80f28a9f509cf9b8`. Parity shows equivalence to the prior prototype, not independent proof of all real-world convention variants.
- No APK build, Android/Robolectric execution, actual device tests, complete clean checkout release qualification, external pin update, branch move, or CI run was performed for this increment. Existing strategy-only local evidence is associated with its candidate; reverify on the combined exact source before promotion.
- Next: implement the agreement/stop transition layer and core JNI/CLI integration, then persistent end-to-end lifecycle rather than GUI workarounds. Migration policy PUL-10 still needs verification against real historical snapshots.

## Second increment — native lifecycle and termination

Candidate parent: `897957ab3cd9020d20941ce4b543f6a51a13042a` (tree `464d5861dd0b7b9dddc458ce476a00c1998050ff`).
The operator agreed on safety-limit suspension. The native transition layer `src/pulya_session.hpp` connects the previously verified ledger to target-points, fixed-deal and manual agreements. Fixed-deal/manual have no target-derived transfers. Explicit early closure requires confirmation at a committed boundary (including deliberately closing an empty pool); a safety suspension is not final. A new unattended run specifies a positive number of additional committed deals, recorded as an absolute ceiling relative to the already committed count. Ordinary pause/resume preserves the ceiling and in-flight ordinal. Reaching the safety ceiling requires explicit new cap or switch to manual, while genuine completion on the very same deal takes precedence.

The state machine accepts terminal deal awards only. Its within-pulya ordinal and first-hand token reject stale callbacks, including callbacks arriving after the next deal began. The transitions are pure value transformations (an exception leaves the input unchanged). It does not yet verify that the caller has actually reached a terminal engine state, persist an in-flight auction/card history, identify different pulya instances, make a crash-safe transaction, or provide the application/UI/CLI adapter. Those are PUL-06 and WP2 work; cross-instance stale callback protection requires stable pulya IDs. No GUI or JNI lifecycle integration is claimed.

Reproduce from repository root:
```sh
g++ -std=c++20 -O2 -Wall -Wextra -Werror -DCONSOLE -DFINAL_RELEASE -Isrc -Ivendor/solver tests/pulya_session.cpp -o /tmp/pref-pulya-session
/tmp/pref-pulya-session
python3 tests/pulya_session_mutations.py
g++ -std=c++20 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -DCONSOLE -DFINAL_RELEASE -Isrc -Ivendor/solver tests/pulya_session.cpp -o /tmp/pref-pulya-session-ubsan
/tmp/pref-pulya-session-ubsan
```

Actual results, 2026-12-26:
- PASS: 1,125 distinct boundary scenarios (all 3 conventions and all 3 agreement modes), 5,664 committed synthetic awards, 72 simultaneous limits, 684 agreed completions, 441 safety suspensions, 3,132 pause/resume cycles; fixed cases and invalid transitions in addition. Includes actual settlement function outputs for normal played contracts, misere, raspas and unplayed contract wins, a target closure with terminal surplus at the cap, and an award of zero pool points. These are native arithmetic/transition fixtures, not full games driven by the UI.
- PASS with undefined-behavior sanitizer on the same suite.
- PASS: executable negative-control script independently recompiles five single-site broken variants and requires the intended failure diagnosis: cap wins at simultaneous completion; pause clears cap; early termination discards partial deal; wrong ordinal accepted; safety suspension returns a final score. Baseline passes first; all five mutants fail.
- Re-ran the previous native ledger suite: PASS 1,500 complete synthetic sessions / 22,041 awards. Re-ran pinned Java/native differential trace: PASS 21,697 awards, same SHA-256 `81af3b77b52aa4da70230b5aba1158f383072a5a48efb171474031e3852c8ec4`.
- CTest `pulya_agreement_lifecycle` registered without removing existing tests. CMake unavailable here; full build, JNI/CLI lifecycle adapter parity, Android GUI/device and crash-recovery/migration tests remain outstanding. Independent required test pin updates and the complete fixed release acceptance contract remain separate prerequisites.

Next: bind terminal engine events and durable session identity to these transitions at the existing competitive session boundary, and exercise the same native core through actual CLI/JNI call sites. Do not copy the ledger logic into Java or call the commit transition on incomplete engine state. Preserve existing per-deal behavior and migrate active 0.4.6 histories without fabricating historical transfers.
