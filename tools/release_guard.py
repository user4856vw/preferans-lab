"""Offline release gate and progress evidence validator."""
import json
import sys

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
    if current.get("test_status") == "PASS" and not all(current.get(k) for k in ("command","execution_record","source_sha")):
        raise ValueError("unsupported test claim")
    if not any(current.get(k) and current.get(k) != previous.get(k) for k in ("commit","patch_sha","remediation_record")):
        raise ValueError("no tangible progress")
    if current.get("blocker") and current["blocker"] == previous.get("blocker") and not current.get("changed_approach"):
        raise ValueError("repeated blocker without changed approach")

if __name__ == "__main__":
    with open(sys.argv[1]) as f:
        validate(json.load(f))
    if len(sys.argv) == 4:
        with open(sys.argv[2]) as p, open(sys.argv[3]) as c:
            check_progress(json.load(p),json.load(c))
    print("release guard PASS")
