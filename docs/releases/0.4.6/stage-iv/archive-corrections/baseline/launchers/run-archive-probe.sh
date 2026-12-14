#!/usr/bin/env bash
set -euo pipefail
base=${1:?Pass verification workspace}
classes=${2:?Pass candidate Java and JNI build directory}
out=${3:?Pass fresh result directory}
deps=${HOST_VERIFICATION_DEPS_DIR:?Pass verified host cache}
mkdir "$out"
mkdir "$out/probe-classes" "$out/java-tmp"
export JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-} -Djava.io.tmpdir=$out/java-tmp"
probe="$base/probe-source/OtkStageFourArchiveProbe.java"
test "$(git hash-object "$probe")" = a10b38a5f254f87fa4d5800f8ed8ee9127819b63
printf -v jars '%s:' "$deps"/host-deps/*.jar "$deps"/downloads/*.jar
compile=(java com.sun.tools.javac.Main -encoding UTF-8 -cp "${jars%:}:$classes/classes" -d "$out/probe-classes" "$probe")
run=(java --add-opens=java.base/java.io=ALL-UNNAMED -Djava.library.path="$classes"
    -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps/host-sdk"
    -cp "$out/probe-classes:$classes/classes:${jars%:}" org.preferanslab.HostTestRunner org.preferanslab.OtkStageFourArchiveProbe)
rc=0
printf '%q ' "${compile[@]}" > "$out/compile.command"
printf '\n' >> "$out/compile.command"
"${compile[@]}" > "$out/compile.stdout" 2> "$out/compile.stderr" || rc=$?
printf '%s\n' "$rc" > "$out/compile.exit"
if test "$rc" -ne 0; then exit "$rc"; fi
printf '%q ' "${run[@]}" > "$out/probe.command"
printf '\n' >> "$out/probe.command"
"${run[@]}" > "$out/probe.stdout" 2> "$out/probe.stderr" || rc=$?
printf '%s\n' "$rc" > "$out/probe.exit"
cat "$out/probe.stdout"
exit "$rc"
