import json
from pathlib import Path
import sys

repo, delivered, test_results, commit = sys.argv[1:]
sys.path.insert(0, repo)
from tools.release_engineering.artifact import apk_identity, expected_product, verify_identity, verify_tested_apk
from tools.release_engineering.evidence import Repository
from tools.release_engineering.migration_contract import verify_matrix

source = Repository(repo)
candidate = source.candidate(commit)
delivered = Path(delivered)
test_results = Path(test_results)
if (test_results / "test-evidence").is_dir():
    test_results = test_results / "test-evidence"
apk = delivered / "app-debug.apk"
metadata = verify_identity(apk_identity(apk), expected_product(source, candidate))
manifest = json.loads((delivered / "manifest.json").read_text())
assert manifest["candidate"] == candidate and manifest["artifact"] == metadata
assert (delivered / "SOURCE_REVISION").read_text().strip() == commit
matrix = json.loads((test_results / "migration/migration-matrix.json").read_text())
verify_matrix(matrix, candidate, metadata["sha256"])
extra = json.loads((test_results / "migration/upgrade-from-044.json").read_text())
assert extra["candidate"] == candidate and extra["apk"] == metadata and extra["same_installation"] is True
assert extra["archive"]["archiveOperations"] is True and extra["archive"]["competitiveSnapshotUnchanged"] is True
assert extra["settlement"]["exactly_once"] is True
ui = json.loads((test_results / "android-ui/status.json").read_text())
assert not ui["failed"] and ui["exit_status"] == 0 and len(ui["installed"]) == 5
assert sum(map(len, ui["passed"].values())) == 30
verify_tested_apk(metadata, ui["installed"])
print(json.dumps({"candidate": candidate, "apk": metadata, "android_ui_executions": 30,
                  "migration_scenarios": len(matrix["cases"]), "extra_previous_release_upgrade": True,
                  "independent_acceptance_receipt": False}, indent=2, sort_keys=True))
