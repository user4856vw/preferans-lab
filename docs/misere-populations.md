# Misère test populations

## Selection experiment (not a calibrated human bidding model)
The random-pool size is an experimental parameter, not a strategic threshold. Each
candidate is an independently uniformly drawn ten-card holding. The rank-gap
score sums, for every held card, the number of lower cards of its suit outside
the holding. Use the first minimum-score candidate. Only after selecting that
holding do we shuffle its 22-card complement, draw the talon, and allocate the
opponents' hands. After seeing the talon, minimize the same score over all 66
possible discards, counting only possible opponent cards as gaps. Choose
uniformly among tied discards. Actual concealed allocations cannot affect the
selection or discard choice. Pool 1 is the unselected prebid control with
the same discard mechanism. Pools 16 and 64 are independent enriched cohorts,
not observed human bidding frequencies or calibrated skill levels. No auction
competition is simulated.

The selected study uses closed-card play: talon public, discard private to
declarer. Public talon cards cannot belong to either defender. Declarer knows
their own discard; defenders infer it from allowed assignments. Opponents use
the same fixed voting policy as in earlier studies. Traditional open-defence
misère with the timing of exposure and coordinated play needs its own study.
The original random population is unchanged when the selection option is absent.

Use fresh seeds and same actual deals across budgets. Export full prebid, talon,
discard, and post-discard hands for offline verification. Do not select or drop
deals based on perfect-information feasibility or treatment outcome.

## Tactical fixtures
Card arrangements in the exit-removal, train, Kovalevskaya and Lasker cases
are factual card layouts from [How to catch a misère in Preferans](https://pro.smartpref.pro/knowledge/kak-lovit-mizer)
(accessed 2026-11-30). No article text or proprietary game code copied. The source
demonstrates catches in the full historical layouts; the exact optimal totals
1 and 2 are our current solver regression snapshots, not independently proven
full-deal minimax values. The short positions have a second independently
implemented exhaustive recursion checking both legal play and trick winner,
with all suit permutations and cyclic seat rotations.

An original three-card concealed-world counterexample has declarer 9S QH 7D,
unseen AH 8H 9D QC TC 9C, declarer leads. All 20 equal-capacity allocations:
18 have a double-dummy zero-trick solution. Exact counts by lead 9S/QH/7D:
zero outcomes 0/12/12; sums of tricks 48/20/16; optimal-move votes 0/14/12.
Two of the individually solvable worlds require different leads. The optimistic
90% per-world feasibility is not a realizable guaranteed success rate; even
the best fixed first move reaches at most 60% under worst-case perfect-information
defence and optimistic perfect-information declarer continuation. Actual weaker
defence may allow more successes. This is a first-move information-set gap,
not a demonstrated deeper continuation strategy-fusion trap.

The fixtures are fixed correctness tests, not policy tuning data. Do not
adjust thresholds or weights to maximize fixture score. Add separate fresh
challenge positions for policy validation.
