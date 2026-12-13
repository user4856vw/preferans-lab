# WP0 baseline verification

The specification commit is `c4914adc129b7557c0fe7560dffd2a5c4e7ae522`, tree `56ce5536b3efd867e6ff5f9242695479e6f55bd8`. Its only parent is the delivered 0.4.5 source `91523be027d004b8accd575ba91a1eac2cd285af`, tree `393e3eb7f703d807367f727854f4203743f8ea03`. Its only change is the pinned specification, Git blob `026d3087d8688e340af1b84b8792508d4eb89c58`. The 0.4.5 evidence commit `6694fe245105863788656d4433147c3ab4620192` is a separate child of the same delivered commit. The branch snapshot and file inventory record the exact starting points, including 37 corpus paths and 63 additional test paths. [Branch snapshot](baseline/remote-refs.tsv) · [File inventory](baseline/inventory.json) · [Prior evidence](https://github.com/user4856vw/preferans-lab/blob/6694fe245105863788656d4433147c3ab4620192/release/0.4.5/REPORT.md)

A clean detached checkout of the specification commit ran `bash release/atomic/verify-local.sh /workspace/work/046-baseline-results` under `tools/verify_process.py` with a 720-second deadline. It completed in 124.425 seconds with exit code `0`. It passed 50 native, 39 Robolectric, 8 JVM, 7 legacy guard, 1 standalone, 7 migration snapshot, 5 local supervision, and 23 controller executions. The 54-file dependency cache verified and the seven-stage local rehearsal passed. All 34 Android instrumentation methods compiled and were discovered locally. [Process record](baseline/process/status.json) · [Native results](baseline/native/results.json) · [Host inventory](baseline/migration-local/test-inventory.json) · [Controller results](baseline/fault/results.json) · [Rehearsal results](baseline/rehearsal/results.json)

The local environment provided OpenJDK 21.0.13, CMake 4.2.3, GCC 14.2.0, Git 2.56.1, the verified offline cache and JNI headers. No attached Android target or hardware acceleration was available. The previously delivered APK had versionCode 12 and APK SHA-256 `ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca`. Its Android runs remain evidence of that predecessor. B6 independent external supervision and B7 independent atomic acceptance are still open. [Execution identity and resources](baseline/native/execution.json)

WP1 baseline inspection found separate Home and live settings dialogs, a settings-save callback that reloads the table, a text-based archive player and no user-selected durable location for exports. The existing private competitive restore and terminal disclosure checks are retained as regression targets. [Issue 3 acceptance cases](https://github.com/user4856vw/preferans-lab/issues/3) · [WP0–WP11 tracking matrix](../acceptance.json)

Replay from a clean full checkout with the pinned host cache and JDK/JNI headers. Use new paths outside the source checkout for each result.

```bash
git checkout --detach c4914adc129b7557c0fe7560dffd2a5c4e7ae522
export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/verified-cache
export PREFERANS_JNI_HEADERS=/absolute/path/to/jni-headers
python3 tools/verify_process.py start /absolute/path/to/process --timeout 720 -- \
  bash release/atomic/verify-local.sh /absolute/path/to/evidence
python3 tools/verify_process.py wait /absolute/path/to/process --seconds 60
```

The larger controller tar files and implementation patch are represented by their measured digests. The rehearsal re-creates them from the immutable candidate. [Retained evidence checksums](baseline/SHA256SUMS) · [Rehearsal attachment digests](baseline/rehearsal/large-attachments.sha256)
