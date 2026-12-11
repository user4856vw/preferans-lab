#!/usr/bin/env bash
set -euo pipefail
harness_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
scratch=$(realpath -m -- "${HOST_VERIFICATION_WORK_DIR:?Set HOST_VERIFICATION_WORK_DIR to a writable build directory}")
deps=$(realpath -m -- "${HOST_VERIFICATION_DEPS_DIR:-$scratch}")
maven_cmd=${HOST_VERIFICATION_MAVEN:-mvn}

mkdir -p "$deps"/{downloads,host-deps,host-sdk}
while IFS=$'\t' read -r artifact url; do
    [[ -f "$deps/$artifact" ]] && continue
    curl --fail --location --silent --show-error --retry 2 --output "$deps/$artifact.part" "$url"
    mv -- "$deps/$artifact.part" "$deps/$artifact"
done < "$harness_dir/dependency-downloads.tsv"

maven_args=(-B -q "-Dmaven.repo.local=$deps/m2" -f "$harness_dir/host-pom.xml")
if [[ -n "${HOST_VERIFICATION_MAVEN_SETTINGS:-}" ]]; then
    maven_args+=(-s "$HOST_VERIFICATION_MAVEN_SETTINGS")
fi
"$maven_cmd" "${maven_args[@]}" org.apache.maven.plugins:maven-dependency-plugin:3.8.1:copy-dependencies "-DoutputDirectory=$deps/host-deps"

for aar in "$deps"/{downloads,host-deps}/*.aar; do
    unzip -p "$aar" classes.jar > "${aar%.aar}.jar"
done
(
    cd -- "$deps"
    sha256sum --check "$harness_dir/dependencies.sha256"
)
