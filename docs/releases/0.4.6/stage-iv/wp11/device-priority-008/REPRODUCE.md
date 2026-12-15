# Reproduction and later execution

## Inspect the proposal offline

Use the existing repository and Git, Bash, Python with PyYAML, and an empty reviewer work directory. \`PLAN_DIR\` is this review package directory from the evidence branch. The expected caller is a draft and the product tree is immutable.

\`\`\`bash
git worktree add --detach "$SCRATCH/wp11-draft" 8e746113dc0e588ec79046976e794f455c37796d
cd "$SCRATCH/wp11-draft"
sha256sum "$PLAN_DIR/PROPOSED-CALLER.patch"
git apply --check "$PLAN_DIR/PROPOSED-CALLER.patch"
git apply --index "$PLAN_DIR/PROPOSED-CALLER.patch"
test "$(git write-tree)" = 9988806a0de2c834c399c9e2fe9640b42f847fb8
test "$(git hash-object .github/workflows/android-ui.yml)" = 6008398575d391037e2d30c4d05945add490859f
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$PWD" python3 "$PLAN_DIR/VERIFY-PROPOSAL.py"
(cd "$PLAN_DIR" && sha256sum --strict -c SHA256SUMS)
\`\`\`

The actual local draft commit is \`5dc9d296904293e3469aceb10b67bd1385c1ce88\`. The proposal patch is staged in the review material as text. A later approved branch creation must use the exact reviewed caller contents, an explicitly recorded caller SHA and an absent expected target ref. Inspect workflows and use \`[skip ci]\` on the branch creation commit. Verify the existing workflow registry ID and confirm that branch creation has no runs before a separate requested dispatch.

## Commands for use only after review and explicit authorization

After the exact caller ref, protected settings, verified Android supply and zero-charge evidence are in place, dispatch once. These commands document the approved future route. This assignment stops before dispatch.

\`\`\`bash
repository=user4856vw/preferans-lab
branch=engineering/0.4.6-wp11-device-candidate-008
candidate=4d4036ef51357056db4e7593023c5c500cd38cb5
: "${APPROVED_CALLER:?Use the caller SHA independently approved for this one execution}"
test "$(git ls-remote --refs "https://github.com/$repository.git" "refs/heads/$branch" | cut -f1)" = "$APPROVED_CALLER"
test "$(gh api "repos/$repository/actions/workflows/436102236/runs?branch=$branch&event=workflow_dispatch" --jq .total_count)" = 0
gh workflow run android-ui.yml --repo "$repository" --ref "$branch" \\
  --field "candidate=$candidate" --field wp11_lane=device-candidate --field retry_run=
\`\`\`

After an uncertain response, query this workflow's run inventory for the approved branch and caller SHA. A discovered run is the execution to supervise. Resolve a proven missing or ambiguous dispatch with the owner before considering any later authorization.

\`\`\`bash
gh api "repos/$repository/actions/workflows/436102236/runs?branch=$branch&event=workflow_dispatch" \\
  | jq --arg caller "$APPROVED_CALLER" '.workflow_runs[] | select(.head_sha == $caller) | {id,html_url,status,conclusion,run_attempt}'
# Record the exact ID from the provider response.
gh run view "$RUN_ID" --repo "$repository" --json jobs,status,conclusion,headSha,url
gh run watch "$RUN_ID" --repo "$repository" --exit-status
gh api "repos/$repository/actions/runs/$RUN_ID/artifacts" \\
  --jq '.artifacts[] | {id,name,size_in_bytes,digest,expired,expires_at}'
gh run download "$RUN_ID" --repo "$repository" --name wp11-device-candidate-diagnostics --dir "$HANDOFF/diagnostics"
gh run download "$RUN_ID" --repo "$repository" --name wp11-device-candidate-pair --dir "$HANDOFF/pair"
(cd "$HANDOFF/pair" && sha256sum --strict -c SHA256SUMS)
apksigner verify --print-certs "$HANDOFF/pair/app.apk"
apksigner verify --print-certs "$HANDOFF/pair/instrumentation.apk"
aapt dump badging "$HANDOFF/pair/app.apk"
\`\`\`

If a raw ZIP is needed for the provider storage digest, use \`gh api "repos/$repository/actions/artifacts/$ARTIFACT_ID/zip" > artifact.zip\` and verify against the digest in the provider record. Verify that the pair manifest, installed APK observations and downloaded APK have identical hashes. Keep the signed APK in the approved device-candidate handoff scope. During the job recover observed existing process state and logs before taking action after an interface timeout.

For a separately authorized physical acceptance of the exact pair, verify the existing package identity and compatible version, and preserve its current user data. Use \`adb -s "$DEVICE" install -r "$HANDOFF/pair/app.apk"\` only on the selected device after authorization. Obtain the installed APK location with \`adb -s "$DEVICE" shell pm path org.preferanslab\` and measure its SHA-256. Record unchanged UID and first-install time from package metadata and actual restoration and gameplay observations. Exclude the emulator's corruption and deletion checks from the physical device procedure.
