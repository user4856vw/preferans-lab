"""Collect completed local executions for the corrective evidence commit."""
from pathlib import Path
import hashlib
import json
import shutil
import sys

base, stage = map(Path, sys.argv[1:])
raw = stage / "raw"
process_names = {
    "target-initial": "proc-target",
    "target-second": "proc-target-second",
    "target-corrected": "proc-target-third",
    "original-on-corrected": "proc-original-on-corrected",
    "retirement-first": "proc-retirement-crash",
    "retirement-corrected": "proc-retirement-crash-retry",
    "final-local": "proc-final",
    "final-research": "proc-research",
    "final-supplemental": "final-supplemental-process",
    "final-retained": "proc-retained",
    "final-phase": "proc-phase",
}
for label, folder in process_names.items():
    source = base / folder
    status = json.loads((source / "status.json").read_bytes())
    if status["exit_status"] is None:
        raise SystemExit(f"Execution still in progress: {folder}")
    target = raw / "process" / label
    target.mkdir(parents=True, exist_ok=True)
    for name in ("plan.json", "status.json", "stdout.log", "stderr.log", "supervisor.log"):
        shutil.copyfile(source / name, target / name)

extensions = {".md", ".json", ".jsonl", ".txt", ".tsv", ".csv", ".log", ".xml", ".stdout", ".stderr",
              ".exit", ".png", ".sha256", ".new", ".diff", ".command", ".patch"}
excluded = {"build-java", "build", "candidate-native", "baseline-build", "fixture-classes", "java-tmp",
            "probe-classes", "classes", "user", "inputs"}
roots = {
    "final-local": "local",
    "final-research": "research",
    "final-supplemental": "supplemental",
    "final-retained": "retained",
    "final-phase": "phase",
    "final-retirement-crash": "retirement-first",
    "final-retirement-crash-retry": "retirement-crash",
    "original-on-corrected": "original-on-corrected",
    "target-results": "target-initial",
    "target-second": "target-second",
    "target-third": "target-corrected",
}
for folder, label in roots.items():
    source = base / folder
    if not source.is_dir():
        raise SystemExit(f"Missing evidence directory: {source}")
    generated = []
    for path in sorted(source.rglob("*")):
        if not path.is_file() or path.is_symlink():
            continue
        rel = path.relative_to(source)
        if folder == "final-research" and len(rel.parts) > 1 and rel.parts[0] != "logs":
            continue
        if any(part in excluded or part.startswith("jvm-") for part in rel.parts):
            continue
        omit_binary = label == "local" and path.suffix in {".gz", ".tar"}
        omit_duplicate_patch = label == "local" and path.name == "implementation.patch"
        omit_fixture_state = label.startswith("retirement-") and "fixture" in rel.parts
        if omit_binary or omit_duplicate_patch or omit_fixture_state:
            with path.open("rb") as stream:
                generated.append({"path": str(rel), "bytes": path.stat().st_size,
                                  "sha256": hashlib.file_digest(stream, "sha256").hexdigest()})
            continue
        if path.suffix not in extensions and path.name not in {"ready", "run-id", "checkpoint.lock"}:
            continue
        target = raw / label / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)
    if generated:
        (raw / label / "generated-artifacts.json").write_text(json.dumps(generated, indent=2) + "\n")

shutil.copyfile(base / "final-clean/tests/host-verification/dependencies.sha256", stage / "pinned-dependencies.sha256")
print(f"Collected {sum(p.is_file() for p in raw.rglob('*'))} raw evidence files")
