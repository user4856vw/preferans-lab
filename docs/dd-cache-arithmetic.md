# DD-2/DD-3 controlled ablation
Base commit b37151842d7a589c5378947fe220897e80567773. No production flags changed. Compile-time opt-in experiments:
- PREF_DD_ARITH_REMOVE: replace the old rank deletion table with exact unsigned bit deletion; omit its allocation.
- PREF_DD_PACKED_HASH: four full 74-bit keys, flags and signed values, 64-byte aligned bucket; unchanged index function, bucket count, round-robin replacement, epochs and alpha-beta semantics.
- Four-way comparison on one runner, rotated order, three repeats, all six modes, depths 3/5/7/9/10, legal partial tricks. Verify all candidate values against unchanged path and independent exhaustive depth-3 reference. No packed endgame assets in this initial isolation run. Path 0 resets internal epoch for each child, path 1 production root cache + compatible reuse, path 2 repeated corpus with existing cache. Warm path may be dominated by wrapper/cache hits. CPU/time/RSS; PMU only if permitted.
- Combined sanitizer job. No claim about Android or actual phone performance. Subsequent independent corpus and actual packed-table workloads required before adoption. The 30% target refers to latency reduction, not throughput.
