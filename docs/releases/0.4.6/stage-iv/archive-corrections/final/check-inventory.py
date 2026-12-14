#!/usr/bin/env python3
"""Compare archive-corrective execution with the last sealed WP8–WP9 inventory."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

source,local,research=map(Path,sys.argv[1:])
prior="528e08d746da931f29846e9b74875524f8729dfa"
prefix="docs/releases/0.4.6/stage-iv/corrections"
added={f"StageFourArchiveIntegrityVerification#{name}" for name in (
    "validatesPartialPrefixAndTrickCountBeforePublicationAndDuringRecovery",
    "committedReadDoesNotRepairOrAcceptResealedContradictoryBackup",
    "completeAttemptInventoryPreservesBackupsAndDistinguishesUncommittedTemps",
    "resourceFloorAllowsOverheadAndRejectsElapsedOrCpuRollbackIndependently",
    "interruptedReservationIsChargedOnceAcrossBothRecoveryBoundaries",
)}

def git(*args):
    return subprocess.check_output(["git","-C",str(source),*args])
def at(name):
    return git("show",f"{prior}:{name}")
def read(p):
    return json.loads(p.read_bytes())
def require(valid,message):
    if not valid:
        raise SystemExit(message)
def unique(values):
    require(len(values)==len(set(values)),"Duplicated inventory identity")
    return set(values)

old=json.loads(at(prefix+"/raw/local/migration-local/test-inventory.json"))
new=read(local/"migration-local/test-inventory.json")
require(old.keys()==new.keys(),"Host lane removed")
for name in old:
    base, now=unique(old[name]),unique(new[name])
    expected=added if name=="robolectric" else set()
    require(now==base|expected,f"Unexpected change in {name}")
hostlog=(local/"migration-local/robolectric.log").read_text()
for event in ("DISCOVERED","TEST","PASSED"):
    observed=re.findall(rf"^HOST_{event} org\.preferanslab\.(\S+)$",hostlog,re.M)
    require(unique(observed)==set(new["robolectric"]),f"Robolectric {event} inventory differs")
require(not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)",hostlog,re.M),"Unsuccessful host execution")
old_summary=json.loads(at(prefix+"/INVENTORY.json"))
native_rows=ET.parse(local/"native/ctest.xml").findall(".//testcase")
require(all(all(c.tag in {"properties","system-out","system-err"} for c in n) for n in native_rows),"Native failure or skip")
native=unique([n.attrib["name"] for n in native_rows])
require(native==set(old_summary["native_ids"]),"Native inventory differs")
fault=read(local/"fault/results.json")["tests"]
require(set(fault)==set(old_summary["controller_fault_ids"]) and all(v["status"]=="pass" for v in fault.values()),
        "Fault inventory differs")
android=unique((local/"migration-local/discovery.txt").read_text().splitlines())
require(android==set(old_summary["android_discovered_ids"]),"Android discovery inventory changed")
paths=("docs/releases/0.4.6/stage-ii/corrections/corpus/index.json","app/src/main/assets/training-library.json")
hashes={}
for name in paths:
    current=(source/name).read_bytes()
    require(current==at(name),f"Changed corpus bytes: {name}")
    hashes[name]=hashlib.sha256(current).hexdigest()
corpus=read(source/paths[0])
case_ids=unique([row["id"] for row in corpus["cases"]])
playable=unique([row["id"] for row in read(source/paths[1]) if "hands" in row or "auction" in row])
require(case_ids==set(old_summary["registered_corpus_ids"]) and len(case_ids)==331,"Corpus identity set changed")
require(playable==set(old_summary["playable_catalogue_ids"]) and len(playable)==164,"Playable identity set changed")
source_only=[f"AK-CALC-{n:03}" for n in range(1,9)]
require(set(source_only)<=case_ids and not set(source_only)&playable and
        {"AK-BEAUTY-006","AK-CALC-009"}<=playable,"Recovered classification changed")
rows=read(research/"results.json")["cases"]
executed=unique([r["id"] for r in rows if not r["id"].endswith(("-build","-configure","-compile"))])
require(len(rows)==59 and all(r["exit_status"]==0 for r in rows) and executed==set(old_summary["research_executed_ids"]),
        "Corpus execution differs")
print(json.dumps({
    "candidate":git("rev-parse","HEAD").decode().strip(),"reviewed_evidence":prior,
    "host":{key:len(ids) for key,ids in new.items()},"host_added":sorted(added),"host_removed":[],
    "native_ids":sorted(native),"controller_fault_ids":sorted(fault),
    "android_discovered_ids":sorted(android),"android_executed":0,
    "registered_corpus_ids":sorted(case_ids),"playable_catalogue_ids":sorted(playable),
    "corpus_added":[],"corpus_removed":[],"playable_added":[],"playable_removed":[],
    "corpus_file_sha256":hashes,"source_only_exercises":source_only,"research_executed_ids":sorted(executed)
},indent=2,ensure_ascii=False))
