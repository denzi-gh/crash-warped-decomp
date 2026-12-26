#!/usr/bin/env python3
"""Extract the two target files from your own disc image into orig/us/.

usage: python tools/extract_disc.py "path/to/Crash Bandicoot - Warped (USA).cue"
"""
import argparse
import hashlib
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHECKSUMS = ROOT / "config/us/checksums.sha1"
DISC_FILES = {"SCUS_942.44": "SCUS_942.44", "WARPSCUS.BIN": "S0/WARPSCUS.BIN"}

RAW_SECTOR = 2352  # sync, header and subheader (24 bytes), data, error correction
DATA_OFFSET = 24
DATA_SIZE = 2048


class Disc:
    """The ISO 9660 file system in the data track of a MODE2/2352 image."""

    def __init__(self, image):
        self.image = image
        root_record = self.read(16, DATA_SIZE)[156:190]
        self.root = struct.unpack_from("<I4xI", root_record, 2)

    def read(self, sector, size):
        data = bytearray()
        while len(data) < size:
            self.image.seek(sector * RAW_SECTOR + DATA_OFFSET)
            data += self.image.read(DATA_SIZE)
            sector += 1
        return bytes(data[:size])

    def find(self, path):
        sector, size = self.root
        for name in path.split("/"):
            sector, size = self.entries(sector, size)[name]
        return self.read(sector, size)

    def entries(self, sector, size):
        directory = self.read(sector, size)
        found = {}
        pos = 0
        while pos < size:
            length = directory[pos]
            if length == 0:  # records never cross a sector
                pos = (pos // DATA_SIZE + 1) * DATA_SIZE
                continue
            name_size = directory[pos + 32]
            name = directory[pos + 33 : pos + 33 + name_size].decode("ascii")
            found[name.split(";")[0]] = struct.unpack_from("<I4xI", directory, pos + 2)
            pos += length
        return found


def image_from_cue(cue):
    text = cue.read_text(encoding="utf-8", errors="replace")
    track = re.search(r'FILE\s+"([^"]+)"\s+BINARY\s+TRACK\s+01\s+(\S+)', text)
    if not track or track.group(2) != "MODE2/2352":
        sys.exit(f"{cue}: track 1 is not a MODE2/2352 data track")
    return cue.parent / track.group(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("cue", type=Path)
    args = parser.parse_args()

    expected = dict(reversed(line.split()) for line in CHECKSUMS.read_text().splitlines())
    with open(image_from_cue(args.cue), "rb") as image:
        disc = Disc(image)
        files = {name: disc.find(path) for name, path in DISC_FILES.items()}

    for name, data in files.items():
        path = f"orig/us/{name}"
        sha1 = hashlib.sha1(data).hexdigest()
        if sha1 != expected[path]:
            sys.exit(f"{name}: SHA-1 is {sha1}, expected {expected[path]}; is this the US release?")
        (ROOT / path).parent.mkdir(parents=True, exist_ok=True)
        (ROOT / path).write_bytes(data)
        print(f"{path}: OK")


if __name__ == "__main__":
    main()
