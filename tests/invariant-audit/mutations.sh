#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
java=${JAVA:-java}
python3 - "$work" <<'PY'
from pathlib import Path
import sys
out=Path(sys.argv[1])
root=Path("app/src/main/java/org/preferanslab")
mutations=[
    ("reject-signed-awards","RawSettlement","v>=0||(i==1&&profile==LENINGRAD&&v>=-MAX_CREDIT)","v>=0"),
    ("ignore-credit-basis","RawSettlement","if(priorMountain!=null)","if(false)"),
    ("accept-negative-balance","RawSettlement","total>=0&&total<=Integer.MAX_VALUE","total<=Integer.MAX_VALUE"),
    ("ignore-selector-capacity","TrainingEditorDraft","count<limit[field]&&",""),
    ("ignore-draft-capacity","TrainingEditorDraft","Long.bitCount(mask)>limit[i]","false"),
    ("allow-discard-in-auction","TrainingEditorDraft","limit[DISCARD]=auction||mode==-1?0:2","limit[DISCARD]=2"),
    ("ignore-history-owner","TrainingEditorDraft","if(i!=PLAYED)blocked[i]|=history;",""),
]
for name,source,needle,replacement in mutations:
    d=out/name;d.mkdir()
    for basename in ("RawSettlement","TrainingCardEditor","TrainingEditorDraft"):
        data=(root/(basename+".java")).read_text()
        if basename==source:
            assert needle in data,name
            data=data.replace(needle,replacement)
        (d/(basename+".java")).write_text(data)
PY
for d in "$work"/*; do
    name=$(basename "$d")
    mkdir "$d/classes"
    "$java" com.sun.tools.javac.Main -source 8 -target 8 -Xlint:-options -encoding UTF-8 -d "$d/classes" "$d"/*.java \
        tests/java/org/preferanslab/{RawSettlementChecks,TrainingEditorDraftChecks}.java
    case "$name" in reject-signed-awards|ignore-credit-basis|accept-negative-balance) test=RawSettlementChecks;; *)test=TrainingEditorDraftChecks;; esac
    # A mutation must fail the checks, not just fail because the optional
    # actual JNI history fixture is absent. All score mutants are caught
    # by the independent credit and balance assertions before reading it.
    if "$java" -cp "$d/classes" "org.preferanslab.$test" "$d/not-a-fixture" > "$d/log" 2>&1; then
        echo "SURVIVED $name" >&2;exit 1
    fi
    if grep -q 'NoSuchFileException\|ClassNotFoundException\|NoClassDefFoundError' "$d/log";then
        cat "$d/log" >&2;echo "INVALID mutation execution $name" >&2;exit 1
    fi
    grep -Eq 'AssertionError|IllegalArgumentException' "$d/log" || { cat "$d/log";exit 1; }
    echo "KILLED $name: $(grep -m1 -E 'AssertionError|IllegalArgumentException' "$d/log")"
done
