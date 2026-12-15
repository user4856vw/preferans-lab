# OTK-WP11-RUNNER-003 — version-only candidate and hosted route

The owner reserved versionCode **13** for Preferans Lab **0.4.6** on 2026-12-15 and confirmed there are **no configured self-hosted runners** after checking Settings → Actions → Runners. The independent acceptance of WP11-A preparation and the previous read-only resource preflight is recorded separately from execution. [Owner decision](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7734563393) · [Independent preparation](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7728387803) · [Independent preflight disposition](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7734429330)

**Version-only source verified locally. Hosted qualification remains blocked.**

| Immutable reference | Commit | Tree |
| --- | --- | --- |
| Starting WP11-A evidence | `e64b2e51bd1f8a90c2c7b9a2dbb891146de91894` | `1aa00091d0711d70ca179892dd74eaf98aeff257` |
| Tested 0.4.6 source | `978793792a2fa7571836f4b3c733779852e6d8f6` | `f6acce31bd66d416d237da83a8c5d1989acf68de` |

The source commit changes two values in `app/build.gradle` and keeps the remaining Gradle bytes identical. The application ID is `org.preferanslab`, min API 26, target API 35, with arm64-v8a and x86_64. The permanent certificate pin remains `AC:5C:F8:EC:DF:5E:60:78:E1:C3:62:87:39:F2:26:8A:59:D4:47:29:82:35:E9:C4:10:20:0F:A3:2B:C0:DB:E0`. These are source expectations. This handoff is an evidence-only child of the source commit. The controller, workflow, Android classes, test sources, all 34 test-source digest pins, and the 13 frozen scopes have identical preceding content. [Exact patch](VERSION.diff) · [Scope and pin map](raw/test-scope-pins.json)

## Actual retained verification

| Scope | Result |
| --- | --- |
| Clean local regression suite | **246 passed, 0 failed, 0 skipped, 0 undiscovered.** 57 native, 23 controller/fault and 166 host cases. The full command exited 0 in 169.838 s. |
| WP11-A local control rerun | 4 passed in a separate process, exit 0. Exact predecessor, rejecting mismatched identity or version, and preserving retained data. |
| Android source | All 52 methods compiled against the pinned API jars and were discovered by reflection. Zero device invocations. |
| Dependencies and source rehearsal | All 54 host files matched before and after. The existing seven-stage rehearsal completed and its evidence was revalidated. |
| Research | 30 checks passed across 59 configure, build and test steps in 78.906 s. All 331 registered corpus and 164 playable entries match. |
| Historical parity and oracles | 12 historical outputs byte-identical with approved Stage II. The native oracle passed all 909 cases. The paired oracle matched 12 replays and 36 exact estimates. All eight mutation detectors fired. The supervised supplemental command exited 0 in 148.581 s. |

The native scope took 37.483 s wall time and reached 367,288 KiB child high-water memory. The host scope took 120.490 s, used 122.100 user CPU seconds and 7.008 system CPU seconds and reached 989,024 KiB. Per-scope command, source, environment, exits and output hashes are recorded. The local checkout and evidence checks do not satisfy the independent full host run. [Exact execution inventory](verification.json) · [Reproduction](REPRODUCE.md) · [Evidence seal](SHA256SUMS)

## Hosted route disposition

The public repository is eligible for free standard-hosted compute under published rules. The read-only account billing, repository Actions policy and artifact-retention queries returned HTTP 403. The observed cache uses about 841 MB. The existing Gradle cache entries are on the 0.4.5 consolidation ref and main and lack verified WP11 provenance. The historical accelerated `ubuntu-24.04` job completed in 44 min 33 s and recorded 85 GiB free before setup. A later host must be measured and admitted against the actual pinned supply and fixture footprint. [Historical job](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875/job/151084935002) · [Read-only billing and API observations](raw/github-access.log) · [Historical disk](raw/github-045-job-log-excerpts.log)

The historical signing conditions are bound to previous refs. The atomic caller selects self-hosted labels, and its controller explicitly rejects hosted workers. The preserved live CI checker needs three distinct provider executions at the final source SHA. The minimal proposed path is a mutually exclusive manual WP11 job on the registered workflow path and a reviewed hosted admission adapter using the same durable claim and evidence contracts. The proposed campaign has one signed app/instrumentation build, two bounded deliberate CI controls, **360 runner minutes maximum** and an additional-charge limit of **USD 0**. Its prerequisites include a separately approved existing evidence store that charges nothing additional, verified strict Android inputs and provider-bound independent supervision. [Concrete runner, build and review plan](HOSTED-PLAN.md)

The earlier direct retrieval verified the three predecessor APKs and all host cache files. The artifacts remain pinned. Approved independent long-term retention before the GitHub expiry dates is open. The final candidate's full independent host reproduction, protected Android supply, actual device and physical checks, CI observation, external trust and supervision, signed in-place upgrade, and atomic acceptance remain outstanding. Hosted runner usage and additional expenditure for this assignment were zero. [Resource preflight](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7728734862) · [Qualification matrix](QUALIFICATION.json)
