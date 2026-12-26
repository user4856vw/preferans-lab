# Pre-feature invariant corrections — 2026-12-26

Parent: audit candidate `5dc0e50ba915a5783ab90d12e8256061ab7dde46`.
Scope: INV-18/38 signed mountain credits and INV-02–06 editor constraints; addressed the immediate cumulative-overflow risk for deal accumulation (INV-21). **Implementation and native/pure Java/JNI checks passed; Android compile, host runtime and APK/device verification are still pending. No new 0.4.7 feature, release workflow, version or acceptance-contract change.** Do not advance to WP2 until consumer-boundary verification is complete.

## A. Signed raw scores versus balances

- Native scoring is unchanged. The production Java `RawSettlement` validates raw per-deal vectors separately from accumulated totals. Negative raw mountain is supported only in the existing Leningrad convention and bounded by the maximum credit of six. For an identified played Leningrad passout, verify trick totals, price inferred from a trick-taking seat (2/4/6), zero-trick credit/pool complement, absence of whists and prior-mountain basis when supplied. This is validation of native results, not a second scoring runtime.
- `SessionSnapshot` uses that shared raw validation in every ledger row and checks each prefix balance before accepting the stored accumulated totals. Compare signed raw terminal replay, rather than passing it through cumulative validation. Retirement of historical unclassified records uses the convention and validates the limited facts actually available; it does not invent old tricks. The current-ledger prefix can validate prior mountain, an isolated historical index/retirement record cannot independently reconstruct it.
- `TableActivity.recordCompetitive` computes all five resulting vectors using checked long intermediate sums, then publishes them in memory only after the complete calculation succeeds. `StatisticsSnapshot` and `LabStats` consume the same raw validation instead of excluding legal credits. Signed display emits -6 rather than +-6. Cumulative mountain, pool and whists still reject negative values; ordinary raw pool and whists still reject negatives. No schema migration or clipping of previously stored credits.
- Remaining general transaction risks (INV-24–26), prior-basis/row semantic risks outside the signed-credit rule (INV-19/20), overall arithmetic and training counters remain separate audit gates. Do not mistake this change for a full pulya lifecycle.

## B. Editor domain validation

- `TrainingEditorDraft` uses the existing ownership inspection, and one field-indexed model for selection capacity, phase eligibility, history reservation, shared card ownership and partial-position constraints. Limits include hands at most 10 (less after completed/current-trick play), table 2, discard/talon 2 when eligible, completed/history 30, and public-out at most 29 only for non-raspas play. The existing native validation remains authoritative for a complete position, including short deals, exact counts, first/current leader, legal history/trick results and suit restrictions.
- Every picker refreshes all card availability after each toggle; an existing invalid selection can always be removed, but cannot be reselected while invalid. The same rules mark typed violations. History references may be entered before or after their completed-play inventory; they reserve cards from incompatible physical zones, not from completed-play references. Incomplete drafts remain editable. Launch on such a draft still runs the original full boundary validation and reports missing information; existing partial-editor interaction contract is preserved.
- Phase changes never silently delete entered cards or metadata. Incompatible values are marked and can be cleared; complete drafts are checked before enabling launch using the same launch validator (native replay or original auction validation). Watch all related spinners and trick/void fields; check actor, whist eligibility, suit voids, completed trick sum and changing hand capacities. English translations supplied for new UI messages. Existing menu/navigation and ownership regressions unchanged.

## C. Verification

Fresh build, real native/JNI and production dependency-free Java model:

```sh
bash tests/invariant-audit/run.sh
bash tests/invariant-audit/mutations.sh
```

Use a JDK with JNI headers, or set PREFERANS_JNI_HEADERS to matching headers. Full fixed replay fixture in `tests/java/org/preferanslab/LeningradReplayFixture.java` and host test; the diagnostic independently generates the 15 legal histories against the unchanged native policy and sends every one through actual JNI. The native output is not manufactured in the Java test. Raw score model validates and sums all rows and independently checks 81 combinations of prior mountain 0..8, credit price 2/4/6 and recipient seat. Editor checks use independently specified expected capacities across 162 cases in six phase/mode configurations. Additional tests cover history entry order, void/actor/whist, completion, original owner conflicts and negative/overflow score cases.

Actual new execution output:
~~~text
PASS card/move invariants: 4032 complete generated deals, 120960 moves, 3467488 illegal-card rejections
PASS auction invariants: 3906 configuration-tagged reachable states, 5238 legal transitions, 1665 terminal states
PASS information invariants: 48 independent supports / 2091 exact allocations / 1536 sampled worlds / 144 budget checks; 18 hidden-hand permutation checks
FINDING INV-18: real Leningrad passout #15 seed=1014 first=2 streak=2 priorMountain=248,236,296 tricks=0,10,0 rawMountain=-6,60,-6 afterMountain=242,296,290
RISK INV-16: unchecked settlement helper accepts 11 tricks: pool=2
Card editor: 1792 ordered card/owner pairs + malformed and order checks passed
PASS editor constraints: 162 phase/field/capacity cases plus phase, history, void, actor, whist and complete-draft checks
INV-02 duplicate across hands ownershipInspectionValid=false domainDraftValid=false
INV-03 eleven in one hand ownershipInspectionValid=true domainDraftValid=false
INV-03 three on table ownershipInspectionValid=true domainDraftValid=false
INV-03 three in discard ownershipInspectionValid=true domainDraftValid=false
INV-03 three in talon ownershipInspectionValid=true domainDraftValid=false
INV-04 simultaneous talon and discard ownershipInspectionValid=true domainDraftValid=false
PASS actual JNI terminal replay: {"tricks":[0,10,0],"settlement":{"pool":[0,0,0],"mountain":[-6,60,-6],"whists":[[0,0,0],[0,0,0],[0,0,0]]}}
PASS signed scoring: 81 credit boundary cases, negative/overflow checks and 15 real JNI rounds; cumulative=[242, 296, 290]
~~~

The old ownership-only inspection still intentionally accepts distinct cards regardless of count. **The effective domain draft now rejects each original INVALID example**; the old parser is not the final editor authority. The native signed-credit line is intentionally preserved as evidence of correct native behavior. INV-16's unchecked scoring helper remains out of this correction scope.

Seven injected mutations, isolated temporary copies:
~~~text
KILLED accept-negative-balance: Exception in thread "main" java.lang.AssertionError: invalid score accepted
KILLED allow-discard-in-auction: Exception in thread "main" java.lang.AssertionError: incorrect independent field capacity
KILLED ignore-credit-basis: Exception in thread "main" java.lang.AssertionError: invalid score accepted
KILLED ignore-draft-capacity: Exception in thread "main" java.lang.AssertionError: over-capacity text allowed
KILLED ignore-history-owner: Exception in thread "main" java.lang.AssertionError: inverse history ownership
KILLED ignore-selector-capacity: Exception in thread "main" java.lang.AssertionError: selector limit
KILLED reject-signed-awards: Exception in thread "main" java.lang.IllegalArgumentException: Invalid raw settlement delta
~~~

All seven mutants fail a relevant check; mutation compile/runtime errors unrelated to assertions are not treated as successful detection. An additional actual javac syntax parse passed for all 15 modified/new Java files; this is **not** Android API type checking. The exact parent Git tree was also enumerated (95 Java files in app/tests): 55 verified matching local blobs, 33 additional exact-ref blobs fetched and scanned, 7 edited baseline files inspected against their verified hashes. No other callers of the two changed SessionSnapshot signatures were found; StatisticsActivity renders signed mountain totals directly. This source scan is not a substitute for the pending compile and runtime checks.

## D. Outstanding actual consumer verification (mandatory before promotion)

`tests/host-verification/DomainInvariantVerification.java` supplies two supplemental Robolectric tests with the actual application, JSON implementation, shared preferences, native library and selectors. They cover all 15 committed rounds, raw/cumulative comparison, tampered signed snapshots, rotation/reopen, derivative index loss/rebuild, archive replay, acceptance and retirement, plus capacity selection/deselection, phase switches, preserved inputs, history conflicts and editor recreation. Run after the existing verified offline host build:

```sh
export HOST_VERIFICATION_WORK_DIR=/absolute/path/to/compiled/host
export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/verified/cache
bash tests/host-verification/run-domain-invariants.sh
```

Preflight actually stopped with exit 2: verified host prerequisite downloads/android.jar absent; no Android SDK, locked Robolectric cache, full repository checkout, APK or physical device available in this environment. No host test was reported passed and no dummy Android substitute was used. Existing fixed qualification inventory and runner unchanged; supplemental checks must also be executed with that inventory on the eventual exact candidate. Run the signed sequence and editor behavior on the APK/device as well, including Russian and English, saved legacy rows, and restart without loss. Preserve previous results and attach real pass/fail evidence.

## E. Disposition

- INV-02–06: correction source implemented; pure model/selector-policy regressions and mutation sensitivity pass. Actual Android UI interaction and full launch validation are not yet qualified. Partial draft may be incomplete but an impossible state cannot become a valid native game.
- INV-18/38: signed raw/cumulative boundary corrected in source; original complete JNI sequence and pure score validator pass; actual restore/index/retirement still requires section D. Leave release blocker open pending that verification.
- INV-21: checked deal accumulation implemented; not a claim that every unrelated counter/score presentation path is now overflow-safe.
- No new feature work and no repository branch move, CI dispatch or release publication in this increment.
