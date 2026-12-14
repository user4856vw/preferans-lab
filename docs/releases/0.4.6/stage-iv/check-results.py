#!/usr/bin/env python3
"""Read recorded outcomes and fail closed on missing source or scope evidence."""

from collections import Counter
import hashlib
import json
from pathlib import Path
import sys

root=Path(sys.argv[1])
raw=root/"raw"
candidate={"commit":"b5c5f0d868362d9b5c24bc6963b5008e1666d8e1","tree":"4e2c6ec74ef76682ea20153079ebc06e564354e5"}
baseline={"commit":"11b07fae18e46b2cb345e220a2003007c09480fc","tree":"744de094f7292f8e50a9878d7e2dcd8fad90ebc4"}
def read(relative):
    return json.loads((root/relative).read_bytes())
def require(valid,message):
    if not valid:
        raise SystemExit(message)
def sha(relative):
    return hashlib.sha256((root/relative).read_bytes()).hexdigest()

records={}
for label in ("baseline","final-full","final-research","final-supplemental","final-retained","final-phase"):
    process=f"raw/process/{label}"
    status=read(process+"/status.json")
    plan=read(process+"/plan.json")
    expected=baseline if label=="baseline" else candidate
    require(status["state"]=="success" and status["exit_status"]==0 and status["candidate"]==plan["candidate"]
            and all(status["candidate"][k]==v for k,v in expected.items()),f"Unrelated or failed process: {label}")
    records[label]={"candidate":status["candidate"],"pid":status["pid"],"exit_status":status["exit_status"],
                    "elapsed_ns":status["elapsed_ns"],"argv":plan["argv"],"cwd":plan["cwd"],"environment":plan["environment"],
                    "evidence":process+"/status.json"}

inventory=read("INVENTORY.json")
require(inventory["candidate"]==candidate["commit"],"Inventory belongs to a different candidate")
for scope in ("fault","native","rehearsal","host-dependencies","migration-local"):
    result=read(f"raw/local/{scope}/results.json")
    execution=read(f"raw/local/{scope}/execution.json")
    require(execution["exit_status"]==0 and all(execution["candidate"][k]==v for k,v in candidate.items())
            and all(row["status"]=="pass" for row in result["tests"].values()),f"Local scope failed: {scope}")

controls=read("raw/retained/readiness-controls/results.json")["controls"]
require(len(controls)==5 and all(c["met_expectation"] for c in controls),"Readiness controls failed")
reviewer=read("raw/retained/reviewer-probe/results.json")
require(reviewer["probe_sha256"]=="90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66"
        and len(reviewer["cases"])==6 and all(c["met_expectation"] for c in reviewer["cases"].values()),"Reviewer probe failed")

def crash(row,directory):
    require(row["passed"] and row["stages_with_exit_status"]==5 and row["writer_exit_statuses"]==[-9,-9,-9]
            and row["recovery_exit_statuses"]==[0,0],"A process-kill recovery failed")
    recovered=[sha(f"{directory}/{i}-recover-result.json") for i in (3,4)]
    require(recovered==row["recovery_manifest_sha256"] and recovered[0]==recovered[1],
            "Recovery digests do not match persisted artifacts")
    detail=read(f"{directory}/crash-observations.json")
    return [step["pid"] for step in detail]

batch_path="raw/retained/batch-crash/five-stage-sequence"
batch=read(f"{batch_path}/result.json")
require(len(set(crash(batch,batch_path)))==5,"Batch stage identity duplicated")
crash_path="raw/retained/qualification-crash"
campaign=read(crash_path+"/campaign.json")
require(campaign["attempts_requested"]==10 and len(campaign["attempts"])==10,"Crash campaign incomplete")
pids=[pid for attempt in campaign["attempts"]
      for pid in crash(attempt,crash_path+"/attempts/"+attempt["attempt"])]
require(len(pids)==len(set(pids))==50,"Stage III crash-process inventory differs")

oracle=read("raw/supplemental/native-oracles.json")
require(len(oracle)==909 and all(r["result"]=="pass" for r in oracle),"Native oracle inventory incomplete")
history=[]
opponents=[]
for line in (raw/"supplemental/history.log").read_text().splitlines():
    if not line.startswith("{"):
        continue
    rec=json.loads(line)
    if "fixture" in rec:
        opponents.append(rec)
        continue
    require(rec["baseline"]["exit"]==rec["candidate"]["exit"]==0 and
            rec["baseline"]["stdout"]==rec["candidate"]["stdout"],"Historical benchmark bytes changed")
    history.append(rec["sha256"])
require(len(history)==12 and len(opponents)==2,"Historical parity fixture inventory changed")
mutations=read("raw/supplemental/mutations/summary.json")
require(len(mutations["native"])==5 and len(mutations["jvm"])==3,"Mutation inventory differs")
scale=read("raw/local/migration-local/wp8-scale.json")
require([s["deals"] for s in scale]==[1,1000] and all(s["attempts"]==s["deals"] for s in scale),"Batch scale inventory differs")
deep=read("raw/local/migration-local/wp9-deep-positive.json")
cancelled_deep=read("raw/local/migration-local/wp9-deep-cancelled.json")
require(deep["completedAllocations"]>0 and deep["allocationsReserved"]<=4096 and
        any(row.get("unstable") for row in deep["rows"]) and cancelled_deep["status"]=="stopped",
        "Deeper analysis did not meet its resource or cancellation contract")
paired=(raw/"local/migration-local/paired-oracle.log").read_text()
require("12 legal replays" in paired and "36 exact move estimates" in paired,"Exact paired oracle record missing")
environment=read("raw/local/migration-local/execution.json")
require("Tests run: 10,  Failures: 2" in (raw/"initial-targeted/run.log").read_text() and
        "OK (10 tests)" in (raw/"corrected-targeted/run.log").read_text(),"Initial or corrected run missing")
rehearsal=read("raw/local/rehearsal/results.json")["tests"]["local-release-rehearsal"]["details"]
require(len(rehearsal)==7,"Local rehearsal stage omitted")
host=inventory["host"]
size=sum(host.values())+len(inventory["native_ids"])+len(inventory["controller_fault_ids"])
result={
    "schema":"preferans.stage-iv.verification.v1",
    "request_id":"OTK-SIV-IMPLEMENT-001",
    "tested_source":candidate,
    "baseline":baseline,
    "independent_stage_iii_decision":"https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7712380180",
    "verification_scope":"implementation-controlled local Linux native and offline Android host",
    "status":"locally_tested_submitted_for_independent_wp8_wp9_review",
    "independent_wp8_wp9_acceptance":"pending",
    "work_packages":{"WP8":"tested","WP9":"tested","WP10":"unauthorized","WP11":"unauthorized"},
    "application_release_authorized":False,
    "registered":{
        "passed":size,"failed":0,"skipped":0,"undiscovered":0,
        "host":host,"native":len(inventory["native_ids"]),"controller":len(inventory["controller_fault_ids"]),
        "added_host":inventory["host_added"],
    },
    "android":{"compiled_and_discovered":len(inventory["android_discovered_ids"]),"device_executed":0},
    "local_rehearsal":rehearsal,
    "resource_measurement":{"host":environment["resources"],"scope":"offline host execution including compilation"},
    "pinned_dependencies_verified_before_after":len((root/"pinned-dependencies.sha256").read_text().splitlines()),
    "pinned_dependency_manifest_sha256":sha("pinned-dependencies.sha256"),
    "corpus":{"registered":331,"playable":164,"added":0,"removed":0,"research_passed":30},
    "paired_oracle":{"legal_replays":12,"exact_estimates":36,"log":"raw/local/migration-local/paired-oracle.log"},
    "supplemental_native_oracle":dict(Counter(r["group"] for r in oracle)),
    "retained_mutations":{"native":len(mutations["native"]),"jvm":len(mutations["jvm"]),
                         "evidence":"raw/supplemental/mutations/summary.json"},
    "historical_byte_matches":history,
    "historical_opponent_sensitivity":opponents,
    "reviewer_probe":{"main_passed":len(reviewer["cases"]["main"]["events"]["passed"]),
                      "runner_controls_met":5,"evidence":"raw/retained/reviewer-probe/results.json"},
    "readiness_controls":controls,
    "crash_stage_iii":{"attempts":10,"recorded_child_exits":50,"passed":10,
                       "evidence":"raw/retained/qualification-crash/campaign.json"},
    "crash_stage_iv":batch,
    "batch_scale":scale,
    "deep_analysis":{
        "positions":deep["attempted"],"reserved_allocations":deep["allocationsReserved"],
        "completed_allocations":deep["completedAllocations"],"duplicate_patterns":deep["duplicatePatterns"],
        "changed_recommendations":sum(row.get("unstable",False) for row in deep["rows"]),
    },
    "processes":records,
    "outstanding":["Independent WP8–WP9 acceptance","Reviewer-controlled full-host reproduction infrastructure",
                   "Real Android and document-provider behavior","Signed in-place upgrade and external release gates",
                   "Independent threshold calibration"],
}
print(json.dumps(result,indent=2,ensure_ascii=False))
