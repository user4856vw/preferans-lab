#!/usr/bin/env bash
# Compare against the exact earlier in-repository Java research prototype.
# Supply its PoolLedger.java from commit 48dccbc803f571167e4e16dbfa393fb49c500cc4.
set -euo pipefail
reference=$(realpath "${1:?Supply the pinned research PoolLedger.java}")
expected=f90e6dbf129fe1dc9a9a4fbadfcb3ff3fce8486fb47a68bf80f28a9f509cf9b8
actual=$(sha256sum "$reference" | cut -d' ' -f1)
[[ "$actual" == "$expected" ]] || { echo "Wrong reference source hash: $actual"; exit 1; }
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
cd "$(dirname "$0")/../.."
cp "$reference" "$scratch/PoolLedger.java"
"${JAVA:-java}" com.sun.tools.javac.Main -encoding UTF-8 -d "$scratch" "$scratch/PoolLedger.java" tests/pulya-reference/Parity.java
"${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra -Werror -DCONSOLE -DFINAL_RELEASE -Isrc -Ivendor/solver tests/pulya-reference/parity.cpp -o "$scratch/parity"
"${JAVA:-java}" -cp "$scratch" org.preferanslab.Parity > "$scratch/java.trace"
"$scratch/parity" > "$scratch/cpp.trace"
cmp "$scratch/java.trace" "$scratch/cpp.trace"
[[ "$(wc -l < "$scratch/cpp.trace")" -eq 21697 ]]
sha256sum "$scratch/java.trace" "$scratch/cpp.trace"
echo 'Java/native parity: 21,697 applied awards across 1,500 complete sessions; byte-identical.'
