# Playable research increment 0.2

Contract card play, not a complete Preferans rules engine. Synthetic post-discard hands, fixed declarer at seat 1, no auction, talon UI, whist settlement, pass-out, or pool scoring. Closed training uses secret random deal seed and independent analysis seed; open mode is explicitly perfect information. Branches are in-memory. Auto is a foreground run, stop at next decision; no process-death checkpoint. Results are local aggregate counters, not a decision archive.

## Shared policy
For each legal card evaluate the same sampled worlds. Count optimal votes and zero total tricks, average total tricks. For misère declarer prefer zero count while no trick has been taken; break ties by lower mean. Once failed, minimize mean. Defenders retain voting in Android. The experimental driver can vary all other seats' policy and sample budget. Ordinary contracts retain voting. Scores are DD continuation estimates, not calibrated true probabilities. Source: src/training.cpp; fixed information-set boundary in training_information. Existing selected-hand and tactical studies retained.

## New strong-opponent pilot
Pool 16/64, tested budgets 32/128, opponent budgets 8/32/128, opponent vote/zero, two shards of 108 deals. Each pool/shard uses the same seed across configurations. 216 starting deals per pool; pilot only, not a conclusive replication. Raw paired outcomes and JSON summaries retained. Defender runs test one defender against two other players using the specified baseline (not a coordinated defender team experiment). The summary compares declarer outcomes; identity verified before aggregation. No post-selection by outcome.

## Acceptance
Native CTest includes information boundary, tactical and strong-opponent CLI smoke tests. CI builds APK. UI on-device test still required. Network unavailable. Full localization/skin editor, full rules/scoring, durable branch and autoplay checkpoint/export remain outstanding.
