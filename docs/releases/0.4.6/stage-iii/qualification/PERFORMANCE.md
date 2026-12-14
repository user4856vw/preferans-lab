# Stage III performance and cancellation

The measurements use a Linux x86-64 host with the processor quota, toolchain and environment recorded in [verification.json](verification.json). Each workload runs in a separate process with process identity, wall-clock and CPU records. Completed records contain actual world counts, legal decisions, solver invocations and cache hits. Peak RSS is measured by the worker and its supervisor. Completed-deal sizes are the serialized raw records before the small run-identity and digest envelope.

| Workload | Result | Worlds evaluated | Wall ms | CPU ms | ms/world | ms/strategic decision | Solver calls / hits | Peak MiB | Raw bytes |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| short-ordinary-16 | complete | 216 | 58.61 | 18.21 | 0.27132 | 1.6279 | 96 / 450 | 49.30 | 10,149 |
| short-ordinary-64 | complete | 2,688 | 10.29 | 10.27 | 0.00383 | 0.2451 | 386 / 1,712 | 49.30 | 13,979 |
| short-misere-256 | complete | 3,434 | 15.86 | 15.76 | 0.00462 | 0.3374 | 2,729 / 9,685 | 49.29 | 16,755 |
| short-misere-1024 | complete | 55,296 | 22.40 | 21.98 | 0.00041 | 0.4148 | 1,874 / 8,222 | 49.20 | 18,229 |
| full-spades-16 | complete | 2,090 | 386.88 | 250.55 | 0.18511 | 2.8871 | 4,103 / 4,493 | 49.31 | 37,592 |
| full-nt-64 | complete | 8,576 | 1977.55 | 1292.56 | 0.23059 | 14.7578 | 20,446 / 13,981 | 49.30 | 38,876 |
| full-misere-256 | process timeout | — | 8007.45 | 4587.00 | — | — | — | 49.33 | — |
| full-misere-1024 | process timeout | — | 8007.67 | 4430.17 | — | — | — | 49.30 | — |

The eight-second supervisor bound is part of the workload design. The timeout rows record process reaping, CPU use and live progress samples. They produced no complete deal. Early, middle and late evaluation counts are in the raw measurements. Full-hand exact search and repeated scoring of candidate cards dominate the larger workloads. The shortened exercises reuse more small, canonical positions. Timing includes initial allocation and search setup, record construction and contention from other local verification work.

Across 18 actual cancellation requests, the median acknowledgement latency was 0.264 ms, nearest-rank p95 was 43.245 ms, and the maximum was 43.245 ms. The longest observed acknowledgement came from `cancel-nt-1ms`. Its longest poll gap was 45.044 ms and worker termination was 80.982 ms after the request.

The 250 ms target applies to the recorded local workload set. Solver polling is cooperative. A separate controller also stops the preparation, allocation DP, rank selection, move evaluation, exact recursion and unfinished record paths at controlled polling boundaries. Those checks verify boundary handling. The full-workload trials use timed requests to measure responsiveness without a rendezvous.

The initial exact solver setup, host preemption and atomic file synchronization impose variable delays. A worker can finish an already-started durable publication before a stop takes effect. The crash-recovery proof verifies persistent effects at those boundaries. The study does not supply per-interleaving latency for storage or final summary operations. Adaptive limits for WP8 require independent disposition of these observations. Android provider latency and handset performance remain WP11 checks.

[Measurements and process logs](raw/supplemental/performance) · [Component stops](raw/extra/component-stops.jsonl) · [Host crash recovery](raw/crash/crash-observations.json)
