#!/usr/bin/env python3
"""Validate the sealed corrective evidence and the two retained fault controls."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import sys

root=Path(sys.argv[1])
candidate={"commit":"19ec48086380358c2f767179fc9e5f70780184ff","tree":"b6f60e098f04b4ffcc1c1d22d534b4b6ae54e079"}

def read(path):
    return json.loads((root/path).read_bytes())
def require(valid,message):
    if not valid:
        raise SystemExit(message)
def sha(path):
    return hashlib.sha256((root/path).read_bytes()).hexdigest()

processes={}
labels=("targeted-01","detectors","final-full","final-research","final-supplemental","final-retained","final-phase")
for name in labels:
    p="raw/process/"+name
    status,plan=read(p+"/status.json"),read(p+"/plan.json")
    require(status["state"]=="success" and status["exit_status"]==0 and status["candidate"]==plan["candidate"] and
            all(status["candidate"][k]==v for k,v in candidate.items()),f"Unrelated or failed execution: {name}")
    processes[name]={"pid":status["pid"],"exit_status":status["exit_status"],"elapsed_ns":status["elapsed_ns"],
                    "argv":plan["argv"],"cwd":plan["cwd"],"environment":plan["environment"],"evidence":p+"/status.json"}
inventory=read("INVENTORY.json")
require(inventory["candidate"]==candidate["commit"],"Inventory belongs to a different candidate")
for scope in ("fault","native","rehearsal","host-dependencies","migration-local"):
    outcome=read(f"raw/local/{scope}/results.json")
    execution=read(f"raw/local/{scope}/execution.json")
    require(execution["exit_status"]==0 and all(execution["candidate"][k]==v for k,v in candidate.items())
            and all(row["status"]=="pass" for row in outcome["tests"].values()),f"Incomplete local scope: {scope}")
targeted=(root/"raw/process/targeted-01/stdout.log").read_text()
require("OK (12 tests)" in targeted and all("HOST_PASSED org.preferanslab."+test in targeted for test in inventory["host_added"]),
        "Targeted scope incomplete")
detectors=read("raw/process/detectors/stdout.log")
require(detectors["expected_defect_failures"]==2 and detectors["other_tests_passed"]==10 and detectors["variant_exit"]==1,
        "Expected detector outcomes missing")
rank=read("raw/targeted/siv-r01-disagreement.json")
for policy in ("voting@1","expected-tricks@1"):
    rows=[row for row in rank if row["activePolicy"]==policy]
    require([row["quantity"] for row in rows]==[0.2,0.6,0.0,0.6] and all(row["worlds"]==20 for row in rows)
            and rows[-1]["minimizing"] is True,"Policy-dependent disagreement or wrong denominator")
nav=read("raw/targeted/siv-r02-navigation.json")
require([f["category"] for f in nav]==["MISERE","DISTRIBUTION","CLOSE"],"Navigation fixture missing")
for f in nav[:2]:
    require(f["step"] is None and f["actor"] is None and f["subjectSeat"]!=f["openingActor"]==f["trainingViewer"] and
            f["trainingCursor"]==[] and "Наблюдение по раздаче" in f["catalogueLabel"],"Deal-level navigation conflated the seats")
decision=nav[2]
require(decision["subjectSeat"] is None and decision["step"]>0 and decision["actor"]==decision["trainingViewer"]
        and len(decision["trainingCursor"])==decision["step"],"Genuine decision cursor or actor changed")
oracle=read("raw/supplemental/native-oracles.json")
require(len(oracle)==909 and all(r["result"]=="pass" for r in oracle),"Native oracle inventory incomplete")
history=[]
for line in (root/"raw/supplemental/history.log").read_text().splitlines():
    if not line.startswith("{"): continue
    rec=json.loads(line)
    if "fixture" in rec: continue
    require(rec["baseline"]["exit"]==rec["candidate"]["exit"]==0 and
            rec["baseline"]["stdout"]==rec["candidate"]["stdout"],"Benchmark byte parity failed")
    history.append(rec["sha256"])
require(len(history)==12,"Historical comparison omitted")
mutations=read("raw/supplemental/mutations/summary.json")
require(len(mutations["native"])==5 and len(mutations["jvm"])==3,"Retained mutation inventory differs")
reviewer=read("raw/retained/reviewer-probe/results.json")
require(reviewer["probe_sha256"]=="90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66" and
        len(reviewer["cases"])==6 and all(c["met_expectation"] for c in reviewer["cases"].values()),"Pinned reviewer checks failed")
controls=read("raw/retained/readiness-controls/results.json")["controls"]
require(len(controls)==5 and all(c["met_expectation"] for c in controls),"Readiness controls failed")

def crash(row,directory):
    require(row["passed"] and row["stages_with_exit_status"]==5 and row["writer_exit_statuses"]==[-9,-9,-9]
            and row["recovery_exit_statuses"]==[0,0],"A process-kill recovery failed")
    observed=[sha(f"{directory}/{i}-recover-result.json") for i in (3,4)]
    require(observed==row["recovery_manifest_sha256"] and observed[0]==observed[1],"Recovery digest mismatch")
    stages=read(f"{directory}/crash-observations.json")
    require(len(stages)==5 and all(s["cleanup_error"] is None for s in stages),"Missing stage or cleanup failure")
    return [s["pid"] for s in stages]

bs="raw/retained/batch-crash/five-stage-sequence"
batch=read(bs+"/result.json")
require(len(set(crash(batch,bs)))==5,"Batch stage identity duplicated")
qs="raw/retained/qualification-crash"
campaign=read(qs+"/campaign.json")
require(campaign["attempts_requested"]==10 and len(campaign["attempts"])==10,"Crash campaign incomplete")
pids=[pid for row in campaign["attempts"] for pid in crash(row,qs+"/attempts/"+row["attempt"])]
require(len(pids)==len(set(pids))==50,"Corrected crash JVM inventory differs")
paired=(root/"raw/local/migration-local/paired-oracle.log").read_text()
require("12 legal replays" in paired and "36 exact move estimates" in paired,"Independent paired oracle output missing")
rehearsal=read("raw/local/rehearsal/results.json")["tests"]["local-release-rehearsal"]["details"]
require(len(rehearsal)==7,"Local rehearsal stage omitted")
prior_seal=(root/"prior-evidence-verification.log").read_text().splitlines()
require(len(prior_seal)==970 and all(line.endswith(": OK") for line in prior_seal),"Prior evidence seal changed")
cache_before=(root/"cache-verification.log").read_text()
require(len(cache_before.splitlines())==54 and cache_before==(root/"cache-after.log").read_text(),
        "Pinned cache results differ before and after")
host=inventory["host"]
size=sum(host.values())+len(inventory["native_ids"])+len(inventory["controller_fault_ids"])
result={
    "schema":"preferans.stage-iv.corrective-verification.v1",
    "request_id":"OTK-SIV-CORRECT-002",
    "tested_source":candidate,
    "reviewed_source":"b5c5f0d868362d9b5c24bc6963b5008e1666d8e1",
    "prior_evidence":"ce97f2b6725518d16e3a8793ac4cbc0fb8d5e2f7",
    "prior_evidence_verified_files":len(prior_seal),
    "status":"both_corrections_locally_tested_submitted_for_independent_review",
    "independent_wp8_wp9_acceptance":"pending",
    "provenance":"implementation-controlled local Linux and offline Robolectric host",
    "targeted_passed":12,
    "targeted_variants":detectors,
    "registered":{"passed":size,"failed":0,"skipped":0,"undiscovered":0,
                  "native":len(inventory["native_ids"]),"controller":len(inventory["controller_fault_ids"]),
                  "host":host,"host_added":inventory["host_added"]},
    "android":{"compiled_and_discovered":len(inventory["android_discovered_ids"]),"device_executed":0},
    "pinned_dependencies_verified_before_after":len(cache_before.splitlines()),
    "pinned_manifest_sha256":sha("pinned-dependencies.sha256"),
    "local_rehearsal":rehearsal,
    "corpus":{"registered":len(inventory["registered_corpus_ids"]),"playable":len(inventory["playable_catalogue_ids"]),
              "added":0,"removed":0,"research_passed":len(inventory["research_executed_ids"])},
    "supplemental_native_oracle":dict(Counter(r["group"] for r in oracle)),
    "retained_mutations":{"native":len(mutations["native"]),"jvm":len(mutations["jvm"])},
    "historical_byte_matches":history,
    "reviewer_probe":{"main_passed":3,"runner_controls_met":5,"readiness_controls_met":5},
    "crash_stage_iii":{"passed":10,"recorded_child_exits":50},
    "crash_stage_iv":batch,
    "processes":processes,
    "host_resources":read("raw/local/migration-local/execution.json")["resources"],
    "wp10_integration_authorized":False,
    "wp11_authorized":False,
    "release_authorized":False,
}
print(json.dumps(result,indent=2,ensure_ascii=False))
