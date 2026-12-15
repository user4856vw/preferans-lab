"""Copy recorded local results and identify generated artifacts kept outside Git."""
import hashlib
import json
from pathlib import Path
import shutil
import sys

base, stage = map(Path, sys.argv[1:])
raw = stage / "raw"
process_names = {
    "local": "qualified-proc-local", "research": "qualified-proc-research", "parity": "qualified-proc-parity",
    "units": "qualified-proc-units", "atomic-denied": "qualified-proc-atomic-denied",
    "device-denied": "qualified-proc-device-denied", "initial-local": "proc-final",
    "initial-research": "proc-research", "initial-parity": "proc-parity",
    "initial-units": "proc-qualification", "initial-atomic-denied": "proc-release-gate",
    "initial-device-denied": "proc-no-device-auth",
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
for label, source in (
    ("local", base / "qualified-local"), ("research", base / "qualified-research"),
    ("parity", base / "qualified-parity"), ("intake", base / "qualification"),
):
    generated = []
    for path in sorted(source.rglob("*")):
        if not path.is_file() or path.is_symlink():
            continue
        rel = path.relative_to(source)
        if label == "research" and len(rel.parts) > 1 and rel.parts[0] != "logs":
            continue
        if any(part in excluded or part.startswith("jvm-") for part in rel.parts):
            continue
        if label == "local" and (path.suffix in {".gz", ".tar"} or path.name == "implementation.patch"):
            with path.open("rb") as stream:
                generated.append({"path": str(rel), "bytes": path.stat().st_size,
                                  "sha256": hashlib.file_digest(stream, "sha256").hexdigest()})
            continue
        if path.suffix not in extensions and path.name not in {"ready", "run-id", "checkpoint.lock", "discovery-without-device-runner.status"}:
            continue
        target = raw / label / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)
    if generated:
        (raw / label / "generated-artifacts.json").write_text(json.dumps(generated, indent=2) + "\n")

initial = raw / "initial"
initial.mkdir(exist_ok=True)
for path in (base / "final-local").glob("*.log"):
    shutil.copyfile(path, initial / path.name)
initial_host = base / "final-local" / "migration-local"
for name in ("robolectric.log", "discovery.txt", "test-inventory.json", "stdout.log", "stderr.log", "execution.json", "process.json"):
    if (initial_host / name).is_file():
        source_name = "local-discovery-error.log" if name == "stderr.log" else name
        shutil.copyfile(initial_host / name, initial / source_name)
print(f"Collected {sum(p.is_file() for p in raw.rglob('*'))} raw files")
