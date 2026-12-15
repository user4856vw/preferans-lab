# OTK-WP11-HOSTED-004 offline handoff

**Offline implementation submitted for independent review. Hosted qualification remains blocked.** The owner accepted the previous version-only 0.4.6/13 change within its local scope and confirmed a $0 account budget with usage blocked at the limit. The current source adds a manual standard-hosted caller and a separate admission adapter. App source, signing identity, previous workflows' test steps, the 13 frozen scopes and the original REL/FI, graph and migration contract files are preserved. [Offline authorization](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7736560445) · [Owner billing confirmation](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7736758686)

| Immutable checkpoint | Commit | Tree |
| --- | --- | --- |
| Starting evidence | `15cc64116c9c1c95a19215d6564fba6e062a5bd7` | `c30652914f65f462b82c9633f2cc974f40850015` |
| Clean tested source | `89e20d3cb59d257b90145afd96def807cddafa67` | `035b5b00f9c4bc54cf6a223480c77f37360383f1` |

The workflow requires the exact owner-initiated manual invocation, existing repository and immutable source, standard `ubuntu-24.04`, first attempt and separate explicit enablement. The adapter verifies the live provider identity, independently pinned code and policy, signed grant and fresh outside observation before reserving work. It validates the attached POSIX state store and preserves the existing candidate-and-scope claim format. The main lane can reserve one signed pair after strict Android supply checks. The reuse lane can only revalidate an existing success. The separate fault lane has no access to the primary driver. The caps remain **340 + 10 + 10 minutes**, one signed pair, zero automatic retries and **USD 0** additional charge. [Implementation diff](IMPLEMENTATION.diff) · [Operator interface and recovery](OPERATOR.md)

## Local verification and initial failures

| Scope | Recorded result |
| --- | --- |
| Hosted controls | 21 passed with 0 failures, skips or undiscovered tests. Includes manual routing, incorrect provider and grants, durable state and actual lock probes, scope separation, duplicate and concurrent attempts, cost and expiry, subprocess timeout, live witness loss and original self-hosted behavior. Provider and signing-path inputs were local fixtures. |
| Retained native | 57 passed in the exact recovered native scope. |
| Retained controller | All 23 passed including FI-01 through FI-16. |
| Retained application host | All 166 passed with matching prior test identities and a complete discovery and execution inventory. |
| Additional WP11-A controls | All four passed. |
| Dependencies and source rehearsal | 54 before and after integrity results match. All seven rehearsal stages passed and the evidence was revalidated. |
| Instrumentation compilation and discovery | All 52 methods compiled and were discovered. Device invocations were zero. |

The hosted controls took 1.959 s wall time under the supervisor. The recovered native and host scopes took 38.635 s and 125.479 s wall time under their supervisors. Per-scope exit status, argv, test identifiers, CPU measurements, peak memory and file digests are retained.

The initial offline draft recorded four targeted errors because the new state reader compared a dictionary-key view to the lane mapping rather than its key set. The corrected lookup made admitted records readable for reuse and execution. This error is preserved alongside the 21-case rerun. The first combined local run passed dependency, controller and rehearsal scopes, then reported native and host qualification failures on available storage. Recovered space came from byte-identical scratch archives and clean redundant worktrees with recoverable Git identities. Only the two blocked scopes were run again. All retained test IDs match the previous inventory. [Initial errors](raw/intake/initial.stderr.log) · [Storage recovery](raw/intake/space-recovery.log) · [Recorded tests, commands and exits](verification.json) · [Reproduction](REPRODUCE.md)

The independent policy pin list has one added entry for the adapter and two changed entries for `cli.py` and `operations.py`. The caller and new offline test file also require independent review. The previous external policy is not sufficient for the new candidate. [Required external pin delta](raw/intake/test-pin-delta.json)

No APKs were built or signed, no hosted jobs were dispatched, no artifacts were uploaded and this assignment incurred USD 0. No deployment, release or 0.4.7 work was undertaken. Actual free-runner admission, a measured accelerated slot, a qualified external state/evidence store, the approved primary driver, signing and verified Android supply, independent watchdog and witness, exact-candidate independent host reproduction, real signed migration and device checks, live CI observation and REL/FI/B6/B7 acceptance remain open. [Infrastructure disposition](INFRASTRUCTURE.md)
