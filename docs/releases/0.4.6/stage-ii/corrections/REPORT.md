# Stage II corrective handoff

SII-01, SII-02 and SII-03 are implemented and locally verified. Independent Stage II acceptance is pending. Stage III and release work remain unauthorized. This continues the independent review from `8a7e75c42680e94a243f6c8c49240dc83f3ac69b`. [Independent review](../INDEPENDENT-REVIEW.md) · [Acceptance matrix](../../acceptance.json)

| Revision | Commit | Tree |
|---|---|---|
| Reviewed Stage II evidence checkpoint | `fb10fc7497dd3b4d0c42a03195830cbcb143e547` | `267360344940087a5c977bf088ca8476ee77057a` |
| Tested correction source | `f3565902fc7fa97d45951f6ace5d53d344d0a19f` | `c2b059d17963e9ced0329d8d506b5625cb9aecaa` |

The evidence commit is a direct child of the tested correction source. The earlier Stage I and Stage II evidence checksums replayed successfully. [Changed-file inventory](source-files.tsv) · [Correction checksums](SHA256SUMS)

## Correction and parity results

| Finding | Implemented behavior | Local verification |
|---|---|---|
| SII-01 | A completed supplied auction stores one validated fixture for inspection, replay and portable export. Identity binds the supplied deck, seat, ordered talon and complete move and contract record. Legacy archive lookup accepts the preserved portable fixture where it agrees with the legacy record and honors unrevealed competitive results. | Actual Activities saved and reopened two distinct ordinary deals under the same rules, a misère and a raspas across rotated seats. The test replays the original legal cards, checks portable round-trip and repeated save/import, and verifies the competitive records are unchanged. Extra tests cover old entries, unplayed disclosure and tampered auction metadata. |
| SII-02 | Auction drafts carry explicit random, editor, archive, catalogue or legacy provenance. Supplied and older ambiguous drafts retain the hindsight label, including across replay and resume. Known closed deals use actor-local decisions and their own training counter. | Closed routes exercised editor and archive Activities and the named catalogue route. Hidden-world substitution kept the closed native view and advice identical at the same seed. The open view detected the change. Rewind, forward, resume and statistics de-duplication were checked. |
| SII-03 | Beauty 006 and AK-CALC-001–009 are indexed with the private source hashes and published information preserved. The eight CALC cases with unknown cards or discards appear as source exercises. Beauty 006 and CALC 009 have legal continuations. | All 25 originals matched the supplied digest lists. The 23 CALC photos also matched separately retrieved private copies byte-for-byte. The candidate matched all seven exact Beauty 006 opening values and finished both continuations with zero East tricks. The candidate rejected the printed illegal play in Beauty 006 and tested the diagram-based CALC 009 sequence to completion. |

The full suite retained every previously registered native, controller, host and instrumentation test. The catalogue regression increased its expected playable card positions from 157 to 159. The research replay kept all earlier executions. Legacy training and research routes remain available through the existing Stage II parity handoff. [Targeted test output](evidence/targeted/training-corrections.log) · [Earlier functional parity](../PARITY.md)

The active inventory has 331 case IDs, 32 research branches, 293 historical path/blob pairs and 164 playable catalogue entries. The branch observation matched the pinned refs exactly. These counts include the earlier corpus. Scoring examples whose printed conditions are incomplete retain their source attribution and limitations. The private images remain recoverable from the handoff archive. [Observed remote refs](evidence/research/remote-refs.tsv) · [Source provenance and transcription](corpus/README.md) · [Active inventory](corpus/index.json) · [Recovery execution matrix](corpus-execution.json)

## Executed on the correction source

| Verification | Exit and duration | Evidence |
|---|---|---|
| `bash release/atomic/verify-host.sh … --training-corrections-only` | 0 · 77.800 s · 9 tests passed | [Plan](evidence/targeted/process/plan.json) · [Status](evidence/targeted/process/status.json) · [Log](evidence/targeted/training-corrections.log) |
| `bash release/atomic/verify-local.sh …` | 0 · 193.062 s · 185 executions passed | [Plan](evidence/local/process/plan.json) · [Status](evidence/local/process/status.json) · [Test inventory](verification.json) |
| `python3 tools/verify_stage_two_research.py …` | 0 · 102.244 s · 28 programs and two inventory checks passed | [Plan](evidence/research/process/plan.json) · [Per-command results](evidence/research/results.json) |
| `python3 tools/verify_stage_two_sources.py … --compare-drive …` | 0 · 0.134 s · 25 source photos verified | [Plan](evidence/sources/process/plan.json) · [Intake record](evidence/sources/process/stdout.log) |

The 185 full-suite executions comprise 84 Robolectric cases, 50 native cases, 23 fault/controller cases and 28 other local checks. The local wrapper also revalidated all five execution records, verified 54 pinned dependency files and ran the seven-stage local rehearsal. It compiled and discovered 44 Android instrumentation methods and executed zero on Android. Two uncommitted development test runs exposed incorrect test assumptions about picker intents, counter reuse and null opponent seats. The corrected tests passed in both clean-checkout runs. [Discovery list](evidence/local/migration-local/discovery.txt) · [Development logs](evidence/development)

The recorded environment was Linux x86-64 on three CPUs, Python 3.12.14, Git 2.56.1, GCC 14.2.0, OpenJDK 21.0.13 and CMake 4.2.3. The highest child memory high-water mark recorded by the local wrapper was 1,002,852 KiB in the host scope. The four verification commands used local execution. Hosted dispatch, signing, APK packaging, publication and expenditure were outside the authorization. [Host scope execution and resources](evidence/local/migration-local/execution.json)

Independent review should assess the code changes, the source transcriptions and the candidate-bound test evidence. WP11 retains actual Android training and document-provider verification, signed upgrade, production artifact identity and the remaining atomic release gates. [Exact reproduction commands and device handoff](REPRODUCE.md)
