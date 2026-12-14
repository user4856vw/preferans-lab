#!/usr/bin/env python3
"""Read the sealed scope and verify probe outcomes, inventories and held evidence."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import sys

root=Path(sys.argv[1])
candidate={"commit":"5ca6c4ee8cb6de816b492dcdc6607288f1646dd0","tree":"a28b347dcaa322d89447bea34ff1a68c874179c6"}
reviewer_ids={
    "org.preferanslab.OtkStageFourArchiveProbe#"+m for m in
    ("impossiblePartialTrickCountRejectedBeforePublication","logicallyFalseCommittedOutcomeRejectedOnRecovery",
     "orphanPublishedPartialOutsideCheckpointRejected","checkpointCannotRollBackRecordedResourceTime",
     "publicationCannotRollBackReservedResourceTime")
}

def read(path):
    return json.loads((root/path).read_bytes())
def require(valid,message):
    if not valid:
        raise SystemExit(message)
def sha(path):
    return hashlib.sha256((root/path).read_bytes()).hexdigest()

processes={}
labels=("targeted-final","final-full","final-research","final-supplemental","final-retained","final-phase")
for name in labels:
    p="raw/process/"+name
    status,plan=read(p+"/status.json"),read(p+"/plan.json")
    require(status["state"]=="success" and status["exit_status"]==0 and status["candidate"]==plan["candidate"] and
            all(status["candidate"][k]==v for k,v in candidate.items()),f"Unrelated or failed execution: {name}")
    processes[name]={"pid":status["pid"],"exit_status":status["exit_status"],"elapsed_ns":status["elapsed_ns"],
                    "argv":plan["argv"],"cwd":plan["cwd"],"environment":plan["environment"],"evidence":p+"/status.json"}

baseline=read("BASELINE.json")
require(baseline["candidate"]["commit"]=="19ec48086380358c2f767179fc9e5f70780184ff" and baseline["probe_compile_exit"]==0
        and baseline["probe_exit"]==1 and baseline["failed"]==5 and {c["id"] for c in baseline["cases"]}==reviewer_ids
        and all(c["result"]=="failed" and c["observed_failure"] for c in baseline["cases"]),"Sealed baseline identity differs")

def probe_passed(directory):
    stdout=(root/directory/"probe.stdout").read_text()
    require((root/directory/"compile.exit").read_text().strip()==(root/directory/"probe.exit").read_text().strip()=="0",
            "The exact reviewer probe did not exit successfully")
    for event in ("DISCOVERED","TEST","PASSED"):
        ids=re.findall(rf"^HOST_{event} (\S+)$",stdout,re.M)
        require(len(ids)==len(reviewer_ids) and set(ids)==reviewer_ids,f"Reviewer inventory differs for {event}")
    require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)",stdout,re.M),"Failed reviewer case")

probe_passed("raw/corrected-probe")
probe_passed("raw/final-archive-probe")
inventory=read("INVENTORY.json")
require(inventory["candidate"]==candidate["commit"],"Inventory belongs to a different candidate")
for scope in ("fault","native","rehearsal","host-dependencies","migration-local"):
    outcome=read(f"raw/local/{scope}/results.json")
    execution=read(f"raw/local/{scope}/execution.json")
    require(execution["exit_status"]==0 and all(execution["candidate"][k]==v for k,v in candidate.items())
            and all(row["status"]=="pass" for row in outcome["tests"].values()),f"Incomplete local scope: {scope}")
targeted=(root/"raw/process/targeted-final/stdout.log").read_text()
require("OK (17 tests)" in targeted and all("HOST_PASSED org.preferanslab."+test in targeted for test in inventory["host_added"]),
        "Targeted scope incomplete")
failure=(root/"raw/process/targeted-initial/stderr.log").read_text()
require("symbol:   class var" in failure and read("raw/process/targeted-initial/status.json")["exit_status"]==1,
        "Initial compiler failure was lost")
partial=read("raw/targeted/siv-r03-partial.json")
attempts=read("raw/targeted/siv-r04-inventory.json")
overhead=read("raw/targeted/siv-r05-overhead.json")
reservation=read("raw/targeted/siv-r05-interruption.json")
require(partial["prefixLength"]>3 and partial["structurallyValid"] and partial["publicationRejected"]
        and partial["recoveryRejected"],"Semantic prefix control incomplete")
require(all(attempts.values()),"Canonical/AtomicFile inventory controls incomplete")
require(overhead["checkpointElapsedMs"]>overhead["lastDurableElapsedMs"]
        and overhead["checkpointCpuMs"]>overhead["lastDurableCpuMs"]
        and all(overhead[k] for k in ("elapsedOnlyRejected","cpuOnlyRejected","journalRollbackRejected")),"Resource floor control incomplete")
require(reservation["chargedMs"]==reservation["reservationMs"]==20000 and reservation["recoveredAttempts"]==1
        and reservation["actualAllocations"] is None and reservation["recoveryIdempotent"]
        and reservation["legacyMarkerAccepted"] and reservation["undersizedReservationRejected"],"Lost reservation control incomplete")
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
require(len(history)==12,"Historical comparisons incomplete")
mutations=read("raw/supplemental/mutations/summary.json")
require(len(mutations["native"])==5 and len(mutations["jvm"])==3,"Retained mutation inventory differs")
reviewer=read("raw/retained/reviewer-probe/results.json")
require(reviewer["probe_sha256"]=="90a7d1bac8f720212b0e7bb7b4cd12e3a8e766ad7898631013bcb2cbf02cbe66" and
        len(reviewer["cases"])==6 and all(c["met_expectation"] for c in reviewer["cases"].values()),"Pinned Stage III reviewer checks failed")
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
prior_seals={"prior-wp8-wp9-seal.log":970,"prior-r01-r02-seal.log":866,"baseline-seal.log":26}
for path,count in prior_seals.items():
    seal=(root/path).read_text().splitlines()
    require(len(seal)==count and all(line.endswith(": OK") for line in seal),"Prior evidence seal changed")
cache_before=(root/"cache-verification.log").read_text()
require(len(cache_before.splitlines())==54 and cache_before==(root/"cache-after.log").read_text(),
        "Pinned cache results differ before and after")
host=inventory["host"]
size=sum(host.values())+len(inventory["native_ids"])+len(inventory["controller_fault_ids"])
result={
    "schema":"preferans.stage-iv.archive-corrective-verification.v1",
    "request_id":"OTK-SIV-ARCHIVE-003",
    "tested_source":candidate,
    "reviewed_source":baseline["candidate"],
    "reviewer_probe":baseline["probe"],
    "baseline_result":{"evidence_commit":"6a6a4e99d1f8b43bfd63b6d3a99ae1aed10b77ce","compile_exit":0,"discovered":5,"executed":5,"failed":5,
                       "process_exit":1,"mailbox_comment":7716332417},
    "corrected_immutable_probe":{"compile_exit":0,"process_exit":0,"passed":5,"ids":sorted(reviewer_ids),
                                 "where":["raw/corrected-probe","raw/final-archive-probe"]},
    "previous_seals_verified":prior_seals,
    "status":"archive_corrections_locally_tested_submitted_for_independent_review",
    "independent_wp8_wp9_acceptance":"pending",
    "provenance":"implementation-controlled local Linux and offline Robolectric host",
    "targeted_host_passed":17,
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
    "retained_stage_iii_probe":{"main_passed":3,"runner_controls_met":5,"readiness_controls_met":5},
    "crash_stage_iii":{"passed":10,"recorded_child_exits":50},
    "crash_stage_iv":batch,
    "processes":processes,
    "host_resources":read("raw/local/migration-local/execution.json")["resources"],
    "wp10_integration_authorized":False,
    "wp11_authorized":False,
    "release_authorized":False,
}
print(json.dumps(result,indent=2,ensure_ascii=False))
