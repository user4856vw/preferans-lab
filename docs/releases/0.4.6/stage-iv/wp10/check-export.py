#!/usr/bin/env python3
"""Independent decoding of the retained host export and migration fixtures."""
import csv
import json
from pathlib import Path
import sys

root = Path(sys.argv[1])


def read(name):
    return json.loads((root / f"wp10-{name}.json").read_bytes())


def rows(name):
    with (root / f"wp10-{name}.csv").open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream, strict=True))


paired = read("paired-failed")
paired_rows = rows("paired-failed")
assert len(paired_rows) == 1
p = paired_rows[0]
assert None not in p
assert p["schema"] == "org.preferanslab.paired-summary-csv/1"
assert p["message"] == paired["message"] == 'Ошибка, "мир"\r\nNext line'
for export, source in {"reference": "a", "candidate": "b", "opponents": "opponents",
                       "sampling": "sampling", "seed": "seed", "budget": "budget"}.items():
    assert p[export] == str(paired["config"][source])
for key in ("requested", "started", "failed", "censored"):
    assert int(p[key]) == paired[key]
assert p["mean_signed_delta"] == p["cluster_se"] == p["interval_95_low"] == ""
assert p["state"] == paired["state"] == "failed"

paused = read("batch-attempt")
interrupted = read("batch-interrupted")
b, = rows("batch-interrupted")
assert b["schema"] == "org.preferanslab.automatic-report/1"
assert b["run_id"] == paused["runId"] == interrupted["runId"]
assert b["run_digest"] == paused["runDigest"] == interrupted["runDigest"]
assert int(b["attempts"]) == interrupted["attempt"] == 2
assert int(b["lost_reservation_ms"]) == interrupted["budgetReservationMs"]
assert (int(b["completed"]), int(b["failed"]), int(b["censored"]), int(b["not_started"])) == (0, 0, 1, 3)
assert paused["evaluatedWorlds"] == 0 and interrupted["evaluatedWorlds"] is None
for row in (paused, interrupted):
    assert not ({"hands", "path", "analysisSeed", "decisions"} & row.keys())

legacy = read("legacy-preservation")
assert legacy["beforeSha256"] == legacy["afterSha256"]
assert legacy["projected"]["unidentifiedCurrentLedgerRows"] == 1
assert sum(row["settled"] for row in legacy["projected"]["competitive"]) == 1
print(json.dumps({"paired_unicode_csv_parity": True, "nullable_interval_and_sampling": True,
                  "batch_attempt_and_censored_parity": True, "legacy_before_after_equal": True,
                  "legacy_sha256": legacy["beforeSha256"]}, indent=2))
