#!/usr/bin/env bash
set -euo pipefail
harness_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
scratch=$(realpath -m -- "${HOST_VERIFICATION_WORK_DIR:?Set HOST_VERIFICATION_WORK_DIR to the Java and JNI build directory}")
deps=$(realpath -m -- "${HOST_VERIFICATION_DEPS_DIR:-$scratch}")
java_cmd=${HOST_VERIFICATION_JAVA:-java}
cd -- "$harness_dir/../.."

printf -v classpath '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/android.jar "$deps"/downloads/junit-4.13.2.jar "$deps"/downloads/hamcrest-core-1.3.jar
"$java_cmd" com.sun.tools.javac.Main -encoding UTF-8 -cp "${classpath%:}:$scratch/classes" -d "$scratch/classes" \
    "$harness_dir/HostTestRunner.java" "$harness_dir/LocalTableVerification.java" "$harness_dir/ArchiveBoundaryVerification.java" \
    "$harness_dir/AutoAcknowledgementVerification.java" "$harness_dir/StageOneVerification.java" "$harness_dir/StageOneSettingsRendering.java" \
    "$harness_dir/StageOnePortableStorageVerification.java" "$harness_dir/StageTwoVerification.java" "$harness_dir/StageTwoCorrectionsVerification.java" \
    "$harness_dir/PairedExperimentVerification.java" "$harness_dir/StageThreeQualificationVerification.java" \
    "$harness_dir/StageFourExperimentVerification.java" "$harness_dir/StageFourTriageVerification.java" \
    "$harness_dir/StageFourArchiveIntegrityVerification.java" \
    "$harness_dir/OtkStageFourArchiveProbe.java" "$harness_dir/StageTenCompatibilityVerification.java" \
    "$harness_dir/StageTenDataVerification.java" "$harness_dir/StageTenLayoutVerification.java" \
    "$harness_dir/StageTenRetirementVerification.java"
run_host() {
    # Robolectric's ParcelFileDescriptor interceptor uses the host JDK's descriptor fields.
    "$java_cmd" --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$scratch" \
        -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps/host-sdk" \
        -cp "$scratch/classes:$deps/host-deps/*:$deps/downloads/android.jar:$deps/downloads/junit-4.13.2.jar:$deps/downloads/hamcrest-core-1.3.jar:$deps/downloads/core-1.13.1.jar:$deps/downloads/kotlin-stdlib.jar" \
        org.preferanslab.HostTestRunner "$@"
}
run_existing() {
    run_host org.preferanslab.LocalTableVerification org.preferanslab.ArchiveBoundaryVerification \
        org.preferanslab.AutoAcknowledgementVerification org.preferanslab.StageOneVerification \
        org.preferanslab.StageOneSettingsRendering org.preferanslab.StageOnePortableStorageVerification \
        org.preferanslab.StageTwoVerification org.preferanslab.StageTwoCorrectionsVerification
}
run_research() {
    # These tests use native graphics and application JNI in the same sandbox.
    # The host JDK cannot attach the same shared object to two classloaders.
    run_host org.preferanslab.PairedExperimentVerification org.preferanslab.StageThreeQualificationVerification \
        org.preferanslab.StageFourExperimentVerification org.preferanslab.StageFourTriageVerification \
        org.preferanslab.StageFourArchiveIntegrityVerification org.preferanslab.OtkStageFourArchiveProbe org.preferanslab.StageTenCompatibilityVerification \
        org.preferanslab.StageTenDataVerification org.preferanslab.StageTenLayoutVerification org.preferanslab.StageTenRetirementVerification
}
if [[ "$#" == 1 && "$1" == --reverse-lanes ]]; then
    run_research
    run_existing
elif (($# > 0)); then
    run_host "$@"
else
    run_existing
    run_research
fi
