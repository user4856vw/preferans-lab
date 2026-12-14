#!/usr/bin/env bash
# Compile the two old behaviors into a disposable classes directory.
set -euo pipefail
base="${1:?Pass verification root}"
verified="$base/targeted-build"
mutated="$base/mutation-build"
out="$base/detectors"
deps="${HOST_VERIFICATION_DEPS_DIR:?Pass verified host cache}"
mkdir "$mutated" "$out"
mkdir "$mutated/source" "$mutated/jvm"
cp -a "$verified/classes" "$mutated/"
cp "$verified/libpreferans_jni.so" "$mutated/"
python3 - "$mutated" "$out" <<'PY'
from pathlib import Path
import difflib
import hashlib
import json
import sys
scratch, out=map(Path,sys.argv[1:])
root=Path("app/src/main/java/org/preferanslab")
mutations=[
    ("SIV-R01","DealTriage.java",
     "double gap=signedMeanGap(view,view.voting,sign);",
     "double gap=signedMeanGap(view,view.selected,sign);"),
    ("SIV-R02","AutomaticExperimentsActivity.java",
     "deal(run,f.deal,f.step,f.reason,f.subjectSeat);",
     "deal(run,f.deal,Math.max(0,f.step),f.reason,f.subjectSeat);"),
]
summary=[]
for identifier,name,before,after in mutations:
    original=(root/name).read_text()
    if original.count(before)!=1: raise SystemExit(f"Variant target changed: {name}")
    changed=original.replace(before,after)
    (scratch/"source"/name).write_text(changed)
    (out/(identifier+".diff")).write_text("".join(difflib.unified_diff(
        original.splitlines(keepends=True),changed.splitlines(keepends=True),
        fromfile=name+"/candidate",tofile=name+"/temporary-var")))
    summary.append({"identifier":identifier,"path":str(root/name),
                    "original_sha256":hashlib.sha256(original.encode()).hexdigest(),
                    "variant_sha256":hashlib.sha256(changed.encode()).hexdigest()})
(out/"variants.json").write_text(json.dumps(summary,indent=2)+"\n")
PY
printf -v jars '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
java com.sun.tools.javac.Main -encoding UTF-8 -cp "${jars%:}:$mutated/classes" -d "$mutated/classes" "$mutated/source/"*.java
export HOST_VERIFICATION_WORK_DIR="$mutated"
export JAVA_TOOL_OPTIONS="$JAVA_TOOL_OPTIONS -Djava.io.tmpdir=$mutated/jvm"
code=0
bash tests/host-verification/run-host.sh org.preferanslab.StageFourExperimentVerification org.preferanslab.StageFourTriageVerification \
  > "$out/variant.stdout" 2> "$out/variant.stderr" || code=$?
printf '%s\n' "$code" > "$out/variant.exit"
test "$code" -eq 1
python3 - "$out" <<'PY'
from pathlib import Path
import json
import re
import sys
root=Path(sys.argv[1])
stdout=(root/"variant.stdout").read_text()
expected={
    "dealFindingsPreserveSubjectAndOpeningSeatWhileDecisionReplayKeepsActor":"Asynchronous host action did not finish",
    "disagreementUsesSharedEstimatesAcrossPoliciesAndRetainsDeterministicTies":"expected:<0.2> but was:<0.0>",
}
observed=re.findall(r"^\d+\) (\w+)\(org\.preferanslab\.StageFour\w+Verification\)\n([^\n]+)",stdout,re.M)
if len(observed)!=2 or not all(message in actual for name,actual in observed for message in [expected.get(name,"<unexpected>")]):
    raise SystemExit("Incorrect regression detector outcome")
if "Tests run: 12,  Failures: 2" not in stdout: raise SystemExit("Variant suite incomplete")
print(json.dumps({"executed":12,"expected_defect_failures":2,"other_tests_passed":10,
                  "expected_failures":dict(observed),"variant_exit":1},indent=2))
PY
