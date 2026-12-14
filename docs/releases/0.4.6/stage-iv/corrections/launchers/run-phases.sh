#!/usr/bin/env bash
set -euo pipefail
base="${1:?Provide external verification root}"
out="$base/final-phase"
q=docs/releases/0.4.6/stage-iii/qualification
built="$base/final-supplemental"
c++ -std=c++20 -O2 -pthread -I src "$q/check-role-sign.cpp" \
  "$built/build/libpref.a" "$built/build/libupstream.a" -o "$out/check-role-sign"
c++ -std=c++20 -O2 -pthread -I src "$q/check-component-stops.cpp" \
  "$built/build/libpref.a" "$built/build/libupstream.a" -o "$out/check-component-stops"
"$out/check-component-stops" > "$out/component-stops.jsonl"
python3 "$q/check-discriminating-roles.py" "$PWD" "$built/probe" "$out/discriminating.json" "$out/check-role-sign"
