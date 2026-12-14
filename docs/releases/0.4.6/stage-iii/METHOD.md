# Paired card-play experiments

## WP5 · Policy contract

| Policy ID | Merit for a legal move | Scope |
|---|---|---|
| `voting@1` | Count worlds in which the move has the actor-optimal double-dummy value. Every tied optimum gets a vote. | Ordinary card play, including no-trump, and misère |
| `expected-tricks@1` | Maximize mean declarer tricks when the actor benefits from more. Minimize it when the actor benefits from fewer. | Same |

Both use the same legal rows and choose the lowest card ID among equal merits. These two revisions have fixed parameters. The maximum worlds per decision and sampling revision are experiment parameters. Neither selectable policy implements financial utility, bidding or a separate misère probability objective. Existing production decision calls, including the production misère policy, use their existing paths.

The runner retains the actual position for legal play and final recording. The evaluator receives the current actor's hand, current table, declarer and contract, publicly inferable remaining hand sizes, and public void constraints. The unused cards of a generated short deal define a known deck universe. The two unused full-deal cards are unknown to all seats under this synthetic post-discard experiment. The evaluator sees the analysis substream and the public trick count. It receives no deal seed or concealed allocation. The policy operates on the resulting legal estimates. Completed experiments disclose their deck only through the paired archive or an explicitly marked hindsight training view.

## WP6 · Pairing and measurement

Each independent deal supplies three seat comparisons. A and B run separately from the same initial distribution, first leader and declarer at each seat. Their opponents have the same configured policy in both arms. Every action index consumes one key from the matched seat substream, including forced moves. After a difference, the public observations can differ even when the keys agree. The experiment is a comparison against fixed opponents. Nine successive deals cover all first-leader and declarer combinations.

`separate-streams@1` drives a Fisher–Yates deal shuffle from the entered 64-bit seed. A separately initialized MT19937-64 stream receives the SplitMix64 transform of that seed and emits seat keys in deal and seat order. Each arm uses a new MT19937-64 initialized with its seat key. `legacy-interleaved@1` preserves the old `std::shuffle` and interleaved seat-key sequence, and `legacy-replacement@1` preserves the previous weighted allocation draw, including duplicates. The historical standard-library random-distribution implementation is part of that reproducibility scope. Worker assignment and UI scheduling do not contribute random input. The app runs one background worker. The Linux native regression also checks fixed indexed outputs under one and two workers.

Let `t` be declarer tricks. Signed utility is `+t` for an ordinary declarer or a misère defender and `−t` for an ordinary defender or a misère declarer. Each comparison is signed `B−A`. The estimated mean is the mean of the three-comparison means across completed deals. Wins, ties and losses count seat comparisons. Different lines can have the same outcome. The clustered SE is the sample standard deviation of independent deal means divided by the square root of the number of completed deals. The displayed interval is `mean ± 1.959963984540054 × SE`, a descriptive normal approximation that is unreliable at small counts or under selective incompletion. SE and interval are null below two completed deals. The summary describes completed deals, with failed and censored counts reported separately.

The current UI shows run status, policy identities, configuration, workload, results, resources and a cursor for each seat's first difference. The JSON manifest and CSV summary can be copied. Each pair can be exported as a versioned JSON file via the existing SAF publisher. An imported file checks its digest, config, card partition, replay legality, seat and result, and recorded policy choice before entering an isolated open hindsight position. The archive retains all six lines and per-turn numerators, votes, zero counts, feasible support, sample counts and analysis seeds. For each move row the array is `[card, total_declarer_tricks, optimal_votes, zero_trick_count]`. Divide the total by `denominator` for the mean. Recorded histories and decision rows remain app-private until explicitly exported. The digest checks file integrity. Imported estimates remain source claims, with independent exact verification available for the tested small fixture.

The background worker publishes a deal only after all six arms finish. It checks cancellation and the time limit between sampled evaluations and actions. One already running double-dummy calculation may finish before the check. The experiment records completed deals after a stop, deadline, resource event or failure. Each completed deal and the manifest are written with `AtomicFile`. A new process can recover a committed tail record and marks the run interrupted. The displayed limits are one worker, a 30-minute cooperative deadline, a 256 MiB data cap and 16 MiB free storage reserve. The execution can legitimately stop partway through a large configuration. Automatic multi-run resume and batch experiments remain later work.

## WP7 · Uniform sampling

`PreparedSampler` gives the number of feasible assignments `N` under the actor's current public constraints, including unknown discards and nonuniform remaining hand sizes during a trick. A zero support fails. A forced move consumes its decision key with an empty evaluation denominator. At a strategic decision, `N ≤ K` visits every rank from zero to `N−1` once. For `N > K`, Floyd's algorithm picks a `K`-element subset of ranks. At step `j` a uniform draw in `[0,j]` is inserted, or `j` is inserted if that draw was already selected. Rejection below `2^64 mod (j+1)` removes modulo bias. The selected ranks are sorted for stable iteration. Space depends on `K`, with no allocation of the full support. The same visited positions evaluate every legal move. Actual `denominator`, `unique`, `duplicates`, `support` and the method are stored and shown at a divergence.

The independent Python oracle separately reconstructs legal plays and void constraints, enumerates allocations and uses a recursive minimax on two-card experiments in an ordinary contract and misère. The native tests also check 2, 6, 20 and 70 assignments, unequal hand sizes, unknown discard with a void, supports around the budget, actor-local invariance, and a 3,000-seed inclusion sanity check. Exact enumeration is exact only under this information model and its double-dummy objective.

## Staged parity and device scope

| Existing behavior | Stage III local comparison |
|---|---|
| Fixed benchmark with voting A, expected-tricks B, voting opponents | Byte-for-byte benchmark JSON on four checkpoint inputs, including misère and a full deal. Separate JNI parity checks the traced historical mode against the retained benchmark. |
| Seed, deal and seat identity | A/A identical lines and outcomes, matching substreams at every action index, indexed one/two-worker check and seat rotation coverage. |
| Raw JSON and clipboard | Existing console remains available. The new screen has JSON/CSV clipboard, a per-pair SAF route and tested playback of the recorded history in Учебный стол. |
| Resource and auto controls | Existing diagnostics, automated multi-deal entry and training routes remain available. Stage III uses a serial cancellable experiment worker. |

The device gates remain WP11. Verify Russian labels and layout on representative Android screens, pause/cancel and rotation with real solver activity, selected-folder export/import and atomic publisher behavior against a real document provider, interrupted-process recovery, and experimental records across the authorized signed in-place upgrade. Existing Stage I/II and predecessor migration/release gates also remain in force.
