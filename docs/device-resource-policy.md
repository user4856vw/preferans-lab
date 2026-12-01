# Portable resource-aware solver scheduling

No manufacturer or model whitelist. The Xiaomi 13 Pro is only one device
for subsequent physical measurements. Android API level, available ABI,
Runtime.availableProcessors(), native sched_getaffinity(), ActivityManager
memory information, actual sizeof native hash buckets, PowerManager power
saving, thermal status (API 29+) and 10-second thermal headroom forecast
(API 30+) are collected at runtime. Unsupported calls/NaN are not interpreted
as a cold device. Battery temperature is reported separately, not used as
a CPU temperature. No root, private sensor paths, forced CPU affinity,
manufacturer SDK, telemetry upload or external service. Diagnostic dialog
"Устройство и нагрузка" displays the local snapshot. Headroom is cached
for at least 10 seconds, as required by the Android API.

The per-instance hash allocation is derived from sizeof(Hash) and the
same SMALL_HASH_BITS constant as the constructor. The current layout is
88 bytes per bucket * 2^19 = 44 MiB. Other allocations (root caches, stacks,
shared immutable assets, VM, UI, allocator overhead) are not included.
Memory budget is explicitly a TT-only upper bound, not a safe allocation
guarantee. CPU budget leaves one logical CPU worth of scheduling capacity,
without forcing a core affinity. It is not a measurement of performance
or a guarantee of CPU availability. Device memory conditions can change.

WorkerLimits is a pure policy with tests for absent sensors, restricted
affinity, low memory, power saver, moderate and severe thermal status.
The cap is min(CPU budget, memory budget, empirically verified workers,
user cap), with minimum 1 for manual work. Unknown sensor readings,
power saver and moderate thermal status limit to serial execution.
Auto play stops at the next decision boundary when system reports low
memory, severe thermal status or a finite headroom forecast >=1.0.
No thermal shutdown prediction guarantee; in-flight native calls are
not forcibly interrupted. Unknown sensors alone do not stop serial Auto.
The competitive and training Auto paths both use this check.
For now verified/user cap are both 1: the only validated in-process
worker count. This is capability discovery and safety infrastructure,
not yet a concurrent solver. Linux process workers unchanged.

## Before activating parallel search

1. Audit all vendor mutable static variables, initialization and lifetime;
   existing global mutex and single Preferans instance serialize searches.
   Do not merely enlarge Java executor. Private per-worker solver and TT,
   immutable shared tables, race-free diagnostics; verify memory accounting.
2. Generate sampled worlds once in stable order on one thread, deduplicate
   globally while retaining draw multiplicities. Parallelize whole-world
   evaluations, not random stream or strategic policy. Reduce integer
   histograms/votes in a deterministic order, preserve tie-breaks.
3. Differential test 1/2/4 workers against serial, all objectives and
   partial tricks; verify full move values and final seeded decisions.
   Stress mixed contexts, table installation, cancellation, destruction,
   allocation failures. Run thread sanitizer on supported Linux targets.
4. Opt-in short calibration on each device, same worlds and budget for all
   worker counts, rotating treatment order; report median/p95, CPU time,
   peak memory, sustained throughput, temperature/thermal status and
   UI responsiveness. No aggressive synthetic thermal stress or automatic
   overnight benchmark. Do not extrapolate emulator timings to real phones.
5. Choose smallest measured worker count meeting the desired latency,
   constrained by measured per-worker memory, power state and thermal
   signals. Use hysteresis/recovery dwell before increasing workers.
   Respect user cap. Fall back safely on low memory/unknown sensors or
   insufficient evidence. Invalidate calibration on native build or OS
   changes and recheck when actual game latency drifts.
6. Android scheduler chooses cores; consider ADPF performance hints only
   after actual measurement, with API checks. No pinned big-core threads,
   model-specific thermal thresholds or temperature estimates.

References:
https://developer.android.com/games/optimize/adpf/thermal
https://developer.android.com/reference/android/os/PowerManager
https://developer.android.com/android-performance-analyzer/analyze/thread-sched
