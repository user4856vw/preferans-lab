#!/usr/bin/env python3
"""Replay bounded pinned research fixtures locally with stage-specific evidence."""

import argparse
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import time

from stage_two_corpus import RECOVERY, ROOT, STAGE, git


class Verification:
    def __init__(self, out):
        self.out = out
        self.records = []
        self.candidate = git("rev-parse", "HEAD").decode().strip()
        self.candidate_tree = git("rev-parse", "HEAD^{tree}").decode().strip()
        self.refs = dict(line.split("\t")[::-1] for line in (STAGE / "research-refs.tsv").read_text().splitlines())

    def run(self, test, argv, seconds, *, cwd=ROOT, reference=None):
        directory = self.out / "logs"
        directory.mkdir(exist_ok=True)
        args = [str(x) for x in argv]
        output, error = directory / (test + ".stdout"), directory / (test + ".stderr")
        start = time.monotonic()
        with output.open("xb") as stdout, error.open("xb") as stderr:
            try:
                status = subprocess.run(args, cwd=cwd, stdin=subprocess.DEVNULL, stdout=stdout, stderr=stderr,
                    check=False, timeout=seconds).returncode
            except subprocess.TimeoutExpired:
                status = 124
        row = dict(id=test, cmd=args, cwd=str(cwd), timeout_seconds=seconds,
            elapsed_seconds=round(time.monotonic()-start,6), exit_status=status,
            reference=reference, artifacts={p.relative_to(self.out).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
                                           for p in (output,error)})
        self.records.append(row)
        (self.out / "results.json").write_text(json.dumps(dict(schema_version=1,candidate=self.candidate,
            tree=self.candidate_tree,cases=self.records),indent=2)+"\n")
        print(f"{test} {status} {row['elapsed_seconds']:.3f}s",flush=True)
        return status == 0

    def revision(self, name):
        return self.refs["refs/heads/research/" + name]

    def archive(self, name, *paths):
        folder = self.out / name
        folder.mkdir(exist_ok=False)
        revision = self.revision(name)
        with tarfile.open(fileobj=io.BytesIO(git("archive",revision,*paths))) as archive:
            archive.extractall(folder,filter="data")
        return folder, revision

    def compile_candidate_fixture(self, test, source, reference, *args):
        build=self.out / "candidate-native"
        binary=self.out / test
        ready=self.run(test+"-compile",["c++","-std=c++20","-O2","-I",ROOT / "src",source,build / "libpref.a",
            build / "libupstream.a","-pthread","-o",binary],40,reference=reference)
        return ready and self.run(test,[binary,*args],80,reference=reference)

    def verify(self):
        success=self.run("corpus-regeneration",[sys.executable,ROOT / "tools/stage_two_corpus.py","--check"],30)
        success=self.run("beauty006-independent-oracle",[sys.executable,RECOVERY / "beauty006_independent_oracle.py"],20) and success
        build=self.out / "candidate-native"
        configured=self.run("candidate-native-configure",["cmake","-S",ROOT,"-B",build,"-DCMAKE_BUILD_TYPE=Release"],40)
        if not configured or not self.run("candidate-native-build",["cmake","--build",build,"--parallel","2","--target","pref","upstream"],240):
            return False

        for branch, tests, prefix, args in (
            ("kaplun-open-play",range(1,16),"kaplun_open",()),
            ("kaplun-problems",(2,4,5,6,7,9,10),"kaplun_problem",("line",)),
        ):
            revision=self.revision(branch)
            for number in tests:
                folder=self.out / "sources"
                folder.mkdir(exist_ok=True)
                name=f"{prefix}{number:03d}"
                file=folder/(name+".cpp")
                file.write_bytes(git("show",f"{revision}:tests/literature/{file.name}"))
                success=self.compile_candidate_fixture(name,file,revision,*args) and success

        folder,revision=self.archive("kaplun-beauty-008","tests/literature/kaplun/beauty",".github/workflows")
        success=self.run("beauty-inventory",[sys.executable,"tests/literature/kaplun/beauty/check_inventory.py"],20,
            cwd=folder,reference=revision) and success
        success=self.compile_candidate_fixture("beauty018",folder / "tests/literature/kaplun/beauty/beauty018.cpp",revision) and success

        folder,revision=self.archive("hybrid-contract-order","src","tests/literature/erik","tests/literature/erik_suit_audit.cpp")
        binary=self.out / "erik-audit"
        if self.run("erik-compile",["c++","-std=c++20","-O2","-Isrc","tests/literature/erik_suit_audit.cpp","-o",binary],45,
                    cwd=folder,reference=revision):
            success=self.run("erik-audit",[binary,"tests/literature/erik"],65,cwd=folder,reference=revision) and success
        else:
            success=False

        folder,revision=self.archive("raspas-literature-regression","src","tests/literature")
        for test in ("kaplun_r001","kaplun_r002","kaplun_passouts"):
            binary=self.out / test
            if self.run(test+"-compile",["c++","-std=c++20","-O3","-Isrc","-pthread",f"tests/literature/{test}.cpp","-o",binary],
                        45,cwd=folder,reference=revision):
                success=self.run(test,[binary],80,cwd=folder,reference=revision) and success
            else:
                success=False
        return success


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out",type=Path)
    args=parser.parse_args()
    out=args.out.resolve()
    if out.is_relative_to(ROOT):
        parser.error("Evidence must be stored outside the checkout")
    out.mkdir(parents=True,exist_ok=False)
    return 0 if Verification(out).verify() else 1


if __name__=="__main__":
    sys.exit(main())
