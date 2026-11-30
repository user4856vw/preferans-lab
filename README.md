# Preferans Lab — 0.1.1

An experimental GPLv2 Preferans-only double-dummy and imperfect-information research engine, based on the Preferans portion of Alexey Slovesnov's Bridge Studio 5.3. No SmartPref APK, decompiled proprietary code or Bridge search engine is included. Android arm64 and native headless runs share the same C++20 engine.

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/preferans-lab -h
./build/preferans-lab benchmark --deals 10 --samples 8 --cards 3 --seed 2026 --trump nt
```

Benchmark options (see `benchmark -h`): `-d/--deals`, `-n/--samples`, `-c/--cards` (1–10), `-s/--seed`, `-t/--trump` (spades, hearts, diamonds, clubs, nt; numeric aliases 0–4), `-m/--misere` (flag, requires NT). Defaults: 10 deals, 8 samples, 3 cards, seed 2026, no-trump, ordinary contract. Legacy positional syntax remains supported. Output is JSON. Run with small endgames first; full hands can be much slower. Each deal is replayed with each seat as the experimental player, opponents always using voting. Baseline uses counts of optimal moves (all tied optimal cards get a vote); treatment uses the same sampling scheme and chooses mean signed declarer tricks. Both break ties by lowest card ID. Seeds are matched between paired runs, but different actions lead to different later information sets. Results cluster the paired differences by independently drawn deal, not seat runs. This is not a replica of SmartPref voting, an actual scoring model, or a full Preferans tournament.

The synthetic endgame universe (cards in play) is public by construction; full ten-card synthetic deals now include both unknown discards in the information set. Short endgames retain a public synthetic card universe. No full bidding, actual scoring, pass-out, opponent behavioural modelling, adaptive stopping, or real-play history reconstruction yet. The defensive objective is cooperative minimax against the declarer, not independent whister utility. The exhaustive solver shares the rule implementation with the optimized adapter, so rule correctness also needs external fixtures. No claim of superiority.

## Android

`gradle :app:assembleDebug` using JDK 17, Gradle 8.9, Android SDK 35, NDK 27.2.12479018, CMake 3.22.1. The application is an offline benchmark console (not a playable UI yet). It runs in a worker thread while the screen stays on, and supports copying JSON. No background service or interruption/resume yet. Android binaries are not locally validated. Debug APK signing on hosted runners is temporary; separate builds may require uninstalling the previous debug APK unless a stable key is configured later.

GitHub Actions runs tests, uploads the Linux executable and benchmark JSON, and builds an APK automatically on pushes/PRs. The same workflow exposes manual dispatch with configurable benchmark inputs. No secrets are required. The source archive includes `.github/workflows/build.yml` (keep hidden files when importing).

## Provenance and changes

Upstream: [Bridge Studio 5.3](https://sourceforge.net/projects/bridge-studio/), GPLv2, source archive `bridge-source53.zip`, SHA256 `d602a341495a78181950c25443bc50dd82d80b6fe5d38bf1dda4f4ea07c7e3d3`. Original copyright notices preserved. Only Preferans and supporting solver files included. `Permutations.h` is a local minimal implementation of the required enumeration API, not the original UI dependency. `src/orders.cpp` preserves the upstream move-ordering defaults (search ordering, not strategy). Modified upstream files: `Preferans.h` scopes `#pragma pack` to hash structures; `psolve.h` preserves the pre-search table card count (final-trick calculation overwrites local state otherwise). Both modifications dated 2026-11-30. GPLv2 license text is included. Bridge-specific engine `Bridge.cpp` is excluded. No SmartPref data or implementation distributed.

## Numerical policy

Game constants derive from the deck and player count; no bidding-strength thresholds. Benchmark sample counts/seeds are explicit experiment parameters, not inferred strategic thresholds. The compact upstream hash allocation is chosen for mobile and logically cleared per solve by generation tags for isolation; solver calls are serialized to protect static mutable state. Hash entries now verify all four full suit codes and leading player; generation wrap clears bucket tags. These performance and key-identity changes still require large-scale regression testing. The sampler uses exact combinatorial completion counts rather than rejection or arbitrary preferences. All admissible allocations receive equal probability under the deliberately neutral model. UI input bounds are resource-safety limits, not game strategy. Statistical sanity check is a deterministic seed smoke test, not a proof of uniformity.

## Roadmap

External rule fixtures and larger differential tests; real scoring and bidding; independent whister objectives; uncertainty and adaptive sampling; calibrated bidding/play likelihoods; full game UI and background benchmark runs; information-set search. Preserve a clean benchmark baseline before introducing strategic changes.

## Large paired campaign

The separate `scale.yml` workflow runs once when that workflow is introduced/edited and can be dispatched manually. Defaults: six contract configurations × four synthetic endgame sizes (3–6 cards) × 83,334 independently generated deals = 2,000,016 deals, plus six ten-card pilots of 100 deals each. Eight hypothetical samples per non-forced decision, fixed distinct seeds, rotated seats and paired comparisons. Full-hand pilots are not actual full Preferans matches: no bidding, scoring or pass-out; discard identities are hidden. The primary metric is signed declarer-trick delta with deal-cluster standard error; stratified results are retained. The campaign is an exploratory stress test of two policies, not proof of superior play. Locally the cache/forced-move changes passed the existing 3,600 differential comparisons and ten CTest suites; the remote large run is not yet verified.

## Dedicated misère study

```sh
./build/preferans-misere -h
./build/preferans-misere -d 1000 -n 32 -o 8 -c 6 -s 202611302 --csv paired.csv
```

The experimental driver compares voting, mean tricks and lexicographic zero-trick probability then mean tricks, reverting to mean tricks once the declarer has taken a trick. It evaluates all legal moves on shared sampled worlds. All non-tested players use voting with fixed 8 samples by default. Each deal is replayed with each seat tested; declarer and the mean of both defender outcomes are reported separately. Positive paired deltas favor the tested policy; raw zero rate is always declarer success. Initial DD-zero feasibility is an offline analysis stratum, never exposed to the policy. Same seeds across sample budgets permit paired comparisons; distinct seeds across card counts. Raw CSV preserves all outcomes. These are randomly dealt closed-information positions, not actual bid-selected misère hands, not full scoring, and not a direct SmartPref comparison. Neither DD-zero feasibility nor its absence predicts actual success with certainty under imperfect information.

The `misere.yml` workflow uses six card counts (4, 6, 7, 8, 9, 10), three tested-player sample budgets (8, 32, 128), fixed opponent budget 8, and fresh seeds. Large full-hand positions are deliberately small feasibility/runtime pilots, not powered comparisons. Zero-trick rate is a distinct metric rather than a claim about actual Preferans score. No production policy changes.

## Long-hand misère campaign

`misere-long.yml` is separate from the initial study and runs on introduction or manual dispatch. Default: 20 shards of 108 deals at each of 8, 9, and 10 cards per player; 8, 32, and 128 tested-player samples, opponents fixed at 8. This yields 6,480 independently generated starting deals (2,160 per hand size), 19,440 deal-budget combinations and 174,960 simulated plays. Every shard is balanced over the nine leader/declarer combinations. Raw CSV now contains all three hand masks for offline replay and exact matching across budgets; these masks are not passed to policy selection. Summary recomputes role-specific paired statistics from raw deal-level observations, reports DD-zero feasibility groups and paired sample-budget effects, and checks matching deals. Nominal confidence intervals are exploratory; no production policy changes. Random closed-information starting hands are not bid-selected misère hands, so even this larger test may have few realistic successful contracts. Manual dispatch permits additional fresh-seed campaigns or larger shards; runtime scales with deals and sampling.

## Selected misère and tactical regression suite

`preferans-misere --cards 10 --selection-pool 16 --deals 100 --samples 32 --opponents 8 --csv selected.csv` runs the visible-hand-only prebid and discard experiment. Pool 1 is the random prebid control; 16 and 64 are enriched cohorts. See [methodology and fixed tactical fixtures](docs/misere-populations.md). The independent `misere-selected.yml` workflow compares 8/32/128 hypotheses on the same deals, with role-specific paired statistics and raw card identities. The tactical fixtures also run in normal CTest. No production strategy changes.
