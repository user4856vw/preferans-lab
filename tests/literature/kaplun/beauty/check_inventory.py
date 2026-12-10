#!/usr/bin/env python3
"""Fail closed on inventory drift, malformed decks and unsupported acceptance."""
import json
from pathlib import Path
p = Path(__file__).resolve().parent
m = json.loads((p / "validation_manifest.json").read_text())
l = json.loads((p / "gate_ledger.json").read_text())
expected = [f"AK-BEAUTY-{i:03d}" for i in range(1,19)]
def require(ok, message):
    if not ok:
        raise SystemExit(message)
require(l["expected_ids"] == expected, "Expected inventory drift")
require([c["id"] for c in m["cases"]] == expected, "Manifest inventory mismatch")
require([c["id"] for c in l["cases"]] == expected, "Ledger inventory mismatch")
deck = {s+r for s in "CDSH" for r in "789TJQKA"}
count = 0
for c, g in zip(m["cases"], l["cases"]):
    for v in c.get("variants", [c]):
        if "hands" not in v:
            require(g["transcription"]["status"] == "blocked", c["id"] + ": missing fixture not blocked")
            continue
        hands = v["hands"]
        dead = v.get("dead", c.get("dead", []))
        require(len(hands)==3 and all(len(h)==10 for h in hands) and len(dead)==2, c["id"]+": hand sizes")
        cards = sum(hands, []) + dead
        require(len(cards)==32 and set(cards)==deck, c["id"]+": invalid deck")
        count += 1
    if c["publication_status"] == "accepted" or g["acceptance"]["status"] == "pass":
        require(all(g[k]["status"]=="pass" and g[k].get("evidence") for k in ("intake","inventory","transcription","replay","mathematics","editorial","acceptance")), c["id"]+": unsupported acceptance")
        require(g["intake"].get("sha256") and g["intake"].get("private_locator") and g["acceptance"].get("commit") and g["acceptance"].get("test_command"), c["id"]+": missing provenance")
    if c.get("source_workflow"):
        require((p.parents[3] / c["source_workflow"]).is_file(), c["id"]+": missing workflow")
print(f"Inventory: {len(expected)} IDs; {count} complete deck variants; acceptance remains separately gated")
