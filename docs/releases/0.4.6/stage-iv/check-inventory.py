#!/usr/bin/env python3
"""Check the exact accepted Stage III identity sets against Stage IV execution."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

source, baseline, full, research = map(Path, sys.argv[1:])
accepted = "11b07fae18e46b2cb345e220a2003007c09480fc"
qual = "docs/releases/0.4.6/stage-iii/qualification"
host = "migration-local/test-inventory.json"
new_classes = ("StageFourExperimentVerification#", "StageFourTriageVerification#")

def git(*args):
    return subprocess.check_output(["git","-C",str(source),*args])

def read(path):
    return json.loads(path.read_bytes())

def require(condition, message):
    if not condition:
        raise SystemExit(message)

def unique(values):
    require(len(values)==len(set(values)),"Duplicated inventory identity")
    return set(values)

def native(path):
    rows=ET.parse(path).findall(".//testcase")
    require(rows and all(all(n.tag in {"properties","system-out","system-err"} for n in r) for r in rows),
            "Native test failed, skipped or omitted")
    return unique([r.attrib["name"] for r in rows])

def faults(path):
    report=read(path)["tests"]
    require(all(v["status"]=="pass" for v in report.values()),"Fault test failed")
    return set(report)

for path in ("app/src/androidTest","app/src/test","tests/literature","app/src/main/assets",
             "docs/releases/0.4.6/stage-ii","release/atomic/CONTRACT.json"):
    require(not git("diff","--name-only",accepted,"HEAD","--",path),f"Changed accepted content: {path}")

old_host=read(baseline/host)
new_host=read(full/host)
delta={}
require(old_host.keys()==new_host.keys(),"Host lane removed")
for name in old_host:
    previous,current=unique(old_host[name]),unique(new_host[name])
    require(previous<=current,f"Host methods removed from {name}")
    delta[name]=sorted(current-previous)
require(sum(map(len,delta.values()))==10 and all(n.startswith(new_classes) for n in delta["robolectric"]),
        "WP8/WP9 registered host additions differ")
log=(full/"migration-local/robolectric.log").read_text()
kinds=[re.findall(rf"^HOST_{label} org\.preferanslab\.(\S+)$",log,re.M)
       for label in ("DISCOVERED","TEST","PASSED")]
require(all(unique(group)==set(new_host["robolectric"]) for group in kinds) and
        not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)",log,re.M),
        "Registration and successful execution disagree")
old_independent=json.loads(git("show",f"{accepted}:{qual}/raw/full/{host}"))
require(old_independent==old_host,"The baseline replay disagrees with accepted host evidence")
native_before=native(baseline/"native/ctest.xml")
native_after=native(full/"native/ctest.xml")
require(native_before==native_after,"Native inventory changed")
require(native_after==unique([node.attrib["name"] for node in ET.fromstring(
    git("show",f"{accepted}:{qual}/raw/full/native/ctest.xml")).findall(".//testcase")]),
    "Native inventory differs from the accepted evidence")
fault_before=faults(baseline/"fault/results.json")
fault_after=faults(full/"fault/results.json")
require(fault_after==fault_before,"Controller fault inventory changed")

android_path="migration-local/discovery.txt"
android=unique((full/android_path).read_text().splitlines())
require(android==unique((baseline/android_path).read_text().splitlines()) and
        android==unique(git("show",f"{accepted}:{qual}/raw/full/{android_path}").decode().splitlines()),
        "Android instrumentation discovery inventory changed")

corpus_path="docs/releases/0.4.6/stage-ii/corrections/corpus/index.json"
catalogue_path="app/src/main/assets/training-library.json"
digests={}
for name in (corpus_path,catalogue_path):
    current=(source/name).read_bytes()
    require(current==git("show",f"{accepted}:{name}"),f"Accepted corpus bytes changed: {name}")
    digests[name]=hashlib.sha256(current).hexdigest()
corpus=read(source/corpus_path)
cases={row["id"]:row for row in corpus["cases"]}
playable=unique([row["id"] for row in read(source/catalogue_path) if "hands" in row or "auction" in row])
historical=read(source/qual/"initial-inventory.json")
require(len(cases)==len(corpus["cases"])==331 and set(cases)==set(historical["case_ids"]), "Corpus ID changed")
require(len(playable)==164 and playable==set(historical["playable_ids"]),"Playable catalogue ID changed")
for n in range(1,9):
    key=f"AK-CALC-{n:03}"
    require(key in cases and key not in playable and cases[key]["stage_ii_validation"]=="verified_source_transcription" and
            "playable_fixture_sha256" not in cases[key],f"Source exercise misrepresented: {key}")
require({"AK-BEAUTY-006","AK-CALC-009"}<=playable,"Recovered playable case missing")

research_rows=read(research/"results.json")["cases"]
require(len(research_rows)==59 and all(r["exit_status"]==0 for r in research_rows),"Research suite incomplete")
executed=unique([r["id"] for r in research_rows if not r["id"].endswith(("-build","-configure","-compile"))])
require(len(executed)==30,"Research suite count differs")
print(json.dumps({
    "candidate":git("rev-parse","HEAD").decode().strip(),
    "accepted_baseline":accepted,
    "host":{key:len(value) for key,value in new_host.items()},
    "host_added":delta,
    "host_removed":[],
    "native_ids":sorted(native_after),
    "controller_fault_ids":sorted(fault_after),
    "android_discovered_ids":sorted(android),
    "android_executed":0,
    "registered_corpus_ids":sorted(cases),
    "playable_catalogue_ids":sorted(playable),
    "corpus_added":[],"corpus_removed":[],"playable_added":[],"playable_removed":[],
    "corpus_categories":dict(sorted(Counter(r["category"] for r in cases.values()).items())),
    "corpus_file_sha256":digests,
    "source_exercises_without_playable_fixture":[f"AK-CALC-{n:03}" for n in range(1,9)],
    "research_executed_ids":sorted(executed),"research_setup_steps":len(research_rows)-len(executed),
},indent=2,ensure_ascii=False))
