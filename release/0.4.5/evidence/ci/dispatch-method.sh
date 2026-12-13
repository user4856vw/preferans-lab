#!/usr/bin/env bash
set -euo pipefail
candidate=${1:?candidate commit}
last_run=${2:?previous run ID}
label=${3:?evidence label}
branch=engineering/0.4.5-consolidated
root=/workspace/work/045-release-evidence
[[ "$candidate" =~ ^[0-9a-f]{40}$ && "$last_run" =~ ^[0-9]+$ && "$label" =~ ^[a-z0-9-]+$ ]]
[[ "$(git rev-parse HEAD)" == "$candidate" ]]
[[ "$(git ls-remote --heads origin "refs/heads/$branch" | cut -f1)" == "$candidate" ]]
[[ "$(gh api "repos/user4856vw/preferans-lab/actions/runs/$last_run" --jq .status)" == completed ]]
[[ "$(gh api "repos/user4856vw/preferans-lab/actions/workflows/436102236/runs?event=workflow_dispatch&head_sha=$candidate" --jq .total_count)" == 0 ]]
jq -n --arg ref "$branch" --arg commit "$candidate" '{ref:$ref, inputs:{candidate:$commit}}' > "$root/dispatch-$label-request.json"
set +e
gh api --include --method POST repos/user4856vw/preferans-lab/actions/workflows/436102236/dispatches --input "$root/dispatch-$label-request.json" |
  tee "$root/dispatch-$label-response.log"
result=${PIPESTATUS[0]}
printf 'Exit status %s\n' "$result" | tee -a "$root/dispatch-$label-response.log"
exit "$result"
