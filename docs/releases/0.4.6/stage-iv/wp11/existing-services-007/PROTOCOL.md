# WP11 existing-services protocol

The hosted `ci-hosted` entry point takes the existing immutable candidate and protected controller, workflow and trust pins. It requires a version 2 campaign permit and a scratch directory under `RUNNER_TEMP`. Scratch files support local execution and diagnostics. Claim history, reservations and retrieval remain verifiable after that directory disappears. The reusable self-hosted route retains its original stores and acceptance checks.

## Journal transactions

The authorizer approves the full candidate identity, controller, workflow, campaign window, dedicated journal repository and candidate-specific ref, private store identity, executable digests and quotas. GitHub invocation and provider inventory checks bind the lane to the exact first run attempt and job and enforce the 340, 10 and 10 minute caps. The corresponding grant authorizes operations in seconds. The permit caps additional expenditure at zero, allows one application and instrumentation pair and disallows retries.

| Transition | Durable change |
| --- | --- |
| Primary or fault admission | Create its executing claim and consume its lane's remote CI allocation in one commit. Fault admission requires a successful independent primary receipt. |
| Primary supply, device verification and signing | Reserve each authorized operation once, in that order. Signing needs at least 40 minutes remaining. Interrupted reservations remain charged. |
| Publication | Bind the signed private locator digest and the execution digest to the executing claim. The journal state is `published`. |
| Reuse | Independently revalidate the exact primary object and its migration evidence, corroborate primary provider success, and consume the reuse allocation in one commit. |
| Failure | Preserve prior reservations and close the executing lane when the write remains timely and independently observed. |

Each signed event names its exact Git parent, campaign and grant digests, workflow identity, action, deadline, clock, operation ID and a unique proposal nonce. Campaign fields refer to the full source repository, commit and tree. A retry of the same operation has the same operation ID and a distinct proposal identity, so two writers cannot both treat one Git commit as the acknowledgment of their own request. Each event carries a fresh signed provider observation. Replay checks every transition and recomputes charges against the immutable grant. A commit stores one bounded canonical event and never carries APK bytes or storage credentials.

The pre-push check requires the advertised old ref to equal the exact parent. The push is an ordinary fast-forward atomic operation against one ref. An uncertain acknowledgment causes a read of the actual remote ref and its history. Success requires the exact proposed commit, its signed operation, a current independent observation and time remaining. A committed late or uncertain operation retains its reservation and fails the caller. A late publication never entitles a control to proceed. Controls require a separate signed receipt for the primary provider's successful conclusion before its deadline. The independent `observe-ci` route reads the journal with a separate credential, verifies its witnessed tip and ties all three lanes to the actual completed provider jobs and signed observer records.

A fresh client needs a separately retained signed head to detect rollback or deletion. The observer can attest to a missing ref for a never-admitted campaign. After seeing any journal head, the observer must retain its last known head outside the journal and reject a disappearance, fork or ancestor substituted as the newest state. A running client also retains its last seen head. Transport, plan, permit, grant, signature, budget and deadline each fail closed. If the journal or watcher is unreachable after a child stops, the previous durable claim remains executing. Observe the interrupted job and reconcile the exact operation before recording a disposition. A missing receipt grants no retry authority.

## Private evidence interface

The pinned executable reads one canonical JSON request from standard input and writes one bounded canonical JSON response. Paths in the requests refer to disposable runner-local files. It runs with a short deadline, independent liveness checks and an output file-size limit. The broker is a separate trust boundary and must authenticate and authorize all operations itself.

| Operation | Required provider behavior |
| --- | --- |
| `journal` | Sign the exact event as `hosted-journal-writer`, scoped to the authorized campaign. The caller verifies the returned signature and exact payload. |
| `put-once` | Create one immutable private object for the transfer operation ID, or return the identical existing object. Reject a conflicting request for that ID. Enforce campaign and provider quota. Return the exact opaque file ID. |
| `attest` | Sign the manifest as `hosted-evidence-writer`, including exact file ID, size, digest, source and execution binding. |
| `get` | Read the named immutable object into the requested scratch path, enforce its byte bound and return the exact file ID, size and digest. |
| `index` and `resolve` | Store and recover the immutable, signed locator envelope privately by its SHA-256. Reject a conflicting locator. |

The controller independently checks the complete downloaded byte stream and revalidates the recovered scope. Archives use regular files only, with bounded size and member count. For both initial publication and later reuse, frozen execution, APK certificate, exact paired APK identity, migration matrix and supplemental delivered 0.4.5 checks run on verified evidence. Git carries the envelope digest and execution digest. The recoverable file ID, private APKs and logs stay in the private store. The broker must retain the bytes and locator as a pair. A locally signed fixture is integrity evidence for the interface tests. A live provider and independent producer must establish operational and numerical claims.

## Inputs needed before any proposal for live use

1. Identify an existing private journal repository and the one candidate-specific ref. Confirm its effective protections deny deletion and non-fast-forward updates and that it has no workflows or hooks that could trigger expenditure. Supply a narrowly scoped repository writer and a distinct read-only reviewer identity. If the current repository cannot scope a writer to this ref, use a dedicated journal-only repository. The source repository job token remains read-only.
2. Identify the existing private MyDrive destination, bounded retention and available quota. Provide the existing runner-accessible broker with only its approved folder or app-created files, plus independent readback for the reviewer. Pin the broker and authentication executable and verify exact create, readback, locator recovery and repeat request semantics on a disposable object under a separate authorization. The workflow does not require a shared mount. A Drive profile or visible root does not establish a runner credential or durable storage entitlement. GitHub Actions artifacts remain unqualified for zero incremental cost, private scoped access and review retention. The earlier retention and Actions-policy queries returned HTTP 403.
3. Identify separately running scheduler, provider observer, watchdog and watchdog witness. The protected setup materializes the signed schedule and refreshes the three external observations as atomic local copies. The worker liveness signal is written under `state/runs/<run-id>-1/heartbeat.json`; the approved runner-side setup or driver must relay it together with observed process progress to the independent watchdog. Provider job state, independently observed progress, monotonic journal head and separate watcher liveness are required. The mailbox confirms owner instructions; it supplies no watchdog evidence. Test missing dispatch, observer/witness loss and discordant provider and journal observations before accepting the integration.
4. Deliver the independently verified Android SDK, NDK, Gradle cache, both authenticated predecessors and the exact external approved driver. Pin the candidate/controller and updated test-source inventory under the existing approval process. Separately authorize the one zero-charge 360-minute campaign, one signed pair and private artifact transfer. Reuse provisions no signing or build.

The hosted workflow and its protected routing remain unchanged. The deployment, live permission checks, provider billing and retention verification, Android execution, physical verification and upgrade acceptance each require separate evidence.
