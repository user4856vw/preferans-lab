#!/usr/bin/env python3
"""Read committed fixture bytes independently of the application's statistics view."""
import hashlib
import json
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

root = Path(sys.argv[1])


def sha(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def read(path):
    root = ET.parse(path).getroot()
    assert root.tag == "map"
    assert all(node.tag == "string" for node in root)
    values = {node.attrib["name"]: node.text for node in root}
    assert len(values) == len(root)
    return values


def state(values):
    return json.loads(values["state"]) if "state" in values else None


results = []
for action in ("close", "reset"):
    fixture = root / action / "fixture"
    old = read(fixture / "before" / "competitive_session.xml")
    new = read(fixture / "after" / "competitive_session.xml")
    old_index = read(fixture / "before" / "competitive_rounds_v1.xml")
    new_index = read(fixture / "after" / "competitive_rounds_v1.xml")
    old_snapshot = state(old)
    new_snapshot = state(new)
    legacy = [row for row in old_snapshot["rounds"] if "id" not in row]
    known = [row for row in old_snapshot["rounds"] if "id" in row]
    assert len(legacy) == len(known) == 1
    assert set(legacy[0]) == {"number", "contract", "settlement"}
    assert old_index == new_index and len(new_index) == 1
    assert json.loads(new_index[f"0:{known[0]['id']}"]) == known[0]
    assert not any(key.startswith("retired-ledger/") for key in old)
    receipt_key, receipt_raw = next((k, v) for k, v in new.items() if k.startswith("retired-ledger/"))
    assert sum(k.startswith("retired-ledger/") for k in new) == 1
    receipt = json.loads(receipt_raw)
    assert receipt["schema"] == "org.preferanslab.retired-legacy-ledger/1"
    assert receipt["profile"] == 0 and receipt["operation"] == action
    assert receipt_key == "retired-ledger/" + receipt["id"]
    assert receipt["sourceSnapshotVersion"] == old_snapshot["version"]
    assert receipt["sourceSnapshotSha256"] == sha(old["state"])
    assert receipt["rows"] == legacy
    payload, suffix = receipt_raw.rsplit(',"sha256":', 1)
    assert suffix == json.dumps(receipt["sha256"])+"}"
    assert receipt["sha256"] == sha(payload+"}")
    if action == "close":
        assert new["session-lifecycle.v1"] == "closed" and new_snapshot is None
    else:
        assert new["session-lifecycle.v1"] == "active" and new_snapshot["rounds"] == []
        assert new_snapshot["number"] == 1 and not new_snapshot["recorded"]
    results.append({
        "action": action,
        "before": {"activeUnclassified": len(legacy), "retiredUnclassified": 0, "identified": len(old_index)},
        "after": {"activeUnclassified": 0, "retiredUnclassified": len(receipt["rows"]), "identified": len(new_index)},
        "literalLegacyRowsPreserved": True,
        "sourceSnapshotBound": True,
        "receiptSha256": sha(receipt_raw),
        "snapshotState": new["session-lifecycle.v1"],
    })
print(json.dumps(results, indent=2))
