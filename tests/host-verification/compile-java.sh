#!/usr/bin/env bash
set -euo pipefail
harness_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
scratch=$(realpath -m -- "${HOST_VERIFICATION_WORK_DIR:?Set HOST_VERIFICATION_WORK_DIR to a writable build directory}")
deps=$(realpath -m -- "${HOST_VERIFICATION_DEPS_DIR:-$scratch}")
java_cmd=${HOST_VERIFICATION_JAVA:-java}
cd -- "$harness_dir/../.."
mkdir -p "$scratch"/generated/org/preferanslab "$scratch"/classes "$scratch"/logs
python3 - "$scratch" <<'PY'
from hashlib import sha256
from pathlib import Path
import platform
import re
import sys
import xml.etree.ElementTree as ET
out = Path(sys.argv[1]) / 'generated/org/preferanslab'
src = Path('app/src/main/res')
ids = [item.attrib['name'] for item in ET.parse(src / 'values/ids.xml').getroot()]
fields = ''.join(f'public static final int {name} = {1000+i};\n' for i, name in enumerate(ids))
(out / 'R.java').write_text('package org.preferanslab;\npublic final class R {\npublic static final class id {\n' + fields + '}\npublic static final class mipmap { public static final int ic_launcher = 2000; }\n}\n')
version = re.search("versionName '([^']+)'", Path('app/build.gradle').read_text()).group(1)
java_sources = Path('app/src/main/java/org/preferanslab')
inputs = [Path('CMakeLists.txt')]
inputs += sorted(p for directory in (Path('src'), Path('vendor/solver'))
                 for p in directory.rglob('*') if p.suffix in ('.cpp', '.h', '.hpp', '.inc'))
inputs += [java_sources / (name + '.java') for name in (
    'AutomaticExperiment', 'AutomaticExperimentArchive', 'ExperimentEngineIdentity',
    'PairedExperiment', 'PairedExperimentArchive',
)]
engine = sha256()
for path in sorted(inputs):
    engine.update(path.as_posix().encode() + b'\0' + sha256(path.read_bytes()).digest())
(out / 'BuildConfig.java').write_text(f'package org.preferanslab;\npublic final class BuildConfig {{ '
    f'public static final String VERSION_NAME = "{version}", SOURCE_REVISION = "local-unidentified", '
    f'EXPERIMENT_ENGINE_SOURCES = "{engine.hexdigest()}", '
    f'EXPERIMENT_ENGINE_PLATFORM = "host-verification-{platform.system()}-cxx20-O3"; }}\n')
PY
find app/src/main/java app/src/test/java app/src/androidTest/java tests/java "$scratch"/generated -name '*.java' -print0 > "$scratch/java-sources.nul"
mapfile -d '' -t source_files < "$scratch/java-sources.nul"
printf '%s\n' "${source_files[@]}" > "$scratch/java-sources"
printf -v classpath '%s:' "$deps"/downloads/*.jar
"$java_cmd" com.sun.tools.javac.Main -source 8 -target 8 -Xlint:-options -encoding UTF-8 -cp "${classpath%:}" -d "$scratch/classes" "${source_files[@]}"
