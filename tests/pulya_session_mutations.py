#!/usr/bin/env python3
"""Prove the lifecycle regression detects five known-bad transition variants.

Run from any directory with Python 3 and a C++20 g++ (or CXX).
Temporary mutation copies never modify the source tree.
"""
import os
from pathlib import Path
import resource
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "src/pulya_session.hpp"
SOURCE = ROOT / "tests/pulya_session.cpp"
FLAGS = [
    os.environ.get("CXX", "g++"), "-std=c++20", "-O2",
    "-Wall", "-Wextra", "-Werror", "-DCONSOLE", "-DFINAL_RELEASE",
]
MUTATIONS = {
    "cap wins at simultaneous completion": (
        "if(agreement_reached(s))s.stop=Stop::AgreementReached;\n"
        "    else if(s.auto_until&&s.completed==*s.auto_until)s.stop=Stop::SafetyLimit;",
        "if(s.auto_until&&s.completed==*s.auto_until)s.stop=Stop::SafetyLimit;\n"
        "    else if(agreement_reached(s))s.stop=Stop::AgreementReached;",
        "agreement and stop state disagree",
    ),
    "pause silently clears cap": (
        "s.stop=Stop::Paused;validate(s);return s;",
        "s.auto_until.reset();s.stop=Stop::Paused;validate(s);return s;",
        "pause reset cap",
    ),
    "partial deal silently discarded at early closure": (
        'if(finished(s.stop)||s.in_flight)throw std::logic_error("early closure requires open pulya at committed boundary");',
        'if(finished(s.stop))throw std::logic_error("early closure requires open pulya at committed boundary");\n'
        "    s.in_flight.reset();",
        "closed during deal",
    ),
    "stale ordinal accepted": (
        "if(s.stop!=Stop::None||!s.in_flight||*s.in_flight!=token)",
        "if(s.stop!=Stop::None||!s.in_flight||s.in_flight->first!=token.first)",
        "wrong ordinal",
    ),
    "safety suspension returns a final score": (
        "if(!finished(s.stop))return std::nullopt;",
        "if(!finished(s.stop)&&s.stop!=Stop::SafetyLimit)return std::nullopt;",
        "no-point deal failed to count toward cap",
    ),
}


def run_variant(folder, source):
    (folder / HEADER.name).write_text(source, encoding="utf-8")
    binary = folder / "test"
    subprocess.run(
        FLAGS + ["-I" + str(folder), "-I" + str(ROOT / "src"),
                 "-I" + str(ROOT / "vendor/solver"), str(SOURCE), "-o", str(binary)],
        check=True,
    )
    return subprocess.run([str(binary)], capture_output=True, text=True)


def main():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    original = HEADER.read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory(prefix="preferans-pulya-mutations-") as path:
        root = Path(path)
        baseline = root / "baseline"
        baseline.mkdir()
        result = run_variant(baseline, original)
        if result.returncode:
            raise RuntimeError("baseline failed: " + result.stderr)
        print(result.stdout.strip(), flush=True)
        for i, (name, (before, after, diagnostic)) in enumerate(MUTATIONS.items()):
            if original.count(before) != 1:
                raise RuntimeError("mutation does not identify exactly one site: " + name)
            folder = root / str(i)
            folder.mkdir()
            result = run_variant(folder, original.replace(before, after))
            if result.returncode == 0 or diagnostic not in result.stderr:
                raise RuntimeError(f"mutation did not produce intended failure: {name}: {result.stderr}")
            print(f"PASS rejected {name}: {diagnostic}", flush=True)


if __name__ == "__main__":
    main()
