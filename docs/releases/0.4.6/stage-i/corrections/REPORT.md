# Stage I corrective checkpoint

WP0 is independently accepted within the local evidence scope. WP1 corrections are submitted for independent review. The previous checkpoint is `5be6749c857c199257b653753c6bca4a5a69db2f`. The corrective source `114686c5ab242157ca7f5499a7e4ef7967032360`, tree `a6d30fdcaf36472f3d7ff2cc546b69727ecad849`, descends from the formal review `dabd31e0778f3dfe3bf9e5ab013d38b2a7123e17`. Stage II remains pending independent authorization. [Independent review](../INDEPENDENT-REVIEW.md) · [Acceptance matrix](../../acceptance.json) · [Previous Stage I report](../REPORT.md)

| Finding | Implemented and locally verified |
| --- | --- |
| SI-01 | The dialog and publication share an 84 UTF-16 code unit limit for the full filename including `.json`. This permits 79 units when the suffix must be added. Existing suffix case and well-formed Unicode are retained. The dialog keeps overlength input visible and rejects it before opening the picker. The regression exercises 79–84 units, existing suffixes, invalid and Unicode names, and a corrected retry through actual Activity publication code with a Robolectric fixture provider. [Targeted results](evidence/targeted/portable-storage.log) |
| SI-02 | The app records the identity of its verified staging document before writing. Cleanup checks that URI and the exact temporary name. It preserves any destination or unrelated file returned by an ambiguous provider. The local model tested substituted create/rename responses, a late destination collision, and recovery with an unverified or replaced staging identity. The Android controlled provider and the separate platform picker cases are ready for device execution in WP11. [Provider plan and cases](DEVICE-PLAN.md) · [Targeted results](evidence/targeted/portable-storage.log) |

The old filename implementation produced the expected second-normalization failure on extensionless lengths 80–84. Four local provider counterexamples also failed when run with the previous checkpoint's exact `PortableStorage` class. Each detected missing bytes after the old cleanup logic deleted a test document. The corrected class passes the cases. [Filename reproduction](evidence/prior-counterexamples/filename.log) · [Provider reproduction](evidence/prior-counterexamples/provider-counterexample.log)

Source and test registration changes preserve the prior evidence directories, all 37 inventoried corpus paths, and the previous registered native, Robolectric, controller and Android tests. The main manifest, release signing configuration and pinned acceptance contracts are unchanged. [Preservation proof](evidence/preservation.json) · [Changed files](evidence/changed-files.tsv)

## Executed locally

| Run | Actual command beneath the process supervisor | Result |
| --- | --- | --- |
| Targeted | `bash release/atomic/verify-host.sh /workspace/work/046-si-targeted-results --portable-storage-only` | 7 tests passed in 19.973 seconds. Exit code `0`. [Process status](evidence/targeted/process/status.json) |
| Full | `bash release/atomic/verify-local.sh /workspace/work/046-si-full-results` | 162 executions passed in 131.734 seconds. Exit code `0`. All 54 dependency hashes and seven rehearsal stages verified. [Process status](evidence/full/process/status.json) |

The evidence includes exact commands, Git source identities, scoped process records, raw results, timings, checksums and test identities. The rehearsal revalidated its full outputs locally. The retained evidence carries the hashes of its larger tar and patch files. [Execution summary](evidence/summary.json) · [Checksums](evidence/SHA256SUMS)

The host build compiled and discovered 42 Android tests, including six new SAF methods. Android instrumentation execution count is zero. The controlled provider cases exercise real Android resolver and URI grant APIs when run on-device, with injected provider outcomes. The platform case uses the ordinary system picker and storage provider. Provider behavior must preserve existing files at rename, because the Android SAF contract provides no general atomic no-clobber primitive. The signed in-place upgrade from the exact 0.4.5 APK and all predecessor MIG scenarios remain mandatory WP11 gates. Hosted CI requests and signed APK builds for this correction were both zero. [Device execution plan](DEVICE-PLAN.md) · [Android discovery](evidence/full/migration-local/discovery.txt)

## Local reproduction

Use the verified device-independent dependency cache and JNI headers, and select new output directories outside the source checkout. Both commands were run at the source identity above. The evidence commit records their results and the updated acceptance matrix.

```bash
git fetch origin engineering/0.4.6-implementation
git checkout --detach 114686c5ab242157ca7f5499a7e4ef7967032360
test "$(git rev-parse 'HEAD^{tree}')" = a6d30fdcaf36472f3d7ff2cc546b69727ecad849
export HOST_VERIFICATION_DEPS_DIR=/absolute/path/to/verified-cache
export PREFERANS_JNI_HEADERS=/absolute/path/to/jni-headers
python3 tools/verify_process.py start /absolute/path/to/targeted-process --timeout 240 -- \
  bash release/atomic/verify-host.sh /absolute/path/to/targeted-results --portable-storage-only
python3 tools/verify_process.py wait /absolute/path/to/targeted-process --seconds 60
python3 tools/verify_process.py start /absolute/path/to/full-process --timeout 720 -- \
  bash release/atomic/verify-local.sh /absolute/path/to/full-results
python3 tools/verify_process.py wait /absolute/path/to/full-process --seconds 60
```
