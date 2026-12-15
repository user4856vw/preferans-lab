# OTK-WP10-ACCEPT-003 — WP11-A qualification preparation

ОТК closed WP10-R01 and WP10-R02 and accepted WP10 for advancement within reviewed source and selected host evidence. The decision is recorded in the acceptance matrix. Full independent host reproduction and verification of the full WP10 corrective seal by the reviewer remain outstanding. [Formal decision](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7727265626) · [Durable acceptance](../../wp10/INDEPENDENT-ACCEPTANCE.md) · [Acceptance matrix](../../../acceptance.json)

**WP11-A preparation is locally verified and submitted for independent review. The release gate is blocked.**

| Input | Commit | Tree |
| --- | --- | --- |
| Scoped accepted WP10 source | `44ffadc1e81047adb1861de376a842869851b926` | `b0e555cc92feec4912de29b6a10f554ce96be93c` |
| Pinned evidence starting point | `91aab1b605b221c92c242e310761491528819fe8` | `537da93771645829b5e4c8cbb2d34ef771c637cd` |
| Tested qualification source | `db96bb2a084e715afbe1a263c5b78fd7e8993c95` | `de8b5075ad33b622888d0a1ee076baaa5e0d2a7d` |
| Authoritative specification | `c4914adc129b7557c0fe7560dffd2a5c4e7ae522` | Verified unchanged specification file in the tested checkout |

This evidence commit is a direct child of the tested qualification source. Source changes are restricted to additive device tests, original discovery registration for the new methods and an additional authorized 0.4.5 migration observer. The application source, native engine, build/version declarations, signer pins, workflows, frozen REL/FI contract, migration contract and dependency manifest retain their original bytes. Four existing release test inputs changed. The previous and candidate hashes are recorded for the independent reviewer to reconcile before signed execution. [Changed source files](raw/intake/CHANGED-SOURCE.tsv) · [Preparation commits](raw/intake/PREPARATION-COMMITS.txt) · [Source pins](raw/intake/source-pins.sha256) · [Test pin delta](raw/intake/independent-test-pin-delta.json)

## Executed on the tested source

| Scope | Observation |
| --- | --- |
| Registered clean local verification | 246 passed, 0 failed, 0 skipped, 0 undiscovered. This includes 57 native, 23 controller/fault and 166 host cases. The 236 cases preceding the WP10 correction, its 10 corrective methods, and the five older immutable reviewer checks all remain. |
| WP11-A offline controls | Four passed. They cover exact delivered-APK identity, substitute predecessor, non-advancing version or wrong product identity, and loss or mutation of retained files. |
| Gate rejection controls | Both requested acceptance paths exited 1 when the external release context or device authorization was absent. Neither attempt created a device or acceptance workspace. |
| Android source | 52 methods compiled against the pinned Android API jars and were discovered by reflection. The inventory includes all 44 previously registered methods and eight additional methods. Zero device invocations. |
| Host cache and source rehearsal | All 54 dependency hashes matched before and after the local run. The seven-stage nonpublishing source rehearsal completed and its evidence was revalidated. |
| Research and corpus | 30 research checks passed across 59 configure, build and test steps. The 331 registered corpus and 164 playable entries match the accepted files and identities. The source-only exercises remain separate. |
| Historical parity and oracles | 12 historical outputs matched byte for byte with accepted Stage II. The native oracle passed all 909 cases. The paired oracle matched 12 replays and 36 exact estimates. Eight mutation detectors detected the intended defects. |
| Historical evidence | Nine selected prior seals, covering 5,692 recorded hashes, were verified against immutable Git objects on the implementation side. The original evidence is preserved at its historical commits. |

The full supervised local run took 183.613 s. The 116.248 s host scope used 112.765 user CPU seconds and 7.585 system CPU seconds and reached 985,392 KiB child high-water memory. Native took 56.196 s and reached 367,424 KiB. Research took 67.792 s on the same host. The supplemental parity process took 283.200 s including its wait for the local prerequisite. The per-scope monotonic timing, commands, exit codes and raw output hashes are recorded in verification.json. [Execution inventory](verification.json) · [Reproduction](REPRODUCE.md) · [Seal](SHA256SUMS)

The first run compiled the new code and finished the host test lanes, then exited 1 in the mandatory discovery verifier. The previous registration named only the earlier classes, and the immutable discovery check did not yet recognize the new device class. A follow-up reflection preflight rejected the new class until its AndroidJUnit4 registration was explicit. The final guard compares compiled discovery to the full 52-method inventory by identity and still checks the 44 prior methods. Both unsuccessful discovery attempts and the canceled dependent parity launch remain recorded. [First failed verifier](raw/initial/local-discovery-error.log) · [Reflection rejection](raw/intake/discovery-without-device-runner.status) · [Final inventory](ANDROID-INVENTORY.json)

## Scope and next decision

The delivered 0.4.5 APK was available and its SHA-256, permanent certificate, application ID, versionCode 12 and predecessor source attribution were verified. The GitHub artifact remains available to a reviewer through their own repository access. Use that exact predecessor in the additional WP11 matrix and use the original 0.4.3/0.4.4 inputs in the separately required REL/FI migration scope. The pinned checkout still declares 0.4.5/12. The proposed 0.4.6/13 allocation requires confirmation before the signed candidate is created. The plans use the existing bounded acceptance, evidence, and supervision mechanisms. [Artifacts and environment](ARTIFACTS-AND-ENVIRONMENT.md) · [Device plan](DEVICE-PLAN.md)

The local VM has public APK verification tools and an offline host cache. A genuine reserved Android environment, accelerator, Gradle/SDK build supply and hosted runner permissions have not been established here. An actual signed candidate and its matching test APK, complete device and physical checks, live deduplication, separate external supervision, full independent host reproduction, and independent atomic acceptance are outstanding. Host process-kill tests do not establish device power-loss behavior. This qualification consumed no hosted runner time and performed no signing, APK packaging, expenditure or deployment. [REL/FI/MIG/B6/B7/WP11 gate matrix](GATES.json)

The next gate is a separate independent review of the preparation and confirmed access to a reserved emulator and approved artifact plan. After that decision, version allocation and signed execution need their own authorization. Public delivery remains a separate owner decision after all acceptance scopes succeed.
