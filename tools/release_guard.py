"""Release controller entry point and historical structural regression API."""
import json
import sys
from pathlib import Path

GATES = ("implementation", "readiness", "build", "artifact", "device")
def validate(graph):
    if set(graph) != set(GATES):
        raise ValueError("missing or unknown gate")
    for gate, deps in graph.items():
        if not isinstance(deps, list):
            raise ValueError("dependencies must be a list")
        for dep in deps:
            if dep not in GATES or GATES.index(dep) >= GATES.index(gate):
                raise ValueError("forward/circular dependency: "+gate+" -> "+dep)
        i = GATES.index(gate)
        if i and GATES[i-1] not in deps:
            raise ValueError("missing preceding gate: "+gate)

def check_progress(previous, current):
    """Compatibility for the 0.4.4 structural unit tests; never grants release progress."""
    if current.get("test_status") == "PASS" and not all(current.get(k) for k in ("command","execution_record","source_sha")):
        raise ValueError("unsupported test claim")
    if not any(current.get(k) and current.get(k) != previous.get(k) for k in ("commit","patch_sha","remediation_record")):
        raise ValueError("no tangible progress")
    if current.get("blocker") and current["blocker"] == previous.get("blocker") and not current.get("changed_approach"):
        raise ValueError("repeated blocker without changed approach")

if __name__ == "__main__":
    sys.dont_write_bytecode = True
    args = sys.argv[1:]
    if args and args[0].endswith(".json"):
        if len(args) != 1:
            sys.exit("Legacy progress claims are unsupported. Use the verified progress journal.")
        with open(args[0]) as source:
            validate(json.load(source))
        print("Legacy release dependency graph is structurally valid.")
    else:
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
        from tools.release_engineering.cli import main
        sys.exit(main(args))
