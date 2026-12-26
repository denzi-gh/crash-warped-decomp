#!/usr/bin/env python3
"""Install every archive of toolchain.lock.json; stops at a wrong SHA-256."""
import hashlib
import io
import json
import sys
import tarfile
import urllib.request
from pathlib import Path


def main():
    lock_file, target = map(Path, sys.argv[1:3])
    for name, entry in json.loads(lock_file.read_text()).items():
        with urllib.request.urlopen(entry["url"]) as response:
            data = response.read()
        sha256 = hashlib.sha256(data).hexdigest()
        if sha256 != entry["sha256"]:
            sys.exit(f"{name}: SHA-256 is {sha256}, expected {entry['sha256']}")
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            archive.extractall(target / name, filter="data")
        if "strip" in entry:
            inner = target / name / entry["strip"]
            for child in inner.iterdir():
                child.rename(target / name / child.name)
            inner.rmdir()
        print(f"{name}: OK")


if __name__ == "__main__":
    main()
