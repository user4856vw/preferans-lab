# Preferans Lab atomic release engineering programme v1

The read-only starting point is integration/consolidated-rc1 at commit 45a13e59ef95f81bd454591793e625fed57e1f34 and tree 48ea33768a9068761e9903bec7ccfd7abe3885be. The implementation target is engineering/atomic-release-harness. This assignment permits inexpensive local verification and guarded engineering ref updates. Keep previous automations, the integration branch, development branches, signing and publication outside the assignment. Preserve all product regression and device acceptance requirements.

## Operations

| Stage | Owner | Required entry or output |
| --- | --- | --- |
| qualification | Local operator and controller | Authorized operation, commit reachable in this repository, independent requirements contract, sufficient storage, toolchain and verified dependency availability for the requested scope |
| implementation | Implementer and Git validator | Commit, tree and exact patch from the trusted baseline, with substantive changes |
| readiness | Source verification runner | Immutable clean checkout, fixed command and test inventory, recorded environment and successful verified reports |
| build | Authorized separate artifact producer | Existing APK bytes and authenticated provenance with source, app identity, version and signer; the controller accepts the artifact as input |
| artifact | Android verifier | Signed APK verification, verification reports, genuine in-place migration and runtime APK hash |
| device | Physical-device verification operator | Device result bound to the same APK and candidate |
| delivery | Release controller | Evidence verified again before a byte-identical local handoff under explicit authorization |
| success or failure | Release controller | Durable terminal decision with evidence and recovery instruction |

The controller validates the graph before executing any stage. An accepted handoff is a local directory whose content is revalidated. External publication and activation require a separate authorization and operating decision. The rehearsal is a local transport of a verified source bundle through the same stage and recovery controls, with a visibly distinct mode and evidence policy. Every attempt is bounded and audited. Durable reservations and deterministic file names support recovery after process interruption.

## Verification contract

The acceptance contract fixes REL-01 through REL-12 and FI-01 through FI-16. Its verification scope, test identities and implementations are mandatory. The editable acceptance inventory tracks status and evidence without defining the required checks. Independent reviewers pin the normative contract and public verification keys in configuration outside the candidate. Their attestations refer to the exact candidate and evidence bytes.

Use actual Git objects, actual process results and hashed artifacts. A producer signature establishes attribution and integrity. It leaves the producer, host, toolchain and test process within the trust boundary. Independent reproduction and review remain required. Device and external infrastructure evidence have separate scope from local fixtures. Implemented, compiled, executed, passed, independently verified, accepted and activated describe different observations.

## Execution

Inspect repository history and branch triggers, establish the immutable baseline, freeze the inventory, reproduce defects, implement, run host regressions and fault injections, run available real integrations, verify from a clean checkout and package the evidence. After two no-progress iterations, persist the evidence and end the repeated operation. Resume with a verified material change. Log exact failures, limitations and authorization usage. Track external scheduling incidents as observations until the owner of the scheduler establishes their cause.
