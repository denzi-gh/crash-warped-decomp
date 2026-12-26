#!/usr/bin/env python3
"""Run a command in the build container; builds the image when its inputs changed.

usage: python tools/container.py <command> [arguments...]
"""
import hashlib
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INPUTS = ["Containerfile", "requirements.txt", "toolchain.lock.json", "tools/fetch_toolchain.py"]


def image():
    digest = hashlib.sha256(b"".join((ROOT / name).read_bytes() for name in INPUTS))
    tag = f"crash-warped:{digest.hexdigest()[:12]}"
    found = subprocess.run(["docker", "image", "inspect", tag], capture_output=True)
    if found.returncode != 0:
        subprocess.run(["docker", "build", "-f", "Containerfile", "-t", tag, "."], cwd=ROOT, check=True)
    return tag


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    # The build directory is a volume because a Windows folder mounted in the
    # container is about sixty times slower.
    command = ["docker", "run", "--rm", "-v", f"{ROOT}:/work", "-v", "crash-warped-build:/work/build"]
    if sys.stdin.isatty() and sys.stdout.isatty():
        command.append("-it")
    sys.exit(subprocess.run([*command, image(), *sys.argv[1:]]).returncode)


if __name__ == "__main__":
    main()
