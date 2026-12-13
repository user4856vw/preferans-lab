import json
import subprocess
import sys
import time
from datetime import datetime, timezone

run_id, sha = sys.argv[1:]
base = f"repos/user4856vw/preferans-lab/actions/runs/{run_id}"
errors = 0
while True:
    try:
        run = json.loads(subprocess.check_output(["gh", "api", base], timeout=20))
        jobs = json.loads(subprocess.check_output(["gh", "api", base + "/jobs"], timeout=20))
        if (str(run.get("id")) != run_id or run.get("head_sha") != sha or run.get("workflow_id") != 436102236
                or run.get("event") != "workflow_dispatch"):
            sys.exit("provider run has contradictory execution identity")
        errors = 0
        record = {"observed_at": datetime.now(timezone.utc).isoformat(),
                  "run": {key: run[key] for key in ("id", "status", "conclusion", "run_attempt", "head_sha",
                                                    "created_at", "updated_at", "html_url")},
                  "jobs": [{key: job.get(key) for key in ("id", "status", "conclusion", "started_at",
                                                          "completed_at", "steps")} for job in jobs["jobs"]]}
        print(json.dumps(record, sort_keys=True), flush=True)
        if run["status"] == "completed":
            sys.exit(0 if run["conclusion"] == "success" else 1)
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired, ValueError) as error:
        errors += 1
        print(f"observer failed attempt {errors}: {error}", file=sys.stderr, flush=True)
        if errors >= 2:
            sys.exit(2)
    time.sleep(45)
