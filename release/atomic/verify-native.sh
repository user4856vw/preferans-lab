#!/usr/bin/env bash
set -euo pipefail
out="${ATOMIC_EVIDENCE_DIR:?Use release_guard.py record native or provide an external evidence directory}"
build=$(mktemp -d "$out/native.XXXXXX")
trap 'rm -rf -- "$build"' EXIT
cmake --version
c++ --version
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel 2
ctest --test-dir "$build" --output-on-failure --output-junit "$out/ctest.xml" -j 2
ctest --test-dir "$build" --show-only=json-v1 > "$out/ctest-inventory.json"
python3 - "$out" <<'PY'
import json
import os
import sys
from pathlib import Path
from xml.etree import ElementTree
out=Path(sys.argv[1])
tests=[t.attrib['name'] for t in ElementTree.parse(out/'ctest.xml').iter('testcase')]
planned=[t['name'] for t in json.loads((out/'ctest-inventory.json').read_text())['tests']]
assert len(planned)==len(set(planned)) and len(tests)==len(planned) and set(tests)==set(planned) and len(tests)>=50
result={'version':1,'tests':{'native-regressions':{'status':'pass','details':sorted(tests)}}}
Path(os.environ['ATOMIC_REPORT_PATH']).write_text(json.dumps(result)+'\n')
PY
