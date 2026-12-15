#!/usr/bin/env bash
# Existing Robolectric/JNI, JVM and equivalent-card regressions.
set -euo pipefail
out="${1:?Provide an evidence directory outside the checkout}"
selection="${2:-}"
if [[ -n "$selection" && "$selection" != --portable-storage-only && "$selection" != --training-only && "$selection" != --training-corrections-only && "$selection" != --paired-only && "$selection" != --reverse-lanes ]]; then
    printf 'Unknown verification selection: %s\n' "$selection" >&2
    exit 2
fi
deps="${HOST_VERIFICATION_DEPS_DIR:?Provide the verified host dependency cache}"
includes="${PREFERANS_JNI_HEADERS:-${JAVA_HOME:?Set JAVA_HOME or PREFERANS_JNI_HEADERS}/include}"
test -r "$includes/jni.h" && test -r "$includes/linux/jni_md.h"
mkdir -p "$out"
scratch=$(mktemp -d "$out/jni-work.XXXXXX")
trap 'rm -rf -- "$scratch"' EXIT
export HOST_VERIFICATION_WORK_DIR="$scratch"
export PYTHONDONTWRITEBYTECODE=1
cmake -S . -B "$scratch/native" -DCMAKE_BUILD_TYPE=Release
cmake --build "$scratch/native" --parallel 2 --target pref upstream
c++ -std=c++20 -O3 -fPIC -shared -pthread -DCONSOLE -DFINAL_RELEASE \
    -I src -I vendor/solver -I "$includes" -I "$includes/linux" \
    src/android.cpp src/training_position_android.cpp src/table_android.cpp src/competitive_android.cpp src/pickup_advice_android.cpp src/device_android.cpp \
    "$scratch/native/libpref.a" "$scratch/native/libupstream.a" -o "$scratch/libpreferans_jni.so"
bash tests/host-verification/compile-java.sh
if [[ "$selection" == --portable-storage-only ]]; then
    bash tests/host-verification/run-host.sh org.preferanslab.StageOnePortableStorageVerification | tee "$out/portable-storage.log"
    exit
fi
if [[ "$selection" == --training-only ]]; then
    bash tests/host-verification/run-host.sh org.preferanslab.StageTwoVerification | tee "$out/training.log"
    exit
fi
if [[ "$selection" == --training-corrections-only ]]; then
    bash tests/host-verification/run-host.sh org.preferanslab.StageTwoCorrectionsVerification | tee "$out/training-corrections.log"
    exit
fi
if [[ "$selection" == --paired-only ]]; then
    ATOMIC_EVIDENCE_DIR="$out" bash tests/host-verification/run-host.sh org.preferanslab.PairedExperimentVerification org.preferanslab.StageThreeQualificationVerification | tee "$out/paired-experiments.log"
    python3 tests/paired_oracle.py "$out/paired-oracle-input.json" | tee "$out/paired-oracle.log"
    exit
fi
printf -v discovery_classpath '%s:' "$scratch/classes" "$deps"/downloads/*.jar
java com.sun.tools.javac.Main -cp "${discovery_classpath%:}" -d "$scratch/classes" tests/host-verification/MigrationDiscovery.java
java -cp "${discovery_classpath%:}" org.preferanslab.MigrationDiscovery \
    TableSmokeTest DeviceResourceTest EngineDiagnosticsTest MascotTest MigrationSessionTest StageOneSettingsTest \
    StageOneSafControlledTest StageOneSafPlatformTest StageTwoTrainingTest StageFourDeviceTest > "$out/discovery.txt"
java -Djava.library.path="$scratch" -cp "${discovery_classpath%:}" \
    org.preferanslab.MigrationDiscovery --fixture-seeds > "$out/fixture-seed-search.log"
grep '/app/src/androidTest/' "$scratch/java-sources" > "$out/compiled-instrumentation.txt" ||
    grep '^app/src/androidTest/' "$scratch/java-sources" > "$out/compiled-instrumentation.txt"
lanes=()
if [[ "$selection" == --reverse-lanes ]]; then lanes+=("$selection"); fi
ATOMIC_EVIDENCE_DIR="$out" bash tests/host-verification/run-host.sh "${lanes[@]}" | tee "$out/robolectric.log"
python3 tests/paired_oracle.py "$out/paired-oracle-input.json" | tee "$out/paired-oracle.log"
java -cp "$scratch/classes:$deps/downloads/junit-4.13.2.jar:$deps/downloads/hamcrest-core-1.3.jar" \
    org.preferanslab.HostTestRunner org.preferanslab.AnalysisBudgetTest org.preferanslab.CardOrderTest \
    org.preferanslab.WorkerLimitsTest | tee "$out/jvm.log"
java -cp "$scratch/classes" org.preferanslab.EquivalentCardsTest | tee "$out/equivalent-cards.log"
python3 -m unittest discover -s tests -p test_release_guard.py -v 2>&1 | tee "$out/legacy-guard.log"
python3 - "$out" <<'PY'
import json
from pathlib import Path
import re
import sys
out = Path(sys.argv[1])
groups = {
  "jvm": sorted(Path("app/src/test/java").rglob("*Test.java")),
}
robo = (out / "robolectric.log").read_text()
cases = [name.removeprefix("org.preferanslab.") for name in re.findall(
    r"^HOST_TEST ([\w.]+#\w+)$", robo, re.M)]
counts = [int(value) for value in re.findall(r"^OK \((\d+) tests?\)$", robo, re.M)]
def verified_ids(log):
    def ids(label):
        return [name.removeprefix("org.preferanslab.") for name in re.findall(
            rf"^HOST_{label} ([\w.]+#\w+)$", log, re.M)]
    discovered, started, passed=map(ids,("DISCOVERED","TEST","PASSED"))
    assert discovered and len(discovered)==len(started)==len(passed)==len(set(discovered))
    assert set(discovered)==set(started)==set(passed)
    assert not re.search(r"^HOST_(ABORTED|FAILED|SKIPPED|INVALID)", log, re.M)
    return started
assert len(counts) == 2 and len(cases) == len(set(cases)) == sum(counts) and cases
assert verified_ids(robo)==cases
tests={"robolectric": cases}
for label, files in groups.items():
    tests[label] = [f"{file.stem}#{name}" for file in files for name in
                    re.findall(r"@Test\s+public\s+void\s+(\w+)", file.read_text())]
    match = re.search(r"OK \((\d+) tests?\)", (out / f"{label}.log").read_text())
    assert match and len(tests[label]) == int(match[1]) and len(tests[label]) > 0
    assert set(verified_ids((out / f"{label}.log").read_text()))==set(tests[label])
legacy = (out / "legacy-guard.log").read_text()
tests["legacy-guard"] = re.findall(r"^(test_\w+)\s+\([^)]+\) \.\.\. ok$", legacy, re.M)
assert len(tests["legacy-guard"]) == 7
tests["standalone"] = ["EquivalentCardsTest"]
(out / "test-inventory.json").write_text(json.dumps(tests, sort_keys=True, indent=2) + "\n")
PY
