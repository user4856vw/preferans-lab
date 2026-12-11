#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
git rev-parse HEAD
javac -version
javac -d "$tmp" app/src/main/java/org/preferanslab/EquivalentCards.java tests/java/org/preferanslab/EquivalentCardsTest.java
java -cp "$tmp" org.preferanslab.EquivalentCardsTest
