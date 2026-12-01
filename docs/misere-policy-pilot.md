# Misere scoring, exact worlds, bidding and inference pilot

## Scoring and objective
For a completed misere with k declarer tricks, the isolated contract writes
10 pool points if k=0, otherwise k times the mountain penalty. There are no
whists for misere. Sochi/Rostov penalty=10; Leningrad penalty=20.
Sources: https://pref-game.ru/rules_sochi.htm ;
https://preferans.games/leningrad/rules/ ;
https://www.gambler.ru/Preferans_rostov ;
https://pro.smartpref.pro/en/knowledge/scores-rec .

Under a linear pool-minus-mountain contract utility (NOT complete session
settlement), the declarer maximizes 10 P(k=0) - p E[k], where p is the
convention-specific penalty. The defenders minimize it. All game values
remain monotone in tricks in each fully specified world, so the existing
double-dummy solver and tablebases remain valid. Risk preference arises
across worlds. Histograms are integer counts, so comparison uses exact
integer sums; equal scores use mean tricks and then stable card order.
The old vote, mean, zero policies are retained. Score policies are research
only; no automatic change to Android playing policy.

## Exact support
PreparedSampler's completion DP defines a bijection from integer ranks
0..world_count-1 to feasible allocations. At each unseen card, allocate
to the first other seat, the second, or dead cards by the corresponding
suffix counts. Subtract previous branch lengths. No random draw.
If support=1, fixed-budget estimates are reproduced with multiplicity n,
without repeated draws, map lookups or aggregation. This is production
safe and does not change the sample denominator or seeded decisions.
The experimental exact-small policy enumerates if support <= existing
budget (no more solves than nominal budget), otherwise retains sampling.
Return actual denominator, and distinguish exact-vs-sampled estimates.
This changes decisions relative to finite Monte Carlo, so benchmark before
activation. Exact means exact integration of double-dummy values over the
specified uniform information set, NOT a solution of imperfect-information
strategy fusion.

## Bidding/discard inference
Synthetic selection draws pool independent uniform prebid hands and chooses
the lowest rank-gap score (first tie). Compute the exact rank-gap histogram
by convolution over all 256 suit subsets, tracking hand size and gap.
For uniform candidate score G, selected holding prior relative to uniform
is [P(G>=g)^pool - P(G>g)^pool] / P(G=g).
This follows from the minimum order statistic and conditional uniformity
within ties. Use stable log1p/expm1. Reconstruct the hypothetical prebid
holding as (remaining declarer cards + publicly played declarer cards +
hypothetical dead cards) minus public talon. For the actual synthetic
discard policy, enumerate the 66 possible discards from the twelve-card
holding: probability is 1/tied optimum count if optimal, zero otherwise.
Multiply by the selected-holding prior. No actual concealed card mask is
passed to inference; these are sampled/enumerated hypotheses. This is a
correct prior for our generator, not evidence that humans bid this way.

## Play inference (deliberately simple behavioral hypothesis)
Reconstruct the initial hypothetical post-discard hands using publicly
played card/seat pairs. Under a uniform-legal-action opponent model,
the likelihood of an observed legal card is 1/number of legal cards.
Multiply across the observed actions of other players; impossible actions
get zero. This uses public actions beyond hard void constraints, but the
actual agents use PIMC and are NOT uniform. It is an intentionally
misspecified baseline, not a claim of calibrated opponent knowledge.
Compare bid-only and bid+play models against uniform exact/sampled control.
Weight the score estimates using self-normalized importance weights;
enumerate where support fits the budget. Log effective sample size
(sum w)^2/sum(w^2), zero-weight fallback and latency. If all weights vanish,
use the uniform score estimator. Small ESS or adverse held-out results
are grounds to reject the inference method, not to tune until it wins.

## Campaign and calibration
Fresh independent seeds, 108 deals per shard, 2 shards for each pool
1,16,64, closed/open, fixed opponent vote/zero at 32 samples, tested 32.
Same deals and per-seat decision seeds across every matched configuration.
Seven tested variants (vote, zero, Sochi, Leningrad, exact Sochi,
bid/discard weighted Sochi, bid+play weighted Sochi), every tested seat.
648 independent starting deals; 54,432 simulated contracts. Deal-level
paired uncertainty, defenders averaged within deal; do not treat repeats
as independent. Report zero rates, both convention score deltas, exact
counts, ESS, fallback, timings. Pilot only. For calibration, pool 1 is the
uniform candidate population: fit decreasing isotonic success probability
and Sochi expected score vs rank gap on shard 0; assess on independent
shard 1 (Brier and constant baseline, positive-score acceptance vs bidding
all). Abstaining assigned zero incremental utility as a declared research
baseline, not a real auction alternative. The other pools are stress cases,
not independent extra observations for the pool-1 model. No real bidding
or optimal comparison to ordinary contracts, position effects or full
session settlement. A production bidder requires those additional tests,
more independent deals and credible human/opponent model validation.

## Acceptance and failure modes
- Unique support and exact enumeration are seed-independent; verify small
  support counts, constraints, partial tricks, histograms, score tradeoffs,
  legal public history and synthetic-model positivity.
- Keep the closed declarer zero policy and existing defender policy pending
  empirical score results. Do not select based on zero rate alone.
- Avoid strategy fusion, hidden-card leakage, prior misspecification,
  collapsed importance weights, fitted-model data leakage, and confusing
  synthetic bid selection with human calibration.
- No adaptive sampling, no mobile worker threads in this increment.
- GUI verification and separate-instance Android concurrency experiments
  follow, including correctness, p50/p95 latency, memory and thermal tests.
