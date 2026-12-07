# PreferansLab requirements traceability register
Revision 2, 2026-12-06. Product acceptance is coverage AND correctness AND strategic evidence AND usability, not a test-count metric. Status is based on inspected GUI branch 7d1634e. Every item requires specification, implementation locator, independent tests, executed evidence and explicit acceptance. “Partial” is not “done”. Convention-dependent items require the exact rule version.

| ID | Human decision / invariant | Existing coverage / implementation | Missing acceptance evidence or implementation |
|---|---|---|---|
| K01 | Initial bid versus pass, expected downstream choices | competitive.hpp bid_bot; Java showAuctionAdvice; heuristic only | actual pre-pickup order policy incl pass/raspas costs, calibration, UI alternatives |
| K02 | Competitive continuation/withdrawal | Auction.allowed, heuristic | public bidding inference and opportunity cost, source examples |
| K03 | Joint discard/contract after pickup | new pickup_advice core + PickupAdvisor phase 1; B3/B4 candidate and DD samples; select-only action and provisional counts | CI 47692113562/47692113659 passed, broader independent strategic cases, B6 uncertainty/refinement, phone tests |
| K04 | Declare using actual remaining 10 | same core + PickupAdvisor phase 3 with actual confirmed 2-card discard | initial CI 47692113562/47692113659 passed; broader stale-result stress, calibration and strategy tests |
| K05 | Whist/pass and permitted half/return/open decisions | restricted whist_bot and phase4 | full rule coverage and individual utility; no claim complete |
| K06 | Ordinary/misere cardplay | asynchronous table worker; native world estimates | public-information boundary audit across production and research; quality/calibration |
| K07 | All-pass | provisional heuristic; restricted conventions | actor-policy integration, rules, full utility, no concealed talon leak |
| K08 | Surrender / without-three if legal | absent | source specification, legal transitions, accounting, advice |
| G01 | Presentation and lifecycle | round3 emulator accepted e474396; Xiaomi clipping observed; round4 failed | header correction verified 47692113659; physical phone acceptance |
| G02 | Replay, branching, orientation, in-flight work | round3 regressions passed | retain all; actual pickup request continuity and cancellation |
| G08 | Training selection text describes all three available paths, does not claim a contract/auction choice before commitment | TableActivity render practice selector | actual selection controls and kibitzer dialog assertions pending CI |
| G07 | Permanent per-seat hand position labels; rotation across deals and restore | handPosition, Board.playerLines, DealReview, DealExport | six real native settled deal summaries with next-deal UI action and mid-session restore; geometry checks pending CI |
| G06 | Automatically execute exactly one legal card in manual play, configurable; no rewind advance or assisted classification | scheduler + forcedHumanMove/executeForcedHumanMove | native reachable forced follow fixture in both modes, disabled/paused/multiple-choice tests pending CI |
| G05 | Complete terminal regression export; no hidden distribution in live export | DealExport v1, accepted human advice log | terminal/partial/export identity and ledger assertions pending CI; independent explicit-deal fixture importer pending |
| G04 | Completed deal review: all 32 cards, both distributions, no overlap, unplayed competitive setting, read-only score | DealReview and review-only JNI | CI 47696412373 and 47696412432 passed; phone acceptance |
| G03 | Correct card identity/order/touch | adversarial matrix passed e474396 | retain regression; all device sizes not exhaustive |
| R01 | Supported conventions exactly defined | restricted Sochi/Rostov/Leningrad | complete rule scope; additional named variants per convention audit |
| R02 | Complete ledger/session/closure/reopen | restricted three-seat ledger/session | final pulya, four-seat rules, variants, migration |
| F01 | No hidden-info dependence by construction | actor-local pickup interface; research boundary, existing native views | comprehensive production audit of EVERY bot and sampler; no arbitrary full-state policy input |
| U01 | Explain objective, limitations, alternatives and uncertainty | preliminary text; sampling/exact in play | pickup initial empirical counts and disclosure implemented; other phases, B6 targeted estimates, counterexamples remain |
| U02 | User authority | explicit selection and confirm | recommendations must never confirm discard, bid or play without explicit authorization |
| Q01 | Independent test oracles and artifact verification | existing CI | map executed evidence to each requirement; fail if missing; no unsupported acceptance |
| Q02 | Physical device latency, thermal, resource/rotation | emulator and resource diagnostics | actual Xiaomi measurement, safe cancel/resume, no CI timing inference |

Release gate: no mandatory supported human decision silently lacks advice. Distinguish unsupported rules (not selectable) from a supported rule with an incomplete advisor (explicitly marked). Do not advertise complete financial optimization until settlement, assumptions and full-pulya utility are verified. B3/B4 are trick-estimate research, not calibrated bid probabilities. Independent Kaplun strategic cases and held-out comparisons remain separate from legal/integration checks.

## Consolidation P0-S / P1 implementation checkpoint
Raspas policy accepts only an acting hand and public current trick/led suit; this is a narrow F01 boundary correction, not completion of the full audit. Opponent post-pickup decisions now use the actor-local Search and a fixed provisional eight-world risk-first selector for new deals. Old saved deals retain the legacy policy through a persisted per-deal flag; no silent change of contract on restore. Both LIVE-BID cases are regression gates in strategy-audit. The search is cached by actor-local inputs, never the deal seed. Pending execution, upgrade/restore tests, export policy version, independent holdout comparisons, cold phone latency and financial utility. Other K01/K02/K05/K06/K07 and F01 obligations remain open.

## P0-G artifact identity and export checkpoint
On a9f8a76 native CI 47824953854 passed 49/49 tests, including the two LIVE-BID production-selector assertions; emulator run 47824953906 completed 25 instrumentation executions. This is not a full fairness or strategic acceptance result. The emulator workflow now measures the installed APK SHA-256 in each of five instrumentation invocations and must match the final downloadable file; only successful verification publishes preferans-lab-debug-apk, while the independent native workflow's build is explicitly compile-only. The settings smoke test checks actual visible revision text and native/Java revision equality. Terminal export identifies the active opponent contract policy. These new assertions and artifact publication require execution on the next revision. Initial seating, rendered hand labels, legacy migration and cold-search latency remain outstanding.
