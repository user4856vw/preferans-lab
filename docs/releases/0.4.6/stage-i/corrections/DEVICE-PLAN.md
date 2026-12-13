# Android document-provider verification

Run this suite in WP11 on an authorized disposable Android emulator with English-language DocumentsUI, the authenticated candidate APK and its matching test APK already installed. Use a fresh fixture with an accessible private subdirectory under Downloads. The fixture writes training deals via the app's normal progression and persistence. The platform case removes only its own file and newly created empty directory. [Independent Stage I review](../INDEPENDENT-REVIEW.md)

```bash
python3 tools/run_stage_one_saf.py \
  --serial emulator-5554 \
  --apk-sha256 "$CANDIDATE_APK_SHA256" \
  --test-apk-sha256 "$INSTRUMENTATION_APK_SHA256" \
  --output /absolute/path/to/new-wp11-saf-evidence
```

The runner records the Git revision and tree, Android build, installed APK digests, exact commands, bounded durations, status and raw output. It verifies the installed APK bytes between cases and stops on a failed or timed-out result. Use the existing atomic release record to bind signed identity and authorized artifact delivery separately. [Device runner](../../../../../tools/run_stage_one_saf.py)

| Android method | Provider and assertions |
| --- | --- |
| `StageOneSafControlledTest#providerWritesPersistedGrantAndReplaysImportedDeal` | A real system picker grants the fixture tree. The fixture checks one writable file descriptor and rename with staging and destination reads. The app persists the grant, confirms exact published bytes, and opens an imported deal at the original training position. The competitive checkpoint stays byte-identical. |
| `StageOneSafControlledTest#collisionsAndAmbiguousResponsesPreserveForeignBytes` | Detects an existing destination before writing, an aliased create, a destination created during rename and an unrelated URI returned after rename. The fixture measures affected URIs and preserves all foreign bytes. A retry under a fresh filename succeeds. |
| `StageOneSafControlledTest#unsupportedDescriptorsAndRevokedGrantsFailSafely` | A missing rename flag stops the app before a write. A pipe accepts the bytes and rejects synchronization before rename. The fixture revokes the real persisted grant. The app forgets the unavailable location and rejects publication until the user picks a tree again. |
| `StageOneSafControlledTest#interruptAppAtPublicationBoundary` and `#recoverStagingAfterProcessRestart` | The provider holds publication after verified staging and reports the caller PID. The first instrumentation process records the boundary and terminates. The runner checks that the PID is gone. A new process uses the persisted grant, recovers the recorded staging identity, and verifies a single final file with the exact staged bytes. Both cases run in order with the same installation. |
| `StageOneSafPlatformTest#downloadsPickerRoundTripsAcrossRotation` | The standard Android storage provider and system picker select a newly created Downloads subdirectory. Rotation occurs with the picker open. The app verifies the grant and exact bytes, rejects the same-name collision, and reopens the file in the graphical training table through the system file picker. |

The controlled `DocumentsProvider` is present only in the test APK. It uses the real Android resolver, Binder, URI grants and file descriptors, with deterministic faults at the test provider boundary. The platform case covers the system storage provider and picker without fixture fault injection. Providers that reject durable staging or return ambiguous identities remain outside supported publication behavior. SAF has no provider-independent atomic no-clobber guarantee. WP11 retains the signed in-place upgrade from the exact 0.4.5 APK and all predecessor MIG scenarios as distinct release gates.
