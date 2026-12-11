#!/usr/bin/env bash
set -euo pipefail
apk="$1"
report="$2"
expected=AC5CF8ECDF5E6078E1C3628739F2268A59D447298235E9C410200FA32BC0DBE0
signer=$(find "$ANDROID_HOME/build-tools" -name apksigner -type f | sort -V | tail -1)
if [[ ! -x "$signer" ]]; then echo "::error::apksigner not found"; exit 1; fi
if ! "$signer" verify --print-certs "$apk" > "$report" 2>&1; then
  cat "$report"; echo "::error::APK signature verification failed"; exit 1
fi
# Accept known apksigner output formats; reject missing or unexpected digests.
mapfile -t digests < <(sed -nE 's/^(Signer #[0-9]+|V[0-9]+ Signer):? certificate SHA-256 digest: ([[:xdigit:]:]+)$/\2/p' "$report" | tr -d ':' | tr '[:lower:]' '[:upper:]' | sort -u)
if [[ "${#digests[@]}" != 1 || "${digests[0]:-}" != "$expected" ]]; then
  cat "$report"; echo "::error::APK certificate missing, ambiguous or unexpected"; exit 1
fi
echo "APK signature and expected certificate verified: $expected"
