# Preferans Lab 0.4.6 Stage I review

WP0 is locally verified. WP1 is implemented and its local regression suite passed. Independent acceptance and the Android runtime checks listed below are outstanding. Stages II–IV remain pending. [Programme matrix](../acceptance.json)

The specification is pinned at `c4914adc129b7557c0fe7560dffd2a5c4e7ae522`, tree `56ce5536b3efd867e6ff5f9242695479e6f55bd8`. The Stage I checkout tested `baa9ec1f5d821e42f5632b33c3d0fbad34af75d1`, tree `66d16972e4e6d9747e3597360ee8414aea0db57f`. The evidence commit records that candidate and contains the review files. The implementation and evidence were prepared on `engineering/0.4.6-implementation`. [Starting baseline](BASELINE.md) · [Implementation diff](https://github.com/user4856vw/preferans-lab/compare/c4914adc129b7557c0fe7560dffd2a5c4e7ae522...baa9ec1f5d821e42f5632b33c3d0fbad34af75d1) · [Commit inventory](candidate/commit-inventory.txt) · [Changed files](candidate/changed-files.tsv)

## Stage I disposition

| Scope | Recorded result |
| --- | --- |
| WP0 | Verified the exact starting ancestry, predecessor package identity, branch and fixture inventory, and repeated all locally available baseline checks. B6 external supervision and B7 independent atomic acceptance are open. [Baseline evidence](BASELINE.md) |
| UX-001–003 | The app archive is the local default. It identifies private storage in the UI and offers portable JSON with a user-selected file name and Storage Access Framework directory. A staged file is flushed and read back before provider rename, with a durable temporary-file record for interruption recovery. The app checks destination collisions and handles revoked grants. Host verification exercised the storage fault model. Real Android document providers remain unverified. [Test output](candidate/migration-local/robolectric.log) |
| UX-004 | Archive replay opens the graphical Учебный стол. Inspection remains read-only. Replaying and saving a training line preserves the original and the competitive and ordinary training statistics. The test deliberately tried a competitive intent flag and a portable private checkpoint field. [Test output](candidate/migration-local/robolectric.log) |
| UX-005–006, UX-008 | Home and both tables share the settings editor and the existing preference keys. Save applies presentation settings to the current view. An active deal retains its original misère and unwhisted disclosure settings until the next deal. The existing reveal checkbox keeps its name, per-convention preference and unchecked default. [Host rendering](candidate/migration-local/settings-portrait.png) · [Landscape rendering](candidate/migration-local/settings-landscape-playback.png) |
| UX-007, G-AUTO-SPEED | Manual resume, replay, one-action Auto, continuous Auto and stop have separate controls. Tests committed one action in each of the five phases in both tables and observed quiescence. The native reference and both 0.5/10-second Auto runs produced the same complete line and settlement. Opponent announcements use committed public actions. Discard announcements withhold the cards. [Test output](candidate/migration-local/robolectric.log) |

The file envelope `preferans-lab.training.v1` carries the existing `preferans-lab.deal.v1` fixture and, when requested, a separate open-hindsight move line. Older played files can still be imported as bare completed fixtures. A playable live competitive snapshot can only be continued through the app-private latest checkpoint. The app exports a portable complete deal only after terminal disclosure is allowed. Fresh closed training keeps its existing lifecycle. Saving and reopening a mid-deal line in this stage applies to already-revealed archive positions. A provider must offer writable staging, rename, delete and verifiable reads for this save path. [Portable format and routes](../STORAGE.md)

## Issue 3 checks

| Check | Stage I evidence |
| --- | --- |
| 1. Fresh install | The host test opened Home Settings without creating a session, saved controls, and observed the values in a new game. |
| 2. Existing session | Both entry points displayed shared values after Activity recreation. The checkpoint remained byte-identical. An actual Android process restart remains open. |
| 3. Cancel | Both entry points discarded the draft and preserved saved preferences and the checkpoint. Import and directory picker cancellations had no file or archive side effects in the host harness. |
| 4. Unwhisted deal | Both settings were tested on subsequent unwhisted deals. Disclosure stayed deferred, and the same deal settlement was produced. |
| 5. Rules, appearance and rotation | Tests held the active visibility policy fixed, preserved the legacy analysis budget through playback changes, and rendered the scrollable native-graphics host form in both orientations. Android runtime layout and accessibility remain open. |
| 6. In-place upgrade | The old keys and snapshot schema are still used. Exact signed APK installation, process restart, and all predecessor Android MIG cases require a disposable Android environment and the authorized release workflow. The new candidate has no signed migration result. |

The shared-form regression failed against the exact specification commit because Home opened a dialog without the shared form. It passes on the Stage I candidate. An earlier Stage I run executed 52 Robolectric tests with one failure. The cancellation harness counted the original picker launch twice because Robolectric exposes separate launch queues. The corrected test observes the picker in both queues and checks that cancellation launches no further activity. [Baseline counterexample](baseline-counterexample/stdout.log) · [First Stage I attempt](first-attempt/robolectric.log)

## Executed verification

The exact checkout ran `bash release/atomic/verify-local.sh /workspace/work/046-review-results` through `tools/verify_process.py` with a 720-second deadline. It finished in 131.569 seconds with exit code `0`. It passed 155 local tests, including 54 Robolectric executions, 50 native tests and 23 controller and fault tests. All 54 dependency hashes and seven rehearsal stages verified. All 34 prior Android instrumentation methods and two new ones compiled and were discovered. The original host, native and Android test identifier sets were retained, no test files were removed, and all 37 pinned corpus paths matched their Git blobs. [Timing, counts and identities](candidate/summary.json) · [Inventory delta](candidate/inventory-delta.json) · [Process and exit record](candidate/process/status.json) · [Evidence hashes](candidate/SHA256SUMS)

The result includes the larger rehearsal output digests and the exact per-scope command lines, environment, timings, resource usage and retained logs. The original scope records were revalidated with the temporary tar and patch files present. Independent reviewers can re-create those attachments with the same verification command. [Rehearsal digests](candidate/rehearsal/large-attachments.sha256)

Four UI captures show the host-rendered editor in portrait and landscape, including the scrollable playback controls. The generated host resource and build identifiers are placeholders. [Portrait top](candidate/migration-local/settings-portrait.png) · [Portrait playback](candidate/migration-local/settings-portrait-playback.png) · [Landscape top](candidate/migration-local/settings-landscape.png) · [Landscape playback](candidate/migration-local/settings-landscape-playback.png)

Android resource compilation passed locally. This environment has no emulator, hardware acceleration or USB Android device. The shipped 0.4.5 APK was rechecked with AAPT and `apksigner` using its public certificate and SHA-256. The Stage I code retains application ID, the configured version, minimum Android API, supported ABIs and signing configuration. No hosted Actions run, added GitHub spending, signing operation or release was initiated. [Environment and authorization](candidate/environment.json) · [Predecessor APK check](candidate/predecessor-apk.log) · [Resource compile](candidate/android-resources.log) · [Gate result with missing independent context](candidate/independent-gate.log)

## Independent reproduction and checkpoint

Use the immutable source and an independent output directory. Set the dependency and JNI environment variables as for WP0.

```bash
git fetch origin engineering/0.4.6-implementation
git checkout --detach baa9ec1f5d821e42f5632b33c3d0fbad34af75d1
test "$(git rev-parse 'HEAD^{tree}')" = 66d16972e4e6d9747e3597360ee8414aea0db57f
python3 tools/verify_process.py start /absolute/path/to/process --timeout 720 -- \
  bash release/atomic/verify-local.sh /absolute/path/to/evidence
python3 tools/verify_process.py wait /absolute/path/to/process --seconds 60
```

For eventual device verification, launch the existing MIG cases and the new settings suite on a disposable Android target with the authenticated, upgrade-compatible candidate installed. The settings suite uses `adb shell am instrument -w -r -e class org.preferanslab.StageOneSettingsTest org.preferanslab.test/org.preferanslab.ApkProofRunner`. It writes device captures to the package's external files under `wp1-proof`. Use the separate migration driver for the upgrade and preserve installed APK hashes, unchanged UID, snapshots, ledger and settings. The smallest prerequisite for these checks is a disposable Android runner with the signed candidate delivered by the existing workflow after explicit authorization. Compile-only results and the 0.4.5 predecessor's historical Android results do not authorize advancement or deployment.

Record an independent Stage I decision against the source and evidence identities. Stage II starts from the independently accepted commit with that decision retained in the matrix.
