# Stage III handoff for independent review

WP5–WP7 are implemented and verified locally. Independent Stage III acceptance is pending. Stage IV and release authorization remain pending. The acceptance matrix records the Stage II independent decision and links the corrected source and evidence identities. It retains separate scope for the verified Beauty 006 and CALC 009 fixtures and the eight incomplete CALC source exercises. [Acceptance matrix](../acceptance.json) · [Stage II independent decision](../stage-ii/INDEPENDENT-ACCEPTANCE.md)

| Revision | Commit | Tree |
|---|---|---|
| Accepted Stage II evidence | `21a5030cb7e8811a2f7a2dcf9102aad16268abaf` | `b180b29da5659b10b9ce20e7bdbb686838e085c8` |
| Tested Stage III source | `066b36b07f5a54cb0f2106c1893f92e531ead62a` | `1b4fcf10c2b6b3e5b95d980e986ab7c2cdf18067` |

The engine changes are in `9a1747ce011827e0b76ba89b9b34fb5820f55e54`. The app and its verification are in `ced29eda6027c7385f2bdc2378e2eaa4e5522300`. The tested source adds the host JVM isolation correction. This evidence commit has the tested source as its parent. [Source-file inventory](source-files.tsv)

## Work-package results

| Work package | Local verification |
|---|---|
| WP5 · Policy protocol | True `voting@1` and `expected-tricks@1` choices for each of A, B and opponents, with ascending card-ID ties. Fixed historical and new separated random streams. Policy swap reversed results as expected, changing the opponent policy changed the outcome on a fixed sensitivity case, hidden-hand substitution left both samplers and both policies invariant for each acting seat, and one and two Linux workers produced the same indexed results. |
| WP6 · Paired experiments | Laboratory controls drive the native experiment, count all three seat comparisons, persist exact paired lines, show deal-cluster SE and interval, and copy JSON and CSV. A/A independently played matching lines. The host test imported a pair through the Activity's provider route, replayed it to completion in Учебный стол, and checked competitive state isolation. Cancellation, deadline, and a simulated interrupted process retained only committed pairs. The four measured historical benchmark JSON results matched byte-for-byte. |
| WP7 · Sampling budget | The independent allocation check matched binomial supports 2, 6, 20 and 70, and checked a partial trick with unknown discard and suit exclusions. Budget edges, singleton support, impossible input, forced moves, actual denominator, duplicate reporting, and bounded rank sampling passed. A separate Python minimax checked every move estimate in two native traces. |

The existing paired console and automated training routes remain available through the parity handoff. Paired files are transferred as individual deals. The run summary is exportable as JSON and can be copied as CSV. The app retains the full set of completed pair records locally. [Method, limitations and functional parity](METHOD.md)

## Executed on the tested source

| Command | Exit and result | Evidence |
|---|---|---|
| `bash release/atomic/verify-local.sh …` | 0 · 208.053 s · 196 registered executions | [Command and environment](evidence/local/process/plan.json) · [Status](evidence/local/process/status.json) · [Inventory](verification.json) |
| `bash release/atomic/verify-host.sh … --paired-only` | 0 · 75.286 s · 7 host tests and the independent oracle | [Command](evidence/targeted/process/plan.json) · [Log](evidence/targeted/paired-experiments.log) · [Oracle](evidence/targeted/paired-oracle.log) |
| `python3 tools/verify_stage_two_research.py …` | 0 · 104.868 s · 28 programs plus two inventory checks | [Commands and hashes](evidence/research/results.json) |
| `python3 tests/paired_legacy_parity.py BASELINE CANDIDATE` after building both exact revisions | 0 · 31.177 s for candidate build and comparison · 4 byte-equal historical JSON outputs | [Baseline build](evidence/baseline/process/plan.json) · [Candidate build and comparison](evidence/parity/process/plan.json) · [Outputs](evidence/parity/process/stdout.log) |

The full suite includes 54 native, 91 Robolectric, 23 fault/controller and 28 other local regressions. The independent oracle also ran inside the full host command and matched 12 legal replays, 54 forced actions, 18 exhaustive decisions and 36 exact estimates. The full run revalidated all five evidence records, 54 pinned dependency files and the seven-stage local rehearsal. It compiled and discovered all 44 previous Android instrumentation methods, with zero Android executions. Every previous registered native, controller, host and instrumentation ID was retained. The Stage I and Stage II evidence seals verified, and the active 331-case corpus and 164 playable entries regenerated from the pinned sources. [Corpus check](evidence/research/logs/corpus-regeneration.stdout) · [Android discovery](evidence/local/migration-local/discovery.txt)

The first candidate's combined host run failed because the native-graphics sandbox tried to load the JNI library already held by a different JVM classloader. The correction compiles the same tests once and runs the two sandbox groups in separate JVMs. The full inventory checks both groups. An earlier C++ development fixture did not produce an opponent-dependent outcome. The replacement fixture demonstrates the expected behavioural difference with the original assertion retained. [Combined-run failure](evidence/previous-attempt/robolectric.log) · [Development native output](evidence/development/initial-native.stdout.log)

Verification ran on Linux x86-64, three CPUs, Python 3.12.14, Git 2.56.1, GCC 14.2.0, OpenJDK 21.0.13 and CMake 4.2.3. The highest child memory high-water mark reported by the full wrapper was 996,564 KiB. Screenshots are host renders of the actual Activity with JNI results. Device rendering, SAF, signed predecessor upgrade and the remaining atomic release integrations are WP11 gates. The workflow audit covers the candidate and GitHub's default branch. The assignment used local compute and no hosted dispatch, signing, APK packaging, or expenditure. [Portrait](evidence/targeted/paired-form-portrait.png) · [Landscape](evidence/targeted/paired-budget-landscape.png) · [Results](evidence/targeted/paired-results.png) · [Workflow audit](evidence/workflow-inspection.json)

[Exact reproduction commands and device handoff](REPRODUCE.md) · [Artifact digest list](SHA256SUMS)
