#!/usr/bin/env python3
"""Compare historical and candidate benchmarks as executed, including their JSON bytes."""

import argparse
import json
from pathlib import Path
import subprocess
import time


CASES = (
    (3, 5, 3, 2026, 4, 0),
    (2, 23, 4, 6730303, 4, 1),
    (1, 9, 10, 23856, 0, 0),
    (9, 17, 4, 34847, 2, 0),
)


def run(binary, args):
    command = [str(binary.resolve()), "benchmark", *map(str, args)]
    start = time.monotonic()
    result = subprocess.run(command, capture_output=True, text=True, timeout=30, check=False)
    if result.returncode:
        raise RuntimeError(f"{command} exited {result.returncode}: {result.stderr}")
    return {"argv": command, "exit": result.returncode, "stdout": result.stdout, "stderr": result.stderr,
            "elapsed_s": round(time.monotonic() - start, 6)}


def main(baseline, candidate):
    for spec in CASES:
        old, revised = run(baseline, spec), run(candidate, spec)
        if old["stdout"] != revised["stdout"]:
            raise RuntimeError(f"changed legacy output for {spec}: {old!r} {revised!r}")
        print(json.dumps({"baseline": old, "candidate": revised, "byte_equal": True}), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    options = parser.parse_args()
    main(options.baseline, options.candidate)
