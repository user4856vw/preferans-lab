#!/usr/bin/env bash
# Diagnostic audit, not a release qualification or a declaration that all
# observed behavior is correct. Known current gaps are printed, not hidden.
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cxx=${CXX:-g++}
java=${JAVA:-java}
flags=(-std=c++20 -O2 -DCONSOLE -DFINAL_RELEASE -Isrc -Ivendor/solver -pthread -fPIC)
for f in vendor/solver/{Preferans,BridgePreferansBase}.cpp src/{orders,engine,benchmark,experiment,training,training_position,endgame,packed_endgame,pickup_advice}.cpp; do
    "$cxx" "${flags[@]}" -c "$f" -o "$out/$(basename "$f" .cpp).o"
done
ar rcs "$out/libpref.a" "$out"/*.o
"$cxx" "${flags[@]}" -Wall -Wextra -Werror tests/invariant-audit/native.cpp "$out/libpref.a" -o "$out/native"
"$out/native" "$out/fixture.txt" "$out/sequence.txt"
"$java" com.sun.tools.javac.Main -encoding UTF-8 -d "$out" \
    app/src/main/java/org/preferanslab/{TrainingCardEditor,TrainingEditorDraft,RawSettlement}.java \
    tests/java/org/preferanslab/{TrainingCardEditorChecks,TrainingEditorDraftChecks,RawSettlementChecks}.java \
    tests/invariant-audit/EditorProbe.java tests/invariant-audit/NativeInterfaceProbe.java
"$java" -cp "$out" org.preferanslab.TrainingCardEditorChecks
"$java" -cp "$out" org.preferanslab.TrainingEditorDraftChecks
"$java" -cp "$out" org.preferanslab.EditorProbe

# The JNI call exercises the real competitive replay/settlement entry point.
# A matching JDK with headers is required: specify PREFERANS_JNI_HEADERS
# when the distribution provides jni.h separately from java.
headers=${PREFERANS_JNI_HEADERS:-${JAVA_HOME:-$(dirname "$(dirname "$(readlink -f "$(command -v "$java")")")")}/include}
if [[ ! -f "$headers/jni.h" ]]; then
    echo "JNI probe not executed: matching JNI headers absent ($headers)" >&2
    exit 2
fi
"$cxx" "${flags[@]}" -shared -I"$headers" -I"$headers/linux" src/competitive_android.cpp "$out/libpref.a" -o "$out/libaudit-jni.so"
"$java" -cp "$out" org.preferanslab.NativeInterfaceProbe "$out/libaudit-jni.so" "$out/fixture.txt" > "$out/terminal.json"
python3 - "$out/terminal.json" <<'PY'
import json,sys
with open(sys.argv[1]) as f: r=json.load(f)
assert r["done"] and r["raspas"] and r["tricks"]==[0,10,0]
assert r["settlement"]["mountain"]==[-6,60,-6],r
print("PASS actual JNI terminal replay:",json.dumps({"tricks":r["tricks"],"settlement":r["settlement"]},separators=(",",":")))
PY

# Pass the entire native-generated history through the actual JNI boundary,
# and validate the resulting raw awards using the production Java score model.
"$java" -cp "$out" org.preferanslab.NativeInterfaceProbe "$out/libaudit-jni.so" "$out/sequence.txt" > "$out/sequence.jsonl"
python3 - "$out/sequence.txt" "$out/sequence.jsonl" "$out/score.txt" <<'PYTEST'
import json,sys
fixtures=open(sys.argv[1]).read().splitlines()
rows=open(sys.argv[2]).read().splitlines()
assert len(fixtures)==len(rows)==15
with open(sys.argv[3],"w") as out:
    for fixture,line in zip(fixtures,rows):
        r=json.loads(line)
        assert r["done"] and r["raspas"] and r["bid"]==-1
        score=r["settlement"]
        values=[*map(int,fixture.split()[3:6]),*r["tricks"],*score["pool"],*score["mountain"],*(v for row in score["whists"] for v in row)]
        assert len(values)==21
        print(*values,file=out)
PYTEST
"$java" -cp "$out" org.preferanslab.RawSettlementChecks "$out/score.txt"
