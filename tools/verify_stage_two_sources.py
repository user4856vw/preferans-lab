#!/usr/bin/env python3
"""Verify the independently supplied Stage II recovery archive without publishing photos."""

import argparse
import hashlib
import json
from pathlib import Path
import re
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
RECOVERY = ROOT / "docs/releases/0.4.6/stage-ii/corrections/corpus"
ARCHIVE_NAME = "Preferans_Lab_StageII_recovered_sources.zip"
ARCHIVE_BYTES = 2063057
ARCHIVE_SHA256 = "599a33836c72089266d0e7e65b8b97dadc02d318c75dff7d16ef5b3361629312"
PHOTO_NUMBERS = {
    "AK-BEAUTY-006": (4523, 4524),
    "AK-CALC-001": (4533, 4535),
    "AK-CALC-002": (4536, 4537, 4538, 4539),
    "AK-CALC-003": (4540, 4541, 4542),
    "AK-CALC-004": (4543, 4544),
    "AK-CALC-005": (4545, 4546, 4547),
    "AK-CALC-006": (4548, 4549),
    "AK-CALC-007": (4550, 4551),
    "AK-CALC-008": (4552, 4553),
    "AK-CALC-009": (4554, 4555, 4556),
}
PHOTOS = {f"{case}/01_source/100001{number}.webp" for case, numbers in PHOTO_NUMBERS.items() for number in numbers}
ORACLE_NAME = "AK-BEAUTY-006/independent_oracle.py"
SUPPORT = {"MANIFEST.json", "SHA256SUMS", "README.md", ORACLE_NAME}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def verify(path, comparison=None):
    require(path.stat().st_size == ARCHIVE_BYTES, "recovery archive size differs")
    require(sha(path.read_bytes()) == ARCHIVE_SHA256, "recovery archive SHA-256 differs")
    with ZipFile(path) as archive:
        members = archive.infolist()
        names = {member.filename for member in members}
        require(names == PHOTOS | SUPPORT and len(names) == len(members), "unexpected, missing or duplicate ZIP members")
        require(archive.testzip() is None, "recovery ZIP CRC failure")
        rows = json.loads(archive.read("MANIFEST.json"))["files"]
        require({row["path"] for row in rows} == PHOTOS and len(rows) == len(PHOTOS), "incomplete photo manifest")
        sums = {}
        for line in archive.read("SHA256SUMS").decode().splitlines():
            match = re.fullmatch(r"([0-9a-f]{64})  (\S+)", line)
            require(match is not None, "invalid member checksum line")
            digest, name = match.groups()
            require(name not in sums, f"duplicate checksum for {name}")
            sums[name] = digest
        require(set(sums) == PHOTOS, "incomplete member checksums")
        photo_checks = []
        drive_matches = 0
        for row in rows:
            name = row["path"]
            data = archive.read(name)
            digest = sha(data)
            require(len(data) == row["bytes"] and digest == sums[name] == row["sha256"], f"member differs: {name}")
            require(data[:4] == b"RIFF" and data[8:12] == b"WEBP", f"unrecognized photo: {name}")
            if comparison is not None and name.startswith("AK-CALC-"):
                require((comparison / Path(name).name).read_bytes() == data, f"Drive copy differs: {name}")
                drive_matches += 1
            photo_checks.append(row)
        manifest = archive.read("MANIFEST.json")
        oracle = archive.read(ORACLE_NAME)
        require((RECOVERY / "handoff-manifest.json").read_bytes() == manifest, "tracked intake manifest differs")
        require((RECOVERY / "beauty006_independent_oracle.py").read_bytes() == oracle, "tracked audit oracle differs")
        return {"version":1,"archive":ARCHIVE_NAME,"bytes":ARCHIVE_BYTES,"sha256":ARCHIVE_SHA256,
                "photo_count":len(photo_checks),"drive_byte_matches":drive_matches,
                "manifest_sha256":sha(manifest),"checksum_list_sha256":sha(archive.read("SHA256SUMS")),
                "independent_oracle_sha256":sha(oracle),"photos":photo_checks}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--compare-drive", type=Path)
    args = parser.parse_args()
    print(json.dumps(verify(args.archive,args.compare_drive),ensure_ascii=False,indent=2))


if __name__ == "__main__":
    main()
