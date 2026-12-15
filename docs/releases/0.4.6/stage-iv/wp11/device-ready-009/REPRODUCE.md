# Reproduce the WP11 offline preparation

Use the exact product and the full patch against the reviewed evidence parent. Set \`PACKAGE\` to the absolute directory containing this document. Set \`REVIEW\` and \`PRODUCT\` to separate empty worktree paths. This inspection runs no hosted workflow, signing or APK assembly.

\`\`\`bash
git worktree add --detach "$REVIEW" 8e746113dc0e588ec79046976e794f455c37796d
git worktree add --detach "$PRODUCT" 4d4036ef51357056db4e7593023c5c500cd38cb5
cd "$REVIEW"
git apply --check "$PACKAGE/DEVICE-CANDIDATE-CALLER.patch"
git apply --index "$PACKAGE/DEVICE-CANDIDATE-CALLER.patch"
test "$(git write-tree)" = 6e79996c55c2672cd601db1749702f0a92ae9a34
test "$(git hash-object .github/workflows/android-ui.yml)" = af76ec03395d78430347933dfa94ead8f3198916
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PRODUCT" python3 "$PACKAGE/VERIFY-PROPOSAL.py" --product "$PRODUCT"
(cd "$PACKAGE" && sha256sum --strict -c SHA256SUMS)
\`\`\`

The complete source-pinned package preparation may be repeated on a local Linux x86_64 verification host with sufficient scratch storage. Official publisher archive and Maven byte retrieval are the only network inputs. The exact local verification recorded here already streamed and verified all 11 publisher archives, and replayed the pinned Java 17 and Gradle dependency resolver from a local file repository. It did not install the entire Android device image or NDK into the local SDK. The local replay receipts name the exact invoked commands. [Process evidence](raw/processes/)

\`\`\`bash
cd "$PRODUCT"
export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PWD"
export STATE=/absolute/empty/wp11-review-state
mkdir -m 700 "$STATE" "$STATE/evidence"
supply="$REVIEW/.github/wp11-device-supply-009"
resolver="$REVIEW/.github/scripts/wp11-device-dependencies.init.gradle"
python3 "$REVIEW/.github/scripts/wp11-device-supply-009.py" materialize --state "$STATE" \\
  --lock "$supply/supply.json" --metadata "$supply/verification-metadata.xml" --resolver "$resolver"
export JAVA_HOME="$STATE/toolchain/jdk" ANDROID_HOME="$STATE/toolchain/sdk"
export ANDROID_SDK_ROOT="$ANDROID_HOME" GRADLE_USER_HOME="$STATE/dependency-home"
export ANDROID_USER_HOME="$STATE/android-user" WP11_PINNED_MAVEN="$STATE/maven"
mkdir -m 700 "$ANDROID_USER_HOME"
git worktree add --detach "$STATE/build-model" 4d4036ef51357056db4e7593023c5c500cd38cb5
(
  cd "$STATE/build-model"
  mkdir -p gradle
  cp -- "$supply/verification-metadata.xml" gradle/verification-metadata.xml
  "$STATE/toolchain/gradle/bin/gradle" --offline --no-daemon --dependency-verification strict \\
    -Pandroid.builder.sdkDownload=false -I "$resolver" :app:wp11ResolveExternalInputs
)
python3 "$REVIEW/.github/scripts/wp11-device-supply-009.py" admit --state "$STATE" \\
  --lock "$supply/supply.json" --metadata "$supply/verification-metadata.xml" --resolver "$resolver"
\`\`\`

Use the inspected source-pinned workflow patch as the execution proposal. After exact independent approval and the owner-side checks in this package, the earlier \`device-candidate\` dispatch and artifact retrieval sequence still applies. Set all caller-specific pins to the approved successor, use the existing workflow registry, confirm zero prior dispatches and record the actual run ID before monitoring. Query provider inventory after ambiguous dispatch. [Dispatch and retrieval commands](../device-priority-008/REPRODUCE.md)
