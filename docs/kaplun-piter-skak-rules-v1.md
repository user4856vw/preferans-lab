# Kaplun rule kernel v1 — Ленинградка / Питер / Жёсткий Питер / Питерский скак
Primary source: user photographs of Kaplun pp. 52–62, supplied 2026-12-06. Page numbers refer to print pages. This is a standalone research/implementation kernel, NOT a playable new convention. Existing GUI branch bdb397c remains unchanged.

## Source requirements
- p52: pool 2/4/6/8/10, whist trick 4/8/12/16/20, declarer undertrick same as whist price, whister undertrick half; misere +10 pool or 20 mountain per trick.
- p53: Leningradka price 2/4/6 capped; successful six exits (higher interpreted inclusively). Piter same progression, successful played seven or higher exits. Unwhisted awards and misere do not exit. Historical literal-seven bug: played 8 clubs following auction at seven must exit just like 7 hearts. Configurable house rule for failure exit.
- p54: Hard Piter 2/4/8 capped, seven from price four, eight from price eight. Zero-trick price-six maximum gains +240 (four) and +280 (three).
- pp57–59: Skak exactly four semesters; first forced passout price two, then price four or bidding from seven. Four financial participants, three active hands; rotating first dealer per semester independent of prior final dealer. Failed ordinary contract doubles whist credits (not mountain); 6 down one each defender 28, dealer 8; 7 down two each 72, dealer 32. Failed misere or failed nine/ten actually overcalling misere establishes next passout price 2/4/6 by undertricks (one/two/three+), optional bidding from seven. Store actual overcall fact from auction, not merely final level. First threshold crossing fixes pool prize; while still in passout state defer closure. At closure mountain minimum wins; 300/200 default per opponent; separate winners +700/+300/-500/-500; duplet +1500/-500/-500/-500. Reset pool and mountain, retain whists.
- pp60–62: aggregate four semester pool/mountain separately, then overall maxima/minima prizes, then normal settlement. Two-way tied prizes divide amount across winners against nonwinners. Page 62 reconstructed aggregate pools 64/44/30/58, mountains 142/216/92/190, net whists 2200/-1332/-240/-628, final +2680/-1992/+60/-748. This tests final arithmetic, not transcription of individual ledger entries. Page 60 first-semester net figures 550/466/-678/-338 remain an independent reconstruction task.

## Explicit inferred defaults authorized for configuration
| Topic | Default | Configurable alternative / boundary |
|---|---|---|
| Zero tricks | credit price in pool, including dealer | mountain reduction at 2:1 then residual pool; dealer credit off |
| Dealer undertrick consolation | ordinary stake × undertricks; doubled in Skak | dealer credit off |
| Failed whist distribution | gentleman split for sole whister, individual when both whist | all-failed split; individual always |
| Exit | actually whisted, played, successful ordinary at/above floor | allow failure and/or unwhisted exit independently |
| Special failure while already in passes | replace next price with severity | retain maximum of existing and new price |
| Simultaneous first crossing | share first-crossing prize; immutable mask | clockwise first from next active seat |
| Three/four way ties | equal share of per-opponent amount against nonwinners; all tied no transfer | clockwise first from semester opening dealer (overall: first session dealer) |
| Prize fractional whists | exact twelfths internally (covers denominators 2/3/4) | no rounding; configurable rounding would require a separate named rule with tests |
| Three-player Skak | not enabled; source mentions possibility but not detail | defer until separately specified |
| Exceptional defence | not represented in deal summary | full controller required; do not silently substitute ordinary liability |
| Ordinary liability | norm 4/2/1, split 6/7, last active defender on both-whist 8+ | inferred inherited restricted profile; nine/ten checking, half/return/open, surrender remain separate |

Zero-credit fixture derivation with one zero and 10 tricks distributed to others: total mountain +60 and pool-equivalent -12 for zero actor. 4-player mean adjusted delta =12, net +240; 3-player mean =16, net +280. Does not determine uniquely the bookkeeping convention; pool and mountain credits are financially equivalent at final settlement but not equivalent for Skak prize races. Default pool credit is an explicit choice, not a claim of source certainty.

## Contract
`src/piter_rules.hpp` pure summary-level rule kernel. Validates participant count, actual dealer, legal final floor, compulsory passout, trick totals and dealer max two passout tricks, whister masks. A legally adjudicated summary is not a complete legal game; the future controller must derive the actual auction and play facts from public history. Stable participant IDs separate from active tactical hands. Exact rational whists; pool/mountain integers. Session validates before mutating; archives completed semesters, applies aggregate prizes once, rejects play after final settlement. `total()` is completed-semester ledger (with overall prizes once finished), `current()` is live semester including only local entries until closure. No file persistence, idempotent replay/event identity, legal card-level dealer/talon handling, full ordinary pool closure, config UI or bot/kibitzer integration yet. No arbitrary hidden deal passed to advisor.

Tests `tests/piter_rules.cpp`: literal source accounting constants, historical reset cases, progression, configured exits, zero-credit benchmarks, p58 whist examples, all special undertrick severities, all 15 prize winner masks with five bonus sizes, p62 settlement, synthetic four-semester run and simultaneous crossing, invalid input atomicity. Suite tests summaries, not complete deal reachability. Native CI pending. No new convention exposed until remaining controller, persistence, GUI and policy acceptance gates pass.
