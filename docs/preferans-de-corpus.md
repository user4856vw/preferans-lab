# preferans.de corpus — 72 source entries

Source index: https://preferans.de/etude ; each numbered entry is
https://preferans.de/NNN (zero-padded). Primary diagrams and discussions
inspected 2026-12-01. No copied images or long quoted solutions.

## Inventory and evidence level

* 60 entries with a transcribed fixed position (001–011, 013, 015–020,
  022–032, 035–039, 042–043, 045–052, 054–066, 068–071).
* Four 12-card entries (040, 041, 067, 072) with every pair of discarded
  cards evaluated separately, 66 each.
* Two constructive witnesses (014, 021), explicitly not original full
  diagrams. Witness 014 is a constructed orientation of the forum solution;
  witness 021 is a constructed deal consistent with the stated hand.
* Six exceptions, all catalogued below, not silently counted as solved.

The data file contains 69 rows, including extra starting situations:
013 expands to five modes; 048_alt handles conflicting lead descriptions;
022_before tests the choice before South's play; 005_South reproduces the
Lesnoy Othello variant with South rather than East leading. Thus 69 fixed
root evaluations plus 4 discard-enumeration cases. These are 66 distinct
numbered entries, not 73 independent observations. 016 and 045 are the
same position under rank/seat ordering, and 005_South is a lead variant.
The first four earlier standalone fixtures remain separate tests.

## Format

preferans-de.psv: id|mode|declarer|leader|seat0 cards|seat1 cards|seat2 cards|played prefix.
Modes S H D C N (no trump), M (misere), * (all 5 ordinary modes).
Seats are W,E,S except 002,011,016,027,029,045–052,054–072 where W,N,E.
The prefix starts at the stated leader; use the engine's legal play.
All values are total declarer tricks including prefix. A misere defender
maximizes, a misere declarer minimizes. Ordinary objectives reversed.
Reference file pairs legal cards with exact native v0.1.1 move values,
or trick totals with counts for the four discard cases. No timing is used
as an assertion. These are reference regression expectations, not a proof
that the solver or every transcribed source assertion is correct.
The current corpus runner checks uncached and integrated results, optionally
with verified packed assets. 001 additionally checked with exhaustive
recursion. Discards compare every individual allocation between solvers
and aggregate against the old reference histogram.

Source nuances: 020 prefix DT; 022 D9 D7; 035 prefix S7 (evaluated actor
is East, not yet South's subsequent response); 066 H9 inferred by
exhaustion of the other seven heart ranks from a glare-obscured diagram.
048 has two incompatible lead descriptions, so evaluate both. Preserve
these assumptions when reviewing. 014w discards SK SQ; 021w dead DT D8.
013's five mode values are double-dummy diagnostics, not bidding advice.

## Remaining six

| ID | Source question / observed hand | What is missing |
|---|---|---|
| 012 | SA SK SQ SJ ST HA HQ HT CA DA; first hand, guaranteed contract | Prove worst-case result over all deals and defensive visibility; forum distinguishes open defence and a conditional choice of retaining a trump. |
| 024 | SA SK SQ SJ DA DQ D7 CA CQ C7 HA HQ; select discard and contract | Forum proposes D7 C7, eight spades with exposed defence. Need universal allocation and policy quantifiers, not a single lucky layout. |
| 033 | SK DA DT D9 D7 CK C7 HQ H9 H7; raspasovka | Three independent utilities, not a two-team minimax contract. |
| 034 | SA ST S8 S7 DA D8 CK HJ versus SA SQ ST S8 S7 D8 CK HJ; raspasovka | Partial holdings and independent utilities; preserve question as a separate exercise. |
| 044 | Obscured primary diagram | Several card ranks not reliably recoverable; request clearer image rather than fabricate layout. |
| 053 | CT CQ CK HT HJ S9 SK D7 D8 DJ; talon H8 HK; West bid 6NT, East 7S | Bidding/discard posterior model required; no unique full-information layout supplied. |

## Selected discrepancies / review queue

009: transcribed position returns four declarer tricks for every opening
lead; forum discusses five. Recheck diagram, roles and complete strategy
before alleging an error. 026: optimal defenders limit South to six,
not five as in the initial proposed goal; later discussion also notes six.
055: defenders hold declarer to five, not four requested; forum disputes
the original claim. 040: 5 of 66 fixed discards permit seven declarer tricks.
041: all fixed discards allow at most six. For 067 and 072 all fixed
discards have at least two unavoidable penalty tricks. These are
per-world double-dummy values. A policy that does not observe the
discard has to work with one consistent information-set strategy;
success in every revealed world does not prove that such a policy exists.
No blanket assertion that every source problem has been solved.

## Reproduce

Build literature-corpus and packed-study in Release. Run:
    build/literature-corpus tests/literature/preferans-de.psv tests/literature/preferans-de-reference.psv
    build/packed-study endgames
    PREFERANS_ENDGAME_DIR="$PWD/endgames" build/literature-corpus tests/literature/preferans-de.psv tests/literature/preferans-de-reference.psv 11

Reference measurements used older v0.1.1 on Linux, 11 evaluations after
initialization, not phone performance. Current benchmark resets root and
internal context between repetitions; prints median and max (not p95
from only 11 repetitions). Asset generation/loading and reset are outside
timing. Retain all factual source data, source uncertainty, variant
conditions and independent expected results rather than tuning the solver
to agree with forum answers.
