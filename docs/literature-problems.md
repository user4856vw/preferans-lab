# Literature problems and reproducible position tests

For each supplied problem record source (author/title/edition/page/problem),
rules convention, objective (make a contract, minimize tricks, defeat a
misere, etc.), first hand and declarer, exact cards and already played
tricks, what the actor legally knows, expected answer and reasoning.
Use an ID independent of the answer. Preserve ambiguity: if an illustration
shows the actual deal but the player cannot see it, run both a full-information
oracle and a separate legitimate-information test. Do not supply hidden
cards as constraints to the latter. Keep published answers as annotations,
not solver inputs. Equivalent optimal cards are acceptable; record any
different but equally valid line. A score/trick-count match is not proof
that a particular human explanation or full line has been reproduced.

## CLI
Cards use suit S,H,D,C and rank A,K,Q,J,T,9,8,7. Seats 0..2 clockwise;
minus means an empty list. Current trick cards in chronological order
and NOT in the remaining hands. Mode M=misere, NT=no trump, or trump suit.
Generate validated tablebase assets first with build/packed-study endgames,
then export PREFERANS_ENDGAME_DIR="$PWD/endgames".

Example full-information synthetic fixture (not a published problem):
```sh
build/preferans-position dd M 0 0 SA,S7 SK,S8 SQ,S9 - 100
```
For each legal move, reports future declarer tricks and whether optimal.
Compare legacy uncached solving and integrated engine; independent exhaustive
check for <=4 cards per seat. Timing distinguishes reference, root-cache-cold
(the internal TT can be warm), and repeated root-cache-warm. Initialization
and tablebase generation/loading outside timed region; run fresh processes
for truly cold process timing. Do not multiply cached timing by sample count
to estimate real play. For a meaningful latency distribution on Xiaomi,
measure repeated complete decisions at 8,32,128 worlds, report median/p95
and worst case, with device temperature and build identifier.

Example information-set fixture:
```sh
build/preferans-position info M 0 0 0 SA,S7 SK,S8,SQ,S9 2,2,2 - - - - 0 32 42
```
Arguments: mode, leader, declarer, observer, own cards, unseen cards
(including unknown dead cards if applicable), three remaining hand counts,
three forbidden-card masks as card lists, current trick, completed declarer
tricks, budget, seed. Reports feasible support, exact enumeration if it fits
budget, recommendations for voting/mean/zero, trick histograms, actual
denominator and elapsed time. All hypotheses have equal probability here.
This is exact integration of DD values when enumerated, not an exact solution
of imperfect information. For stochastic cases test several predeclared seeds,
budgets and relevant opponent-model assumptions. Avoid hand-picked seeds.

Corpus intake can begin with photos/pages from the user's library. Retype
only the problem data needed, confirm unclear ranks/suits rather than guessing,
and compare engine output against the independently recorded published solution.
No library-specific fixtures are claimed until supplied and checked.
